/* SPDX-License-Identifier: MIT */
/* A game module in C for the authored-play suites: six behaviours that ask for what a game asks
 * for.
 *
 *   Mover   at `ready`, a character where its node stands; then walks by the "move" action, and
 *           turns the camera on itself each frame
 *           exports: speed (0..10), found (its sibling "Crate" was there), airborne (ticks)
 *   Struck  counts the contacts its body began
 *           exports: hits, ready
 *   Visitor counts what it was told of triggers, and on tick `at` does `act` to itself:
 *           1 destroys its entity, 2 disables its node, 3 goes 50 m up, 4 enables its node again;
 *           5 puts its sibling "Cargo" 50 m up; 6 is every tick, and turns it a little further
 *           exports: act (0..6), at (0..1000), enters, exits, solid (contacts that were
 *           solved), character (1: it is a character where its node stands)
 *   Seeker  an agent of navigation world 0 that goes to where its sibling "Goal" stands, turning
 *           a little every tick
 *           exports: speed (0..10), character (as Visitor's), arrived, failed (events)
 *   Marked  outlines itself, and keeps where each frame's update found the pointer
 *           exports: x, y (window pixels), flags (CY_INPUT_POINTER_*), told (interface events)
 *   Maker   on tick `at` makes `many` copies of its sibling "Pattern", 1.2 m apart from where it
 *           stands itself, east; and on tick `until` (0: never) destroys them all
 *           exports: many (0..64), at, until (0..1000), made, refused (copies)
 *   Caller  goes on from the state in the player's file "state", if there is one. On tick `at`
 *           asks its host for `many`: 1 to start over, 2 to end; for 3 does nothing, for 4 enables
 *           its sibling "Sleeper", and for 5 makes an entity that is no node
 *           exports: a Maker's; made (its steps), refused (1 when the host would not)
 *
 *   Nest    copies its sibling "Crumb" at `ready`, and a Brood when it is created
 *
 * All that one knows is in what it serializes.
 */
#include <cy/abi/cy_abi.h>

#include <math.h>
#include <stddef.h>
#include <stdlib.h>
#include <string.h>

/* memset of a struct the same line sized; Annex K is optional and glibc has none of it. */
/* NOLINTBEGIN(clang-analyzer-security.insecureAPI.DeprecatedOrUnsafeBufferHandling) */

static const CyInterface* g_interface = NULL;

typedef struct Player {
    CyEngine engine;
    CyEntity entity;
    float speed;
    int64_t found;
    int64_t airborne;
    int64_t hits;
    int64_t ready;
    float act;
    float at;
    float character;
    int64_t ticks;
    int64_t enters;
    int64_t exits;
    int64_t solid;
    int64_t arrived;
    int64_t failed;
    float x;
    float y;
    int64_t flags;
    int64_t told;
    float until;
    int64_t made;
    int64_t refused;
    CyEntity copies[64];
} Player;

/* Where a node is: under its parent, and in the world as of the last tick. The reflected fields of
 * both are four of rotation, then translation. */
enum { kTranslation = 4 };
static const char* const kUnderParent = "cy::scene::LocalTransform";
static const char* const kInWorld = "cy::scene::WorldTransform";

static CyInstance player_create(CyEngine engine, CyEntity entity, void* user_data) {
    Player* self = (Player*)calloc(1, sizeof(Player));
    (void)user_data;
    if (self != NULL) {
        self->engine = engine;
        self->entity = entity;
        self->speed = 1.0f;
    }
    return (CyInstance)self;
}

static void player_destroy(CyInstance instance, void* user_data) {
    (void)user_data;
    free(instance);
}

static uint32_t player_serialize(CyInstance self, uint8_t* buffer, uint32_t capacity,
                                 void* user_data) {
    (void)user_data;
    if (buffer != NULL && capacity >= sizeof(Player)) {
        memcpy(buffer, self, sizeof(Player));
        memset(buffer + offsetof(Player, engine), 0, sizeof(CyEngine)); /* another in each run */
    }
    return (uint32_t)sizeof(Player);
}

