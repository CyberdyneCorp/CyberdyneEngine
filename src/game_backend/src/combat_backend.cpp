// SPDX-License-Identifier: MIT
// The `combat` adapter. See include/cy/game_backend/combat_backend.h, and
// cy/gameplay/combat_rules.h for what a fighter decides.

#include <cy/game_backend/combat_backend.h>

#include <cy/abi/errors.h>
#include <cy/core/memory/hash.h>

#include <algorithm>
#include <bit>
#include <cmath>
#include <tuple>
#include <utility>

namespace cy::game_backend {
namespace {

using gameplay::combat::Stance;
using navigation::NavPathStatus;

// The ABI mirrors the rules' stances value for value.
static_assert(static_cast<u32>(Stance::Idle) == CY_COMBAT_STANCE_IDLE);
static_assert(static_cast<u32>(Stance::Move) == CY_COMBAT_STANCE_MOVE);
static_assert(static_cast<u32>(Stance::AttackMove) == CY_COMBAT_STANCE_ATTACK_MOVE);
static_assert(static_cast<u32>(Stance::Attack) == CY_COMBAT_STANCE_ATTACK);
static_assert(static_cast<u32>(Stance::Hold) == CY_COMBAT_STANCE_HOLD);

/// How far one that a unit picked for itself may get away, in the unit's sights, before it is let
/// go.
constexpr f32 kLosesSight = 1.5F;
/// For how many ticks one that found no way to an enemy does not go after it.
constexpr u32 kBeyond = 600;
/// What a unit is as high as, unless its spec says.
constexpr f32 kUnitHeight = 1.8F;
/// The cells that units are sorted into, in metres: about the sight of one.
constexpr f32 kCell = 8.0F;

/// The stance that an order puts a unit in.
[[nodiscard]] Stance stance_of(u32 order) noexcept {
    switch (order) {
        case CY_COMBAT_ORDER_MOVE:
            return Stance::Move;
        case CY_COMBAT_ORDER_ATTACK_MOVE:
            return Stance::AttackMove;
        case CY_COMBAT_ORDER_ATTACK:
            return Stance::Attack;
        case CY_COMBAT_ORDER_HOLD:
            return Stance::Hold;
        default:
            return Stance::Idle;
    }
}

[[nodiscard]] bool stands_still(NavPathStatus status) noexcept {
    return status != NavPathStatus::Following && status != NavPathStatus::Computing;
}

[[nodiscard]] u64 fold(u64 into, f32 value) noexcept {
    return hash_combine(into, std::bit_cast<u32>(value));
}

}  // namespace

CombatAdapter::CombatAdapter(Allocator& allocator, const ecs::World& world,
                             NavigationAdapter& navigation, const AgentMotion* motion) noexcept
    : allocator_(&allocator),
      world_(&world),
      navigation_(&navigation),
      motion_(motion),
      fighters_(allocator),
      units_(allocator, kCell),
      structures_(allocator),
      blows_(allocator),
      fallen_(allocator),
      shots_(allocator),
      looks_(allocator) {}

CombatAdapter::Fighter* CombatAdapter::find(u64 entity) noexcept {
    auto* const at = std::ranges::lower_bound(fighters_, entity, {}, &Fighter::entity);
    return at != fighters_.end() && at->entity == entity ? &*at : nullptr;
}

const CombatAdapter::Fighter* CombatAdapter::find(u64 entity) const noexcept {
    const auto* const at = std::ranges::lower_bound(fighters_, entity, {}, &Fighter::entity);
    return at != fighters_.end() && at->entity == entity ? &*at : nullptr;
}

// --- Distances ---

f32 CombatAdapter::gap(const Fighter& a, const Fighter& b) noexcept {
    const f32 x = std::fabs(a.position.x - b.position.x) - a.spec.half_x - b.spec.half_x;
    const f32 z = std::fabs(a.position.z - b.position.z) - a.spec.half_z - b.spec.half_z;
    const f32 apart = std::hypot(std::max(x, 0.0F), std::max(z, 0.0F));
    return std::max(apart - a.radius - b.radius, 0.0F);
}

Vec3 CombatAdapter::approach(const Fighter& target, Vec3 from) noexcept {
    const Vec3 at = target.position;
    return Vec3{std::clamp(from.x, at.x - target.spec.half_x, at.x + target.spec.half_x), at.y,
                std::clamp(from.z, at.z - target.spec.half_z, at.z + target.spec.half_z)};
}

// --- The ABI half ---

CyResult CombatAdapter::arm(CyEntity entity, const CyCombatSpec& spec) noexcept {
    if (entity == CY_ENTITY_NULL || !world_->is_alive(ecs::Entity::from_bits(entity))) {
        return abi::report(CY_RESULT_NOT_FOUND, "combat_arm: the entity is not alive");
    }
    Fighter* fighter = find(entity);
    if (fighter != nullptr && !fighter->alive()) {
        return CY_RESULT_OK;  // and stays what it was
    }
    const bool structure = (spec.flags & CY_COMBAT_STRUCTURE) != 0U;
    NavigationAdapter::Body body;
    if (!structure && !navigation_->body(entity, body)) {
        return abi::report(CY_RESULT_NOT_FOUND, "combat_arm: a unit has to be an agent first");
    }
    if (structure && motion_ != nullptr) {
        (void)motion_->position(entity, body.position);
    }
    if (fighter == nullptr) {
        if (!fighters_.push_back(Fighter{})) {
            return abi::report(CY_RESULT_OUT_OF_MEMORY, "combat_arm");
        }
        auto* const at = std::ranges::lower_bound(fighters_.begin(), fighters_.end() - 1, entity,
                                                  {}, &Fighter::entity);
        std::ranges::rotate(at, fighters_.end() - 1, fighters_.end());
        fighter = &*at;
        fighter->entity = entity;
        fighter->number = armed_++;
        fighter->state.health = spec.health;
        // What cannot walk has no use for whom it cannot reach.
        fighter->state.stance = structure ? Stance::Hold : Stance::Idle;
    } else {
        const u32 harm = fighter->spec.health - fighter->state.health;
        fighter->state.health = spec.health > harm ? spec.health - harm : 1U;
    }
    fighter->spec = Spec{.side = spec.side,
                         .health = spec.health,
                         .armour = spec.armour,
                         .damage = spec.damage,
                         .cooldown = fighter->spec.cooldown,
                         .cooldown_seconds = spec.cooldown,
                         .range = spec.range,
                         .sight = spec.sight,
                         .half_x = structure ? spec.half_extents[0] : 0.0F,
                         .half_z = structure ? spec.half_extents[1] : 0.0F,
                         .height = spec.height > 0.0F ? spec.height : kUnitHeight,
                         .structure = structure,
                         .shot_speed = spec.projectile_speed,
                         .shot_arc = spec.projectile_arc,
                         .shot_rise = spec.projectile_rise,
                         .shot_look = spec.projectile};
    fighter->position = body.position;
    fighter->radius = structure ? 0.0F : body.radius;
    if (!structure) {
        navigation_->set_side(entity, spec.side);
    }
    return CY_RESULT_OK;
}

CyResult CombatAdapter::check_target(Span<const CyEntity> entities,
                                     const CyCombatOrder& order) const noexcept {
    const Fighter* target = find(order.target);
    if (target == nullptr) {
        return abi::report(CY_RESULT_NOT_FOUND, "combat_order: the target is not armed");
    }
    const bool own = std::ranges::any_of(
        entities, [&](CyEntity entity) { return find(entity)->spec.side == target->spec.side; });
    return own ? abi::report(CY_RESULT_INVALID_ARGUMENT, "combat_order: nobody attacks their own")
               : CY_RESULT_OK;
}

CyResult CombatAdapter::order(Span<const CyEntity> entities, const CyCombatOrder& order) noexcept {
    // Everybody or nobody, so half an army does not walk off on a bad handle.
    const bool known = std::ranges::all_of(entities, [this](CyEntity entity) {
        const Fighter* fighter = find(entity);
        return fighter != nullptr && !fighter->spec.structure;
    });
    if (!known) {
        return abi::report(CY_RESULT_NOT_FOUND, "combat_order: somebody is not an armed unit");
    }
    if (order.kind == CY_COMBAT_ORDER_ATTACK) {
        if (const CyResult checked = check_target(entities, order); checked != CY_RESULT_OK) {
            return checked;
        }
        if (!find(order.target)->alive()) {
            return CY_RESULT_OK;
        }
    }
    Array<CyEntity> living(*allocator_);
    for (const CyEntity entity : entities) {
        NavigationAdapter::Body body;
        const bool can = find(entity)->alive() && navigation_->body(entity, body);
        if (can && !living.push_back(entity)) {
            return abi::report(CY_RESULT_OUT_OF_MEMORY, "combat_order");
        }
    }
    if (living.empty()) {
        return CY_RESULT_OK;
    }
    if (const CyResult sent = send(living.span(), order); sent != CY_RESULT_OK) {
        return sent;
    }
    for (const CyEntity entity : living.span()) {
        take_order(*find(entity), order);
    }
    return CY_RESULT_OK;
}

CyResult CombatAdapter::set_health(CyEntity entity, u32 health) noexcept {
    Fighter* fighter = find(entity);
    if (fighter == nullptr) {
        return abi::report(CY_RESULT_NOT_FOUND, "combat_set_health: the entity is not armed");
    }
    if (fighter->alive()) {
        fighter->state.health = std::min(health, fighter->spec.health);
    }
    return CY_RESULT_OK;
}

CyResult CombatAdapter::show_side(u32 side, u32 colour) noexcept {
    auto* const known = std::ranges::find(looks_, side, &SideLook::side);
    if (known != looks_.end()) {
        known->colour = colour;
        return CY_RESULT_OK;
    }
    return looks_.push_back(SideLook{side, colour})
               ? CY_RESULT_OK
               : abi::report(CY_RESULT_OUT_OF_MEMORY, "combat_show_side");
}

CyResult CombatAdapter::send(Span<const CyEntity> units, const CyCombatOrder& order) noexcept {
    if (order.kind == CY_COMBAT_ORDER_STOP || order.kind == CY_COMBAT_ORDER_HOLD) {
        for (const CyEntity entity : units) {
            if (const CyResult stopped = navigation_->agent_stop(entity); stopped != CY_RESULT_OK) {
                return stopped;
            }
        }
        return CY_RESULT_OK;
    }
    if (order.kind != CY_COMBAT_ORDER_ATTACK) {
        return navigation_->group_move_to(units, order.point, order.spacing);
    }
    Vec3 middle;
    for (const CyEntity entity : units) {
        middle = middle + (find(entity)->position * (1.0F / static_cast<f32>(units.size())));
    }
    const Vec3 to = approach(*find(order.target), middle);
    const f32 target[3] = {to.x, to.y, to.z};
    return navigation_->group_move_to(units, target, order.spacing);
}

void CombatAdapter::take_order(Fighter& fighter, const CyCombatOrder& order) noexcept {
    const bool walks = order.kind != CY_COMBAT_ORDER_STOP && order.kind != CY_COMBAT_ORDER_HOLD;
    // One who cannot fight goes there, and that is all.
    fighter.state.stance = walks && fighter.spec.damage == 0 ? Stance::Move : stance_of(order.kind);
    fighter.state.target = Target{order.kind == CY_COMBAT_ORDER_ATTACK ? order.target : 0};
    fighter.state.engaged = false;
    fighter.state.chasing = false;
    fighter.diverted = false;
    fighter.ordered = true;
    fighter.under_way = walks;
    fighter.spacing = order.spacing;
}

CyResult CombatAdapter::state(CyEntity entity, CyCombatState& out_state) const noexcept {
    const Fighter* fighter = find(entity);
    if (fighter == nullptr) {
        return abi::report(CY_RESULT_NOT_FOUND, "combat_state: the entity is not armed");
    }
    const State& state = fighter->state;
    out_state.flags =
        (fighter->alive() ? CY_COMBAT_ALIVE : 0U) | (state.engaged ? CY_COMBAT_ENGAGED : 0U) |
        (state.chasing ? CY_COMBAT_CHASING : 0U) | (state.struck ? CY_COMBAT_STRUCK : 0U);
    out_state.side = fighter->spec.side;
    out_state.stance = static_cast<u32>(state.stance);
    out_state.health = state.health;
    out_state.max_health = fighter->spec.health;
    out_state.cooldown = state.cooldown;
    out_state.kills = state.kills;
    // Not whom it has just brought down, whose entity the game may have destroyed since.
    const Fighter* target = find(state.target.entity);
    const bool there = target != nullptr && target->alive() &&
                       world_->is_alive(ecs::Entity::from_bits(target->entity));
    out_state.target = there ? target->entity : CY_ENTITY_NULL;
    return CY_RESULT_OK;
}

u64 CombatAdapter::place_of(Target target) const noexcept {
    const Fighter* fighter = find(target.entity);
    return fighter == nullptr ? 0U : static_cast<u64>(fighter - fighters_.begin()) + 1U;
}

u64 CombatAdapter::digest(u32 index) const noexcept {
    const Fighter& fighter = fighters_[index];
    const State& state = fighter.state;
    u64 out = hash_combine(hash_combine(state.health, state.cooldown), state.kills);
    out = hash_combine(out, static_cast<u32>(state.stance));
    // By their places among them, so that it does not hang on how the host numbers its entities.
    out = hash_combine(hash_combine(out, place_of(state.target)), place_of(fighter.beyond));
    out = hash_combine(out, fighter.number);
    out = hash_combine(out, (state.engaged ? 1U : 0U) | (state.chasing ? 2U : 0U) |
                                (fighter.diverted ? 4U : 0U) | (fighter.under_way ? 8U : 0U));
    out = hash_combine(hash_combine(out, fighter.repath_at), fighter.beyond_until);
    out = hash_combine(hash_combine(out, fighter.spec.side), fighter.spec.health);
    out = hash_combine(hash_combine(out, fighter.spec.armour), fighter.spec.damage);
    out = fold(fold(fold(out, fighter.spec.cooldown_seconds), fighter.spec.range),
               fighter.spec.sight);
    return fold(fold(fold(out, fighter.spec.shot_speed), fighter.spec.shot_arc), fighter.spacing);
}

u64 CombatAdapter::shots_digest() const noexcept {
    u64 out = shot_;
    for (const Shot& shot : shots_) {
        out = hash_combine(hash_combine(out, shot.number), shot.damage);
        out =
            hash_combine(hash_combine(out, place_of(Target{shot.from})), place_of(Target{shot.at}));
        out = fold(fold(fold(out, shot.place.x), shot.place.z), shot.flown);
    }
    return out;
}

// --- What the rules ask ---

class CombatAdapter::Field {
public:
    Field(CombatAdapter& battle, Fighter& self) noexcept : battle_(&battle), self_(&self) {}

