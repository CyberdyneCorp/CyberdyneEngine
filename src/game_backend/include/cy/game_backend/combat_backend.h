// SPDX-License-Identifier: MIT
// cy/game_backend/combat_backend.h — the `combat` adapter behind ABI 1.25: battles of a game made
// in the editor. Openspec change `fight-in-an-authored-game`.
//
// THE RULES ARE NOT HERE. When a unit acquires, chases, strikes and goes on its way, and what a hit
// takes, is cy/gameplay/combat_rules.h, which the lockstep session fights by too. This is where
// everybody is: units are the navigation adapter's agents, and structures stand where their
// entities were when they were armed. It keeps who has which numbers, answers the rules' questions,
// and sends people where the rules say.
//
// `update` runs after a tick's scripts and before the navigation update, so what a script orders
// and what a fight asks for are walked in the same tick. In it everybody armed thinks once, all on
// the battle as the tick began, and the blows they strike land together after that. So of two that
// would bring each other down both fall, whichever was made first. Blows land in entity order, and
// whose takes the last point has the kill; what is struck at one that is down already is lost. One
// that falls leaves the crowd there and then. It is asked about until its entity is gone, which is
// the game's to see to.
//
// A blow of one whose spec has a projectile speed flies first: a shot follows its target and is a
// blow of the tick that it gets there in, before those that are struck in it. Nothing between the
// two stops it, and if its target falls first it comes down where that fell. Where a shot is drawn,
// `flight` says.
//
// Who was told to attack one that falls is sent to fight on where it fell, in the same tick, with
// all who were told the same.
//
// TWO THINGS ARE AN AUTHORED GAME'S OWN, over the rules. Whom a unit picks for itself is the
// nearest of those who can strike back, if there is any, then of those who walk, then of the
// structures: a soldier under fire does not hack at a storehouse. One that has picked somebody
// harmless looks round again now and then. And it lets go of whom it picked once that is well out
// of its sight, or when no way leads there: then it does not go after that one for ten seconds.
// An enemy that an order named is fought whatever and wherever it is.
//
// SENT AT SOMEBODY FAR AWAY, a group walks there as one, and each goes for the target by itself
// from within its sight. On an attack-move who meets an enemy steps off the way and later back on
// it, by `NavigationAdapter::pursue`, `stand_by` and `go_on`: no field is searched again for it.

#pragma once

#include <cy/abi/cy_abi.h>
#include <cy/abi/game/combat.h>
#include <cy/abi/host.h>
#include <cy/core/base/expected.h>
#include <cy/core/memory/allocator.h>
#include <cy/core/memory/array.h>
#include <cy/ecs/world.h>
#include <cy/game_backend/navigation_backend.h>
#include <cy/game_backend/side_grid.h>
#include <cy/gameplay/combat_rules.h>

namespace cy::game_backend {

/// Who is armed in one world, what they are at, and their fights, a tick at a time.
class CombatAdapter final : public abi::game::CombatBackend {
public:
    /// All are borrowed and must outlive the adapter. `motion` says where a structure is; with none
    /// it stands at the origin.
    CombatAdapter(Allocator& allocator, const ecs::World& world, NavigationAdapter& navigation,
                  const AgentMotion* motion) noexcept;

    CombatAdapter(const CombatAdapter&) = delete;
    CombatAdapter& operator=(const CombatAdapter&) = delete;
    CombatAdapter(CombatAdapter&&) = delete;
    CombatAdapter& operator=(CombatAdapter&&) = delete;
    ~CombatAdapter() override = default;

    /// One fixed step of `dt` seconds, the `tick`th. See the header for when.
    [[nodiscard]] Status update(u64 tick, f32 dt) noexcept;

    CyResult arm(CyEntity entity, const CyCombatSpec& spec) noexcept override;
    CyResult order(Span<const CyEntity> entities, const CyCombatOrder& order) noexcept override;
    CyResult state(CyEntity entity, CyCombatState& out_state) const noexcept override;
    CyResult set_health(CyEntity entity, u32 health) noexcept override;
    CyResult show_side(u32 side, u32 colour) noexcept override;