static int32_t player_deserialize(CyInstance instance, const uint8_t* buffer, uint32_t size,
                                  uint32_t from_schema, void* user_data) {
    Player* self = (Player*)instance;
    const CyEngine engine = self->engine;
    const CyEntity entity = self->entity;
    (void)from_schema;
    (void)user_data;
    if (size != sizeof(Player)) {
        return CY_RESULT_INVALID_ARGUMENT;
    }
    memcpy(self, buffer, sizeof(Player));
    self->engine = engine;
    self->entity = entity;
    return CY_RESULT_OK;
}

static void idle(CyInstance self, float dt, void* user_data) {
    (void)self;
    (void)dt;
    (void)user_data;
}

static void read_position(const Player* self, CyEntity entity, const char* component, float* out) {
    CyWorld world = g_interface->engine_world(self->engine);
    const CyComponentTypeId place = g_interface->world_find_component(world, component);
    int axis = 0;
    for (axis = 0; axis < 3; ++axis) {
        (void)g_interface->component_get_f32(world, entity, place, (uint32_t)(kTranslation + axis),
                                             &out[axis]);
    }
}

/* Turned about the vertical, a little further each tick. */
static void turn(const Player* self) {
    CyWorld world = g_interface->engine_world(self->engine);
    const CyComponentTypeId place = g_interface->world_find_component(world, kUnderParent);
    const float half = 0.01f * (float)self->ticks;
    (void)g_interface->component_set_f32(world, self->entity, place, 1, sinf(half));
    (void)g_interface->component_set_f32(world, self->entity, place, 3, cosf(half));
}

/* A character 1.8 m high at the place `component` has: its start is a place in the world. */
static void stand_at(const Player* self, const char* component) {
    CyCharacterDesc desc;
    memset(&desc, 0, sizeof(desc));
    desc.struct_size = (uint32_t)sizeof(desc);
    desc.radius = 0.3f;
    desc.height = 1.8f;
    desc.start.rotation[3] = 1.0f;
    read_position(self, self->entity, component, desc.start.position);
    (void)g_interface->character_create(self->engine, self->entity, &desc);
}

static void stand(const Player* self) {
    stand_at(self, kInWorld);
}

static void mover_ready(CyInstance instance, void* user_data) {
    Player* self = (Player*)instance;
    CyEntity crate = CY_ENTITY_NULL;
    (void)user_data;
    stand(self);
    self->found =
        g_interface->node_find(self->engine, self->entity, "../Crate", &crate) == CY_RESULT_OK &&
        crate != CY_ENTITY_NULL;
}

static void mover_fixed_update(CyInstance instance, float dt, void* user_data) {
    Player* self = (Player*)instance;
    CyInputActionState move;
    CyCharacterInput input;
    CyCharacterState state;
    (void)dt;
    (void)user_data;
    memset(&move, 0, sizeof(move));
    move.struct_size = (uint32_t)sizeof(move);
    (void)g_interface->input_action_state_by_name(self->engine, 0, "move", &move);
    memset(&input, 0, sizeof(input));
    input.struct_size = (uint32_t)sizeof(input);
    input.desired_velocity[0] = move.value[0] * self->speed;
    input.desired_velocity[2] = -move.value[1] * self->speed;
    (void)g_interface->character_move(self->engine, self->entity, &input);
    memset(&state, 0, sizeof(state));
    state.struct_size = (uint32_t)sizeof(state);
    (void)g_interface->character_state(self->engine, self->entity, &state);
    self->airborne += state.ground == CY_GROUND_IN_AIR ? 1 : 0;
}

static void mover_frame_update(CyInstance instance, float dt, void* user_data) {
    Player* self = (Player*)instance;
    CyCamera camera = 0;
    CyCameraTarget target;
    (void)dt;
    (void)user_data;
    if (g_interface->camera_active(self->engine, &camera) != CY_RESULT_OK) {
        return;
    }
    memset(&target, 0, sizeof(target));
    target.struct_size = (uint32_t)sizeof(target);
    target.flags = CY_CAMERA_TARGET_FOLLOW_ENTITY;
    target.entity = self->entity;
    target.distance = 6.0f;
    (void)g_interface->camera_set_target(self->engine, camera, &target);
}

