/* SPDX-License-Identifier: MIT */
/* A game module in C for the authored-play suite: two behaviours that ask for what a game asks for.
 *
 *   Mover   at `ready`, a character where its node stands; then walks by the "move" action, and
 *           turns the camera on itself each frame
 *           exports: speed (0..10), found (its sibling "Crate" was there), airborne (ticks)
 *   Struck  counts the contacts its body began
 *           exports: hits, ready
 */
#include <cy/abi/cy_abi.h>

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
} Player;

/* LocalTransform's reflected fields: four of rotation, then translation. */
enum { kTranslation = 4 };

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

/* The vtable gives the type. NOLINTNEXTLINE(readability-non-const-parameter) */
static uint32_t player_serialize(CyInstance self, uint8_t* buffer, uint32_t capacity,
                                 void* user_data) {
    (void)self;
    (void)buffer;
    (void)capacity;
    (void)user_data;
    return 0;
}

static int32_t player_deserialize(CyInstance self, const uint8_t* buffer, uint32_t size,
                                  uint32_t from_schema, void* user_data) {
    (void)self;
    (void)buffer;
    (void)size;
    (void)from_schema;
    (void)user_data;
    return CY_RESULT_OK;
}

static void idle(CyInstance self, float dt, void* user_data) {
    (void)self;
    (void)dt;
    (void)user_data;
}

static void mover_ready(CyInstance instance, void* user_data) {
    Player* self = (Player*)instance;
    CyCharacterDesc desc;
    CyEntity crate = CY_ENTITY_NULL;
    CyWorld world = g_interface->engine_world(self->engine);
    const CyComponentTypeId place =
        g_interface->world_find_component(world, "cy::scene::LocalTransform");
    int axis = 0;
    (void)user_data;
    memset(&desc, 0, sizeof(desc));
    desc.struct_size = (uint32_t)sizeof(desc);
    desc.radius = 0.3f;
    desc.height = 1.8f;
    desc.start.rotation[3] = 1.0f;
    for (axis = 0; axis < 3; ++axis) {
        (void)g_interface->component_get_f32(world, self->entity, place,
                                             (uint32_t)(kTranslation + axis),
                                             &desc.start.position[axis]);
    }
    (void)g_interface->character_create(self->engine, self->entity, &desc);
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