    [[nodiscard]] bool standing(Target target) const noexcept {
        const Fighter* other = battle_->find(target.entity);
        if (other == nullptr || !other->alive() || other->spec.side == self_->spec.side) {
            return false;
        }
        return self_->state.stance == Stance::Attack ||
               gap(*self_, *other) <= sight() * kLosesSight;
    }
    [[nodiscard]] bool within_range(Target target) const noexcept {
        return gap(*self_, *battle_->find(target.entity)) <= self_->spec.range;
    }
    [[nodiscard]] Target acquire(bool only_in_range) const noexcept {
        return battle_->acquire(*self_, only_in_range ? self_->spec.range : sight());
    }
    void halt() noexcept {
        if (!self_->spec.structure) {
            battle_->navigation_->stand_by(self_->entity, returns());
        }
    }
    [[nodiscard]] Status chase(Target target) noexcept {
        const Fighter& other = *battle_->find(target.entity);
        // Sent across the map at somebody, it walks with the others until it is near.
        const bool walks_there = self_->under_way && self_->state.stance == Stance::Attack &&
                                 gap(*self_, other) > sight();
        if (!self_->spec.structure && !walks_there) {
            self_->under_way = false;
            battle_->navigation_->pursue(self_->entity, approach(other, self_->position),
                                         returns());
        }
        return ok();
    }
    [[nodiscard]] Status go_on() noexcept {
        battle_->navigation_->go_on(self_->entity);
        // Which it may have come to the end of before it met somebody.
        self_->under_way = true;
        self_->ordered = true;
        return ok();
    }
    [[nodiscard]] Status fire(Target target) noexcept { return battle_->strike(*self_, target); }

private:
    [[nodiscard]] f32 sight() const noexcept {
        return std::max(self_->spec.sight, self_->spec.range);
    }
    /// Whether it takes up its way again after.
    [[nodiscard]] bool returns() const noexcept {
        return self_->state.stance == Stance::AttackMove;
    }