static int32_t mover_get(CyInstance instance, uint32_t index, CyVar* out, void* user_data) {
    const Player* self = (const Player*)instance;
    (void)user_data;
    memset(out, 0, sizeof(*out));
    if (index == 0) {
        out->type = CY_VAR_F32;
        out->payload.as_f32 = self->speed;
    } else {
        out->type = CY_VAR_I64;
        out->payload.as_i64 = index == 1 ? self->found : self->airborne;
    }
    return CY_RESULT_OK;
}

static int32_t mover_set(CyInstance instance, uint32_t index, const CyVar* value, void* user_data) {
    Player* self = (Player*)instance;
    (void)user_data;
    if (index != 0) {
        return CY_RESULT_INVALID_ARGUMENT;
    }
    self->speed = value->payload.as_f32;
    return CY_RESULT_OK;
}

static void struck_ready(CyInstance instance, void* user_data) {
    (void)user_data;
    ((Player*)instance)->ready += 1;
}

static void struck_collision(CyInstance instance, const CyCollisionEvent* event, void* user_data) {
    (void)user_data;
    ((Player*)instance)->hits += event->phase == CY_COLLISION_ENTER ? 1 : 0;
}

static int32_t struck_get(CyInstance instance, uint32_t index, CyVar* out, void* user_data) {
    const Player* self = (const Player*)instance;
    (void)user_data;
    memset(out, 0, sizeof(*out));
    out->type = CY_VAR_I64;
    out->payload.as_i64 = index == 0 ? self->hits : self->ready;
    return CY_RESULT_OK;
}

static int32_t struck_set(CyInstance instance, uint32_t index, const CyVar* value,
                          void* user_data) {
    (void)instance;
    (void)index;
    (void)value;
    (void)user_data;
    return CY_RESULT_INVALID_ARGUMENT;
}

static void visitor_ready(CyInstance instance, void* user_data) {
    const Player* self = (const Player*)instance;
    (void)user_data;
    if (self->character > 0.0f) {
        stand(self);
    }
}

/* `NodeFlags.enabled` of a node. */
static void set_enabled(const Player* self, CyEntity entity, bool enabled) {
    CyWorld world = g_interface->engine_world(self->engine);
    const CyComponentTypeId flags =
        g_interface->world_find_component(world, "cy::scene::NodeFlags");
    uint32_t field = 0;
    CyFieldDesc info;
    CyVar value;
    memset(&info, 0, sizeof(info));
    info.struct_size = (uint32_t)sizeof(info);
    while (g_interface->world_component_field(world, flags, field, &info) == CY_RESULT_OK &&
           strcmp(info.name, "enabled") != 0) {
        ++field;
    }
    memset(&value, 0, sizeof(value));
    value.type = CY_VAR_BOOL;
    value.payload.as_bool = enabled;
    (void)g_interface->component_set_var(world, entity, flags, field, &value);
}

static void put_up(const Player* self, CyEntity entity) {
    CyWorld world = g_interface->engine_world(self->engine);
    (void)g_interface->component_set_f32(
        world, entity, g_interface->world_find_component(world, "cy::scene::LocalTransform"),
        (uint32_t)(kTranslation + 1), 50.0f);
}

static void rise(const Player* self) {
    if (self->character > 0.0f) {
        (void)g_interface->character_destroy(self->engine, self->entity);
    }
    put_up(self, self->entity);
    if (self->character > 0.0f) {
        /* Written this tick, so the world does not have it yet; its node has no parent. */
        stand_at(self, kUnderParent);
    }
}

static void visitor_fixed_update(CyInstance instance, float dt, void* user_data) {
    Player* self = (Player*)instance;
    CyEntity cargo = CY_ENTITY_NULL;
    (void)dt;
    (void)user_data;
    self->ticks += 1;
    if ((int)self->act == 4 && self->ticks == 1) {
        set_enabled(self, self->entity, false);
    }
    if ((int)self->act == 6) {
        turn(self);
    }
    if (self->ticks != (int64_t)self->at) {
        return;
    }
    switch ((int)self->act) {
        case 1:
            (void)g_interface->world_destroy_entity(g_interface->engine_world(self->engine),
                                                    self->entity);
            break;
        case 2:
            set_enabled(self, self->entity, false);
            break;
        case 3:
            rise(self);
            break;
        case 4:
            set_enabled(self, self->entity, true);
            break;
        case 5:
            (void)g_interface->node_find(self->engine, self->entity, "../Cargo", &cargo);
            put_up(self, cargo);
            break;
        default:
            break;
    }
}