    /// How many are armed, the dead among them until their entities are gone.
    [[nodiscard]] u32 count() const noexcept { return static_cast<u32>(fighters_.size()); }
    /// The `index`th of them, in entity order.
    [[nodiscard]] CyEntity entity(u32 index) const noexcept { return fighters_[index].entity; }
    /// Everything that decides what it does next, for a comparison of two runs.
    [[nodiscard]] u64 digest(u32 index) const noexcept;

    /// One shot that is on its way, for a picture.
    struct Flight {
        /// How many were shot before it.
        u64 number = 0;
        /// The entity that it looks like, or zero.
        CyEntity look = 0;
        Vec3 position;
        /// Which way it goes, of length one.
        Vec3 along;
    };
    [[nodiscard]] u32 shot_count() const noexcept { return static_cast<u32>(shots_.size()); }
    [[nodiscard]] Flight flight(u32 index) const noexcept;
    /// Every shot's way, for a comparison of two runs.
    [[nodiscard]] u64 shots_digest() const noexcept;

    /// Everybody who is armed, and every shot on its way, written to `archive` or read from it,
    /// between two updates: combat_state.cpp.
    void keep(StateArchive& archive) noexcept;

    /// What a health bar needs of the `index`th of those who are armed.
    struct Bar {
        /// Of its health, what is left.
        f32 left = 0.0F;
        /// Metres from `position` to its top, and across it.
        f32 height = 0.0F;
        f32 width = 0.0F;
        /// Where it stands.
        Vec3 position;
        /// 0xRRGGBB.
        u32 colour = 0;
    };
    /// False for the dead, and for those of a side that nobody asked to show.
    [[nodiscard]] bool bar(u32 index, Bar& out) const noexcept;

private:
    using Stance = gameplay::combat::Stance;

    /// Whom somebody fights.
    struct Target {
        u64 entity = 0;
        [[nodiscard]] bool some() const noexcept { return entity != 0; }
        friend constexpr bool operator==(const Target&, const Target&) = default;
    };

    /// What the rules know of a fighter; see `gameplay::combat::think`.
    struct State {
        u32 health = 0;
        /// Fixed steps until it may strike.
        u32 cooldown = 0;
        u32 kills = 0;
        Stance stance = Stance::Idle;
        Target target;
        bool engaged = false;
        bool chasing = false;
        bool struck = false;
    };
    struct Spec {
        u32 side = 0;
        u32 health = 0;
        u32 armour = 0;
        u32 damage = 0;
        /// In fixed steps, of the length of the last update.
        u32 cooldown = 1;
        f32 cooldown_seconds = 0.0F;
        f32 range = 0.0F;
        f32 sight = 0.0F;
        f32 half_x = 0.0F;
        f32 half_z = 0.0F;
        f32 height = 0.0F;
        bool structure = false;
        // What it shoots, if that takes its time.
        f32 shot_speed = 0.0F;
        f32 shot_arc = 0.0F;
        f32 shot_rise = 0.0F;
        CyEntity shot_look = 0;
    };
    struct Fighter {
        u64 entity = 0;
        /// How many were armed before it. What an entity's bits are is the host's affair, so
        /// nothing that has to differ between two fighters is made of those.
        u64 number = 0;
        Spec spec;
        State state;
        Vec3 position;
        /// A unit's; a structure has extents.
        f32 radius = 0.0F;
        u64 repath_at = 0;
        /// Whom it found no way to, and until when it does not go after them again.
        Target beyond;
        u64 beyond_until = 0;
        bool diverted = false;
        /// It was sent somewhere and is on its way: not since this tick, and not off it to fight.
        bool under_way = false;
        /// It was ordered in this tick, which the navigation has not heard of yet.
        bool ordered = false;
        /// Metres between it and the next where its last order sent it.
        f32 spacing = 0.0F;

        [[nodiscard]] bool alive() const noexcept { return state.health > 0; }
    };