    CombatAdapter* battle_;
    Fighter* self_;
};

CombatAdapter::Target CombatAdapter::acquire(const Fighter& fighter, f32 reach) const noexcept {
    // Those who can strike back, then those who walk, then what stands; of one kind the nearest,
    // and of two as near the first in entity order.
    struct Pick {
        u32 kind = 0;
        f32 apart = 0.0F;
        u64 entity = 0;
    };
    Pick best;
    const auto consider = [&](u32 index) {
        const Fighter& other = fighters_[index];
        if (!other.alive() || other.spec.side == fighter.spec.side) {
            return;
        }
        const u32 harmless = other.spec.structure ? 2U : 1U;
        const Pick pick{other.spec.damage > 0 ? 0U : harmless, gap(fighter, other), other.entity};
        const bool better = best.entity == 0 || std::tie(pick.kind, pick.apart, pick.entity) <
                                                    std::tie(best.kind, best.apart, best.entity);
        const bool passed_by =
            fighter.beyond.entity == other.entity && pick.apart > fighter.spec.range;
        if (pick.apart <= reach && better && !passed_by) {
            best = pick;
        }
    };
    const f32 half = std::hypot(fighter.spec.half_x, fighter.spec.half_z);
    units_.visit_others(fighter.spec.side, fighter.position,
                        reach + fighter.radius + half + widest_, consider);
    std::ranges::for_each(structures_, consider);
    return Target{best.entity};
}

void CombatAdapter::look_round(Fighter& fighter, u64 tick) const noexcept {
    const Fighter* target = find(fighter.state.target.entity);
    const bool now = (tick + fighter.number) % gameplay::combat::kChaseRepathTicks == 0;
    if (target == nullptr || !now || target->spec.damage > 0 ||
        fighter.state.stance == Stance::Attack) {
        return;
    }
    const bool holds = fighter.state.stance == Stance::Hold;
    const Target better = acquire(fighter, holds ? fighter.spec.range : fighter.spec.sight);
    const Fighter* other = find(better.entity);
    // Walking after one it cannot get to, it fights who is in its way.
    const bool blocks = other != nullptr && gap(fighter, *target) > fighter.spec.range &&
                        gap(fighter, *other) <= fighter.spec.range;
    if (other != nullptr && (other->spec.damage > 0 || blocks)) {
        fighter.state.target = better;
        fighter.state.chasing = false;
    }
}

Status CombatAdapter::strike(Fighter& fighter, Target target) noexcept {
    fighter.state.struck = true;
    if (fighter.spec.shot_speed > 0.0F) {
        return shoot(fighter, *find(target.entity));
    }
    return blows_.push_back(
        Blow{.from = fighter.entity, .at = target.entity, .damage = fighter.spec.damage});
}

Status CombatAdapter::land() noexcept {
    for (const Blow& blow : blows_) {
        Fighter* other = find(blow.at);
        if (other == nullptr || !other->alive()) {
            continue;
        }
        other->state.health -=
            gameplay::combat::taken(blow.damage, other->spec.armour, other->state.health);
        if (other->alive()) {
            continue;
        }
        // Who shot it may be gone since.
        if (Fighter* fighter = find(blow.from); fighter != nullptr) {
            ++fighter->state.kills;
        }
        fall(*other);
        if (Status kept = fallen_.push_back(blow.at); !kept) {
            return kept;
        }
    }
    blows_.clear();
    return ok();
}

Status CombatAdapter::fight_on() noexcept {
    Array<CyEntity> units(*allocator_);
    for (const u64 entity : fallen_) {
        const Fighter& down = *find(entity);
        units.clear();
        Vec3 middle;
        f32 spacing = 0.0F;
        for (const Fighter& fighter : fighters_) {
            const bool sent = fighter.alive() && fighter.state.stance == Stance::Attack &&
                              fighter.state.target.entity == entity;
            if (!sent) {
                continue;
            }
            if (Status kept = units.push_back(fighter.entity); !kept) {
                return kept;
            }
            middle = middle + fighter.position;
            spacing = std::max(spacing, fighter.spacing);
        }
        if (units.empty()) {
            continue;
        }
        const Vec3 to = approach(down, middle * (1.0F / static_cast<f32>(units.size())));
        CyCombatOrder go{};
        go.struct_size = static_cast<u32>(sizeof(go));
        go.kind = CY_COMBAT_ORDER_ATTACK_MOVE;
        go.point[0] = to.x;
        go.point[1] = to.y;
        go.point[2] = to.z;
        go.spacing = spacing;
        // Nowhere to go there: they stand, and fight whom they see.
        (void)order(units.span(), go);
    }
    fallen_.clear();
    return ok();
}

// --- Shots ---

Vec3 CombatAdapter::mark_on(const Fighter& target, Vec3 from) noexcept {
    Vec3 mark = approach(target, from);
    mark.y += target.spec.height * 0.5F;
    return mark;
}

Status CombatAdapter::shoot(const Fighter& fighter, const Fighter& target) noexcept {
    Shot shot;
    shot.number = shot_++;
    shot.from = fighter.entity;
    shot.at = target.entity;
    shot.damage = fighter.spec.damage;
    shot.speed = fighter.spec.shot_speed;
    shot.arc = fighter.spec.shot_arc;
    shot.look = fighter.spec.shot_look;
    shot.from_place = fighter.position + Vec3{0.0F, fighter.spec.shot_rise, 0.0F};
    shot.place = shot.from_place;
    shot.aim = mark_on(target, shot.from_place);
    return shots_.push_back(shot);
}

Status CombatAdapter::fly(f32 dt) noexcept {
    u32 kept = 0;
    // Those still on their way are moved up in place: `kept` never passes the one being read.
    for (Shot shot : shots_) {
        const Fighter* target = find(shot.at);
        const bool there = target != nullptr && target->alive();
        if (there) {
            shot.aim = mark_on(*target, shot.from_place);
        }
        const Vec3 off{shot.aim.x - shot.place.x, 0.0F, shot.aim.z - shot.place.z};
        const f32 left = std::hypot(off.x, off.z);
        const f32 step = shot.speed * dt;
        if (left > step) {
            shot.place = shot.place + (off * (step / left));
            shot.flown += step;
            shots_[kept++] = shot;
            continue;
        }
        const Blow blow{.from = shot.from, .at = shot.at, .damage = shot.damage};
        if (Status landed = there ? blows_.push_back(blow) : ok(); !landed) {
            return landed;
        }
    }
    while (shots_.size() > kept) {
        shots_.pop_back();
    }
    return ok();
}

CombatAdapter::Flight CombatAdapter::flight(u32 index) const noexcept {
    const Shot& shot = shots_[index];
    const Vec3 off{shot.aim.x - shot.place.x, 0.0F, shot.aim.z - shot.place.z};
    const f32 left = std::hypot(off.x, off.z);
    const f32 whole = std::max(shot.flown + left, 0.01F);
    const f32 gone = shot.flown / whole;
    // A parabola from the one to the other, `arc` of their distance above the line between them.
    const f32 climb = shot.aim.y - shot.from_place.y;
    const f32 bow = 4.0F * shot.arc * whole;
    Flight out;
    out.number = shot.number;
    out.look = shot.look;
    out.position =
        Vec3{shot.place.x, shot.from_place.y + (climb * gone) + (bow * gone * (1.0F - gone)),
             shot.place.z};
    const Vec3 level = left > 0.0F ? off * (1.0F / left) : Vec3{0.0F, 0.0F, 1.0F};
    out.along =
        normalize(level + Vec3{0.0F, (climb + (bow * (1.0F - (2.0F * gone)))) / whole, 0.0F});
    return out;
}

// --- Bars ---

bool CombatAdapter::bar(u32 index, Bar& out) const noexcept {
    const Fighter& fighter = fighters_[index];
    const auto* const look = std::ranges::find(looks_, fighter.spec.side, &SideLook::side);
    if (!fighter.alive() || look == looks_.end()) {
        return false;
    }
    out.left = static_cast<f32>(fighter.state.health) / static_cast<f32>(fighter.spec.health);
    out.height = fighter.spec.height;
    out.width = fighter.spec.structure ? fighter.spec.half_x : fighter.radius;
    out.width *= 2.0F;
    out.position = fighter.position;
    out.colour = look->colour;
    return true;
}

void CombatAdapter::fall(Fighter& fighter) noexcept {
    // It may have struck in the tick that it fell in.
    State down;
    down.kills = fighter.state.kills;
    down.struck = fighter.state.struck;
    fighter.state = down;
    fighter.under_way = false;
    fighter.diverted = false;
    if (!fighter.spec.structure) {
        navigation_->retire(fighter.entity);
    }
}

// --- One tick ---

void CombatAdapter::refresh_unit(Fighter& fighter, u64 tick) noexcept {
    NavigationAdapter::Body body;
    if (!navigation_->body(fighter.entity, body)) {
        return;
    }
    fighter.position = body.position;
    fighter.radius = body.radius;
    const bool in_vain = body.status == NavPathStatus::Failed ||
                         (body.status == NavPathStatus::Arrived && body.partial);
    if (body.away && in_vain && fighter.state.chasing && fighter.state.stance != Stance::Attack) {
        fighter.beyond = std::exchange(fighter.state.target, Target{});
        fighter.beyond_until = tick + kBeyond;
        fighter.state.chasing = false;
    }
    if (tick >= fighter.beyond_until) {
        fighter.beyond = Target{};
    }
    const bool heard = !std::exchange(fighter.ordered, false);
    if (heard && fighter.under_way && !body.away && stands_still(body.status)) {
        // It is where it was sent, or as near as it gets.
        fighter.under_way = false;
        if (fighter.state.stance == Stance::Move || fighter.state.stance == Stance::AttackMove) {
            fighter.state.stance = Stance::Idle;
        }
    }
}

void CombatAdapter::refresh(u64 tick, f32 dt) noexcept {
    for (usize index = fighters_.size(); index > 0; --index) {
        if (!world_->is_alive(ecs::Entity::from_bits(fighters_[index - 1U].entity))) {
            fighters_.erase(index - 1U);
        }
    }
    for (Fighter& fighter : fighters_.span()) {
        fighter.state.struck = false;
        fighter.spec.cooldown =
            std::max(1U, static_cast<u32>(std::lround(fighter.spec.cooldown_seconds / dt)));
        if (fighter.alive() && !fighter.spec.structure) {
            refresh_unit(fighter, tick);
        }
    }
}

Status CombatAdapter::sort_sides() noexcept {
    widest_ = 0.0F;
    units_.clear();
    structures_.clear();
    for (u32 index = 0; index < fighters_.size(); ++index) {
        const Fighter& fighter = fighters_[index];
        if (!fighter.alive()) {
            continue;
        }
        widest_ = std::max(widest_, fighter.radius);
        Status kept = fighter.spec.structure
                          ? structures_.push_back(index)
                          : units_.add(fighter.spec.side, fighter.position, index);
        if (!kept) {
            return kept;
        }
    }
    return units_.sort();
}

Status CombatAdapter::think(u64 tick) noexcept {
    for (Fighter& fighter : fighters_.span()) {
        if (!fighter.alive() || fighter.spec.damage == 0) {
            continue;
        }
        look_round(fighter, tick);
        Field field(*this, fighter);
        if (Status thought = gameplay::combat::think(fighter, field, tick); !thought) {
            return thought;
        }
    }
    return ok();
}

Status CombatAdapter::update(u64 tick, f32 dt) noexcept {
    if (dt <= 0.0F) {
        return ok();
    }
    refresh(tick, dt);
    if (Status sorted = sort_sides(); !sorted) {
        return sorted;
    }
    if (Status flown = fly(dt); !flown) {
        return flown;
    }
    if (Status thought = think(tick); !thought) {
        return thought;
    }
    if (Status landed = land(); !landed) {
        return landed;
    }
    return fight_on();
}

void bind(cy::abi::Host& host, CombatAdapter* adapter) noexcept {
    host.game.combat = adapter;
}

}  // namespace cy::game_backend