static void visitor_collision(CyInstance instance, const CyCollisionEvent* event, void* user_data) {
    Player* self = (Player*)instance;
    (void)user_data;
    if (event->trigger == 0) {
        self->solid += event->phase == CY_COLLISION_ENTER ? 1 : 0;
        return;
    }
    self->enters += event->phase == CY_COLLISION_ENTER ? 1 : 0;
    self->exits += event->phase == CY_COLLISION_EXIT ? 1 : 0;
}

static int32_t visitor_get(CyInstance instance, uint32_t index, CyVar* out, void* user_data) {
    const Player* self = (const Player*)instance;
    const float authored[] = {self->act, self->at, self->character};
    const int64_t counted[] = {self->enters, self->exits, self->solid};
    (void)user_data;
    memset(out, 0, sizeof(*out));
    if (index < 3) {
        out->type = CY_VAR_F32;
        out->payload.as_f32 = authored[index];
    } else {
        out->type = CY_VAR_I64;
        out->payload.as_i64 = counted[index - 3];
    }
    return CY_RESULT_OK;
}

static int32_t visitor_set(CyInstance instance, uint32_t index, const CyVar* value,
                           void* user_data) {
    Player* self = (Player*)instance;
    float* const authored[] = {&self->act, &self->at, &self->character};
    (void)user_data;
    if (index >= 3) {
        return CY_RESULT_INVALID_ARGUMENT;
    }
    *authored[index] = value->payload.as_f32;
    return CY_RESULT_OK;
}

static void seeker_ready(CyInstance instance, void* user_data) {
    const Player* self = (const Player*)instance;
    CyNavAgentParams params;
    visitor_ready(instance, user_data);
    memset(&params, 0, sizeof(params));
    params.struct_size = (uint32_t)sizeof(params);
    params.radius = 0.3f;
    params.height = 1.8f;
    params.max_speed = self->speed;
    params.max_acceleration = 50.0f;
    params.arrival_distance = 0.2f; /* a corner is cut by as much */
    (void)g_interface->nav_agent_configure(self->engine, self->entity, &params);
}

static void seek(const Player* self) {
    CyEntity goal = CY_ENTITY_NULL;
    float target[3] = {0.0f, 0.0f, 0.0f};
    (void)g_interface->node_find(self->engine, self->entity, "../Goal", &goal);
    read_position(self, goal, kInWorld, target);
    (void)g_interface->nav_agent_move_to(self->engine, self->entity, target);
}

static void seeker_fixed_update(CyInstance instance, float dt, void* user_data) {
    Player* self = (Player*)instance;
    CyNavAgentState state;
    (void)dt;
    (void)user_data;
    if (++self->ticks == 1) {
        seek(self);
    }
    turn(self);
    memset(&state, 0, sizeof(state));
    state.struct_size = (uint32_t)sizeof(state);
    if (g_interface->nav_agent_state(self->engine, self->entity, &state) != CY_RESULT_OK ||
        (state.flags & CY_NAV_AGENT_EVENT) == 0) {
        return;
    }
    self->arrived += state.status == CY_NAV_PATH_STATUS_ARRIVED ? 1 : 0;
    self->failed += state.status == CY_NAV_PATH_STATUS_FAILED ? 1 : 0;
}

static int32_t seeker_get(CyInstance instance, uint32_t index, CyVar* out, void* user_data) {
    const Player* self = (const Player*)instance;
    (void)user_data;
    memset(out, 0, sizeof(*out));
    if (index < 2) {
        out->type = CY_VAR_F32;
        out->payload.as_f32 = index == 0 ? self->speed : self->character;
    } else {
        out->type = CY_VAR_I64;
        out->payload.as_i64 = index == 2 ? self->arrived : self->failed;
    }
    return CY_RESULT_OK;
}