    /// One of this tick that has yet to land: who struck, and whom, by entity.
    struct Blow {
        u64 from = 0;
        u64 at = 0;
        u32 damage = 0;
    };
    /// One that is on its way.
    struct Shot {
        u64 number = 0;
        u64 from = 0;
        u64 at = 0;
        u32 damage = 0;
        /// Metres a second over the ground, and how high its way is, of how long.
        f32 speed = 0.0F;
        f32 arc = 0.0F;
        CyEntity look = 0;
        /// Where it was shot from, and where it is above, both at their own height.
        Vec3 from_place;
        Vec3 place;
        /// Where it goes.
        Vec3 aim;
        /// Metres over the ground behind it.
        f32 flown = 0.0F;
    };
    struct SideLook {
        u32 side = 0;
        u32 colour = 0;
    };

    /// The battle as one fighter sees it, for the rules.
    class Field;

    [[nodiscard]] Fighter* find(u64 entity) noexcept;
    [[nodiscard]] const Fighter* find(u64 entity) const noexcept;
    /// Forget those whose entities are gone, and see where the others are.
    void refresh(u64 tick, f32 dt) noexcept;
    void refresh_unit(Fighter& fighter, u64 tick) noexcept;
    [[nodiscard]] Status sort_sides() noexcept;
    [[nodiscard]] Status think(u64 tick) noexcept;
    /// Whom `fighter` picks within `reach`, by who is worth it most and then by who is nearest.
    [[nodiscard]] Target acquire(const Fighter& fighter, f32 reach) const noexcept;
    /// One that fights somebody harmless looks for somebody who is not, or who is and in reach
    /// already.
    void look_round(Fighter& fighter, u64 tick) const noexcept;
    [[nodiscard]] Status strike(Fighter& fighter, Target target) noexcept;
    [[nodiscard]] Status shoot(const Fighter& fighter, const Fighter& target) noexcept;
    /// The shots a step on, those that get there as blows of this tick.
    [[nodiscard]] Status fly(f32 dt) noexcept;
    /// Where on `target` a shot from `from` goes.
    [[nodiscard]] static Vec3 mark_on(const Fighter& target, Vec3 from) noexcept;
    /// The tick's blows, once everybody has thought.
    [[nodiscard]] Status land() noexcept;
    /// Whoever was told to attack one of those that fell in this tick fights on where it fell.
    [[nodiscard]] Status fight_on() noexcept;
    /// Which of them an entity is, from one; zero for nobody.
    [[nodiscard]] u64 place_of(Target target) const noexcept;
    void fall(Fighter& fighter) noexcept;

    // An order's steps.
    [[nodiscard]] CyResult check_target(Span<const CyEntity> entities,
                                        const CyCombatOrder& order) const noexcept;
    [[nodiscard]] CyResult send(Span<const CyEntity> units, const CyCombatOrder& order) noexcept;
    static void take_order(Fighter& fighter, const CyCombatOrder& order) noexcept;

    /// Metres between the edges of two; zero when they touch.
    [[nodiscard]] static f32 gap(const Fighter& a, const Fighter& b) noexcept;
    /// Where one that is at `from` goes to get at `target`.
    [[nodiscard]] static Vec3 approach(const Fighter& target, Vec3 from) noexcept;

    Allocator* allocator_;
    const ecs::World* world_;
    NavigationAdapter* navigation_;
    const AgentMotion* motion_;
    /// Sorted by entity bits, so that everything is done in the same order in every run.
    Array<Fighter> fighters_;
    /// The units that are alive, by where they are.
    SideGrid units_;
    /// The structures that stand, as indices of `fighters_`: few, and too large for the grid.
    Array<u32> structures_;
    /// This tick's: the shots that got there, as they were shot, and then what was struck, by
    /// entity order of who did.
    Array<Blow> blows_;
    /// Who fell in this tick.
    Array<u64> fallen_;
    /// As they were shot.
    Array<Shot> shots_;
    /// How many ever were.
    u64 shot_ = 0;
    /// The sides whose bars are shown.
    Array<SideLook> looks_;
    /// How many were ever armed.
    u64 armed_ = 0;
    /// The widest unit's radius.
    f32 widest_ = 0.0F;
};

/// Bind `adapter` as `host`'s combat backend, or unbind with null. It must outlive the binding.
void bind(cy::abi::Host& host, CombatAdapter* adapter) noexcept;

}  // namespace cy::game_backend