static int32_t seeker_set(CyInstance instance, uint32_t index, const CyVar* value,
                          void* user_data) {
    Player* self = (Player*)instance;
    (void)user_data;
    if (index >= 2) {
        return CY_RESULT_INVALID_ARGUMENT;
    }
    *(index == 0 ? &self->speed : &self->character) = value->payload.as_f32;
    return CY_RESULT_OK;
}

static void marked_ready(CyInstance instance, void* user_data) {
    const Player* self = (const Player*)instance;
    CyWorld world = g_interface->engine_world(self->engine);
    /* `HighlightKind::Selected`, and RGBA8 with red in the low byte. */
    const uint32_t mark[2] = {1, 0xFF00FF40u};
    (void)user_data;
    (void)g_interface->world_add_component(
        world, self->entity,
        g_interface->world_find_component(world, "cy::rendering::selection::SelectionHighlight"),
        mark);
}

static void marked_frame_update(CyInstance instance, float dt, void* user_data) {
    Player* self = (Player*)instance;
    CyInputPointer pointer;
    (void)dt;
    (void)user_data;
    memset(&pointer, 0, sizeof(pointer));
    pointer.struct_size = (uint32_t)sizeof(pointer);
    if (g_interface->input_pointer(self->engine, 0, &pointer) == CY_RESULT_OK) {
        self->x = pointer.position[0];
        self->y = pointer.position[1];
        self->flags = pointer.flags;
    }
}

static void marked_ui_event(CyInstance instance, const CyUiEvent* event, void* user_data) {
    Player* self = (Player*)instance;
    (void)event;
    (void)user_data;
    ++self->told;
}

static int32_t marked_get(CyInstance instance, uint32_t index, CyVar* out, void* user_data) {
    const Player* self = (const Player*)instance;
    (void)user_data;
    memset(out, 0, sizeof(*out));
    if (index < 2) {
        out->type = CY_VAR_F32;
        out->payload.as_f32 = index == 0 ? self->x : self->y;
    } else {
        out->type = CY_VAR_I64;
        out->payload.as_i64 = index == 2 ? self->flags : self->told;
    }
    return CY_RESULT_OK;
}

static int32_t marked_set(CyInstance instance, uint32_t index, const CyVar* value,
                          void* user_data) {
    (void)instance;
    (void)index;
    (void)value;
    (void)user_data;
    return CY_RESULT_INVALID_ARGUMENT;
}

static void make_copies(Player* self) {
    CyEntity pattern = CY_ENTITY_NULL;
    CyPrefab prefab = CY_PREFAB_NULL;
    CySpawnParams params;
    float at[3] = {0.0f, 0.0f, 0.0f};
    int index = 0;
    (void)g_interface->node_find(self->engine, self->entity, "../Pattern", &pattern);
    if (g_interface->spawn_prefab_of(self->engine, pattern, &prefab) != CY_RESULT_OK) {
        self->refused += 1;
        return;
    }
    read_position(self, self->entity, kInWorld, at);
    for (index = 0; index < (int)self->act; ++index) {
        memset(&params, 0, sizeof(params));
        params.struct_size = (uint32_t)sizeof(params);
        params.pose.position[0] = at[0] + (1.2f * (float)index);
        params.pose.position[1] = at[1];
        params.pose.position[2] = at[2];
        if (g_interface->spawn_instantiate(self->engine, prefab, &params, &self->copies[index]) ==
            CY_RESULT_OK) {
            self->made += 1;
        } else {
            self->refused += 1;
        }
    }
}

/* A copy of the sibling "Crumb", 7 m up. */
static void drop_crumb(CyEngine engine, CyEntity entity) {
    CyEntity crumb = CY_ENTITY_NULL;
    CyEntity made = CY_ENTITY_NULL;
    CyPrefab prefab = CY_PREFAB_NULL;
    CySpawnParams params;
    (void)g_interface->node_find(engine, entity, "../Crumb", &crumb);
    memset(&params, 0, sizeof(params));
    params.struct_size = (uint32_t)sizeof(params);
    params.pose.position[1] = 7.0f;
    if (g_interface->spawn_prefab_of(engine, crumb, &prefab) == CY_RESULT_OK) {
        (void)g_interface->spawn_instantiate(engine, prefab, &params, &made);
    }
}

static void nest_ready(CyInstance instance, void* user_data) {
    const Player* self = (const Player*)instance;
    (void)user_data;
    drop_crumb(self->engine, self->entity);
}

static CyInstance brood_create(CyEngine engine, CyEntity entity, void* user_data) {
    drop_crumb(engine, entity);
    return player_create(engine, entity, user_data);
}

static void maker_fixed_update(CyInstance instance, float dt, void* user_data) {
    Player* self = (Player*)instance;
    int64_t index = 0;
    (void)dt;
    (void)user_data;
    self->ticks += 1;
    if (self->ticks == (int64_t)self->at) {
        make_copies(self);
    }
    if (self->ticks == (int64_t)self->until) {
        for (index = 0; index < self->made; ++index) {
            (void)g_interface->spawn_destroy(self->engine, self->copies[index]);
        }
    }
}

static int32_t maker_get(CyInstance instance, uint32_t index, CyVar* out, void* user_data) {
    const Player* self = (const Player*)instance;
    const float authored[] = {self->act, self->at, self->until};
    (void)user_data;
    memset(out, 0, sizeof(*out));
    if (index < 3) {
        out->type = CY_VAR_F32;
        out->payload.as_f32 = authored[index];
    } else {
        out->type = CY_VAR_I64;
        out->payload.as_i64 = index == 3 ? self->made : self->refused;
    }
    return CY_RESULT_OK;
}

static int32_t maker_set(CyInstance instance, uint32_t index, const CyVar* value, void* user_data) {
    Player* self = (Player*)instance;
    float* const authored[] = {&self->act, &self->at, &self->until};
    (void)user_data;
    if (index >= 3) {
        return CY_RESULT_INVALID_ARGUMENT;
    }
    *authored[index] = value->payload.as_f32;
    return CY_RESULT_OK;
}

/* A tower: whose it is, the health it is left with, and how far it sees. Side 0's shoots, and so
 * does one that sees far. The picture is what side 0 sees, from above. */
static void tower_ready(CyInstance instance, void* user_data) {
    Player* self = (Player*)instance;
    const uint32_t side = (uint32_t)self->act;
    CyCombatSpec spec;
    CyFogVision vision;
    (void)user_data;
    memset(&spec, 0, sizeof(spec));
    spec.struct_size = (uint32_t)sizeof(spec);
    spec.flags = CY_COMBAT_STRUCTURE;
    spec.side = side;
    spec.health = 100;
    spec.half_extents[0] = 0.5f;
    spec.half_extents[1] = 0.5f;
    if (side == 0 || self->until > 10) {
        spec.damage = 5;
        spec.cooldown = 10.0f;
        spec.range = 40.0f;
        spec.sight = 40.0f;
        spec.projectile_speed = 2.0f;
        spec.projectile_arc = 0.5f;
        (void)g_interface->node_find(self->engine, self->entity, "../Arrow", &spec.projectile);
    }
    if (side == 0) {
        (void)g_interface->fog_show(self->engine, 1);
    }
    (void)g_interface->combat_arm(self->engine, self->entity, &spec);
    (void)g_interface->combat_set_health(self->engine, self->entity, (uint32_t)self->at);
    (void)g_interface->combat_show_side(self->engine, side, 0x102030u + side);
    memset(&vision, 0, sizeof(vision));
    vision.struct_size = (uint32_t)sizeof(vision);
    vision.team = side + 1;
    vision.reveal_radius = (int64_t)self->until * ((int64_t)1 << 32);
    self->refused =
        g_interface->fog_set_vision(self->engine, self->entity, &vision) == CY_RESULT_OK ? 0 : 1;
}

static void tower_frame_update(CyInstance instance, float dt, void* user_data) {
    const Player* self = (const Player*)instance;
    const CyPose above = {{10.0f, 40.0f, 10.0f}, {-0.70710678f, 0.0f, 0.0f, 0.70710678f}};
    CyCamera camera = 0;
    (void)dt;
    (void)user_data;
    if (g_interface->camera_active(self->engine, &camera) == CY_RESULT_OK) {
        (void)g_interface->camera_set_pose(self->engine, camera, &above);
    }
}

/* What a Caller goes on from. A file is not read in a step. */
static void* g_state = NULL;
static uint64_t g_state_size = 0;

static void caller_ready(CyInstance instance, void* user_data) {
    const Player* self = (const Player*)instance;
    (void)user_data;
    if (g_interface->user_data_read(self->engine, "state", NULL, 0, &g_state_size) ==
        CY_RESULT_OK) {
        g_state = malloc((size_t)g_state_size);
        (void)g_interface->user_data_read(self->engine, "state", g_state, g_state_size,
                                          &g_state_size);
    }
}

/* A Caller asks its host in the step `at`: for `many` less one, a CyPlayRequest. Or see above. */
static void caller_fixed_update(CyInstance instance, float dt, void* user_data) {
    Player* self = (Player*)instance;
    (void)dt;
    (void)user_data;
    self->made += 1;
    if (g_state != NULL) {
        self->refused =
            (int64_t)g_interface->play_state_restore(self->engine, g_state, g_state_size);
        free(g_state);
        g_state = NULL;
        return;
    }
    if (self->made != (int64_t)self->at || (int)self->act == 3) {
        return;
    }
    if ((int)self->act == 4) {
        CyEntity sleeper = CY_ENTITY_NULL;
        (void)g_interface->node_find(self->engine, self->entity, "../Sleeper", &sleeper);
        set_enabled(self, sleeper, true);
    } else if ((int)self->act == 5) {
        (void)g_interface->world_create_entity(g_interface->engine_world(self->engine));
    } else {
        self->refused =
            g_interface->play_request(self->engine, (uint32_t)self->act - 1U) == CY_RESULT_OK ? 0
                                                                                              : 1;
    }
}

static CyExportDesc export_of(const char* name, uint32_t type, double most) {
    CyExportDesc desc;
    memset(&desc, 0, sizeof(desc));
    desc.struct_size = (uint32_t)sizeof(desc);
    desc.type = type;
    desc.flags = most > 0.0 ? CY_EXPORT_RANGE : 0;
    desc.range_max = most;
    desc.name = name;
    return desc;
}

static void module_initialize(CyEngine engine, CyInitLevel level, void* user_data) {
    CyBehaviourVTable vtable;
    const CyExportDesc mover[] = {export_of("speed", CY_VAR_F32, 10.0),
                                  export_of("found", CY_VAR_I64, 0.0),
                                  export_of("airborne", CY_VAR_I64, 0.0)};
    const CyExportDesc struck[] = {export_of("hits", CY_VAR_I64, 0.0),
                                   export_of("ready", CY_VAR_I64, 0.0)};
    const CyExportDesc visitor[] = {
        export_of("act", CY_VAR_F32, 6.0),       export_of("at", CY_VAR_F32, 1000.0),
        export_of("character", CY_VAR_F32, 1.0), export_of("enters", CY_VAR_I64, 0.0),
        export_of("exits", CY_VAR_I64, 0.0),     export_of("solid", CY_VAR_I64, 0.0)};
    const CyExportDesc seeker[] = {
        export_of("speed", CY_VAR_F32, 10.0), export_of("character", CY_VAR_F32, 1.0),
        export_of("arrived", CY_VAR_I64, 0.0), export_of("failed", CY_VAR_I64, 0.0)};
    const CyExportDesc marked[] = {export_of("x", CY_VAR_F32, 0.0), export_of("y", CY_VAR_F32, 0.0),
                                   export_of("flags", CY_VAR_I64, 0.0),
                                   export_of("told", CY_VAR_I64, 0.0)};
    const CyExportDesc maker[] = {
        export_of("many", CY_VAR_F32, 64.0), export_of("at", CY_VAR_F32, 1000.0),
        export_of("until", CY_VAR_F32, 1000.0), export_of("made", CY_VAR_I64, 0.0),
        export_of("refused", CY_VAR_I64, 0.0)};
    (void)user_data;
    if (level != CY_INIT_LEVEL_SCENE) {
        return;
    }
    memset(&vtable, 0, sizeof(vtable));
    vtable.struct_size = (uint32_t)sizeof(vtable);
    vtable.schema_version = 1;
    vtable.create = &player_create;
    vtable.destroy = &player_destroy;
    vtable.serialize = &player_serialize;
    vtable.deserialize = &player_deserialize;
    vtable.fixed_update = &mover_fixed_update;
    vtable.frame_update = &mover_frame_update;
    vtable.ready = &mover_ready;
    vtable.export_count = 3;
    vtable.exports = mover;
    vtable.get_export = &mover_get;
    vtable.set_export = &mover_set;
    (void)g_interface->register_behaviour(engine, "Mover", &vtable);

    vtable.fixed_update = &idle;
    vtable.frame_update = NULL;
    vtable.ready = &struck_ready;
    vtable.collision = &struck_collision;
    vtable.export_count = 2;
    vtable.exports = struck;
    vtable.get_export = &struck_get;
    vtable.set_export = &struck_set;
    (void)g_interface->register_behaviour(engine, "Struck", &vtable);

    vtable.fixed_update = &visitor_fixed_update;
    vtable.ready = &visitor_ready;
    vtable.collision = &visitor_collision;
    vtable.export_count = 6;
    vtable.exports = visitor;
    vtable.get_export = &visitor_get;
    vtable.set_export = &visitor_set;
    (void)g_interface->register_behaviour(engine, "Visitor", &vtable);

    vtable.fixed_update = &seeker_fixed_update;
    vtable.ready = &seeker_ready;
    vtable.collision = NULL;
    vtable.export_count = 4;
    vtable.exports = seeker;
    vtable.get_export = &seeker_get;
    vtable.set_export = &seeker_set;
    (void)g_interface->register_behaviour(engine, "Seeker", &vtable);

    vtable.fixed_update = &idle;
    vtable.frame_update = &marked_frame_update;
    vtable.ready = &marked_ready;
    vtable.ui_event = &marked_ui_event;
    vtable.export_count = 4;
    vtable.exports = marked;
    vtable.get_export = &marked_get;
    vtable.set_export = &marked_set;
    (void)g_interface->register_behaviour(engine, "Marked", &vtable);

    vtable.fixed_update = &maker_fixed_update;
    vtable.frame_update = NULL;
    vtable.ready = NULL;
    vtable.ui_event = NULL;
    vtable.export_count = 5;
    vtable.exports = maker;
    vtable.get_export = &maker_get;
    vtable.set_export = &maker_set;
    (void)g_interface->register_behaviour(engine, "Maker", &vtable);

    vtable.fixed_update = &caller_fixed_update;
    vtable.ready = &caller_ready;
    (void)g_interface->register_behaviour(engine, "Caller", &vtable);

    vtable.fixed_update = &idle;
    vtable.frame_update = &tower_frame_update;
    vtable.ready = &tower_ready;
    (void)g_interface->register_behaviour(engine, "Tower", &vtable);

    vtable.frame_update = NULL;
    vtable.ready = &nest_ready;
    (void)g_interface->register_behaviour(engine, "Nest", &vtable);
    vtable.ready = NULL;
    vtable.create = &brood_create;
    (void)g_interface->register_behaviour(engine, "Brood", &vtable);
}

static void module_shutdown(CyEngine engine, CyInitLevel level, void* user_data) {
    (void)engine;
    (void)level;
    (void)user_data;
}

bool cy_module_entry(const CyInterface* iface, CyEngine engine, CyModuleInit* out_init);

bool cy_module_entry(const CyInterface* iface, CyEngine engine, CyModuleInit* out_init) {
    (void)engine;
    g_interface = iface;
    memset(out_init, 0, sizeof(*out_init));
    out_init->struct_size = (uint32_t)sizeof(*out_init);
    out_init->abi_major = CY_ABI_MAJOR;
    out_init->abi_minor = CY_ABI_MINOR;
    out_init->initialize = &module_initialize;
    out_init->shutdown = &module_shutdown;
    return true;
}

void cy_module_shutdown(void);

void cy_module_shutdown(void) {
    g_interface = NULL;
}

/* NOLINTEND(clang-analyzer-security.insecureAPI.DeprecatedOrUnsafeBufferHandling) */
