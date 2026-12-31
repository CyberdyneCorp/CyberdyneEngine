/* SPDX-License-Identifier: MIT */
/* A game module in C for integration.packaged_play, in place of the level's Swift.
 *
 *   Guard   at `ready`, an animator over the rig "guard"; each event of its animation stokes the
 *           fire, its sibling "Embers", and the second ends the "Breeze" of a level that has one
 *           exports: events (how many it was given), density (the fire's, as it last read it), and
 *           speed, which the level sets and this one does nothing with
 */
#include <cy/abi/cy_abi.h>

#include <stdlib.h>
#include <string.h>

/* memset of a struct the same line sized; Annex K is optional and glibc has none of it. */
/* NOLINTBEGIN(clang-analyzer-security.insecureAPI.DeprecatedOrUnsafeBufferHandling) */

static const CyInterface* g_interface = NULL;

static const float kStoked = 7.0f;

typedef struct Guard {
    CyEngine engine;
    CyEntity entity;
    int64_t events;
    float density;
} Guard;

static CyInstance guard_create(CyEngine engine, CyEntity entity, void* user_data) {
    Guard* self = (Guard*)calloc(1, sizeof(Guard));
    (void)user_data;
    if (self != NULL) {
        self->engine = engine;
        self->entity = entity;
    }
    return (CyInstance)self;
}

static void guard_destroy(CyInstance instance, void* user_data) {
    (void)user_data;
    free(instance);
}

/* The vtable gives the type. NOLINTNEXTLINE(readability-non-const-parameter) */
static uint32_t guard_serialize(CyInstance self, uint8_t* buffer, uint32_t capacity,
                                void* user_data) {
    (void)self;
    (void)buffer;
    (void)capacity;
    (void)user_data;
    return 0;
}

static int32_t guard_deserialize(CyInstance self, const uint8_t* buffer, uint32_t size,
                                 uint32_t from_schema, void* user_data) {
    (void)self;
    (void)buffer;
    (void)size;
    (void)from_schema;
    (void)user_data;
    return CY_RESULT_OK;
}

static void guard_ready(CyInstance instance, void* user_data) {
    const Guard* self = (const Guard*)instance;
    CyAnimatorDesc desc;
    (void)user_data;
    memset(&desc, 0, sizeof(desc));
    desc.struct_size = (uint32_t)sizeof(desc);
    desc.rig = "guard";
    (void)g_interface->animation_attach(self->engine, self->entity, &desc);
}

static void guard_fixed_update(CyInstance instance, float dt, void* user_data) {
    const Guard* self = (const Guard*)instance;
    CyEntity breeze = CY_ENTITY_NULL;
    (void)dt;
    (void)user_data;
    if (self->events > 1 && g_interface->node_find(self->engine, self->entity, "../Breeze",
                                                   &breeze) == CY_RESULT_OK) {
        (void)g_interface->spawn_destroy(self->engine, breeze);
    }
}

static void guard_frame_update(CyInstance instance, float dt, void* user_data) {
    Guard* self = (Guard*)instance;
    CyEntity fire = CY_ENTITY_NULL;
    CyVar density;
    uint32_t count = 0;
    (void)dt;
    (void)user_data;
    (void)g_interface->animation_events(self->engine, NULL, 0, &count);
    self->events += count;
    if (g_interface->node_find(self->engine, self->entity, "../Embers", &fire) != CY_RESULT_OK) {
        return;
    }
    memset(&density, 0, sizeof(density));
    if (count > 0) {
        density.type = CY_VAR_F32;
        density.payload.as_f32 = kStoked;
        (void)g_interface->vfx_effect_parameter_set(self->engine, fire, "", "density", &density);
    }
    if (g_interface->vfx_effect_parameter_get(self->engine, fire, "", "density", &density) ==
        CY_RESULT_OK) {
        self->density = density.payload.as_f32;
    }
}

static int32_t guard_get(CyInstance instance, uint32_t index, CyVar* out, void* user_data) {
    const Guard* self = (const Guard*)instance;
    (void)user_data;
    memset(out, 0, sizeof(*out));
    if (index == 0) {
        out->type = CY_VAR_I64;
        out->payload.as_i64 = self->events;
    } else {
        out->type = CY_VAR_F32;
        out->payload.as_f32 = index == 1 ? self->density : 0.0f;
    }
    return CY_RESULT_OK;
}

static int32_t guard_set(CyInstance instance, uint32_t index, const CyVar* value, void* user_data) {
    (void)instance;
    (void)value;
    (void)user_data;
    return index == 2 ? CY_RESULT_OK : CY_RESULT_INVALID_ARGUMENT;
}

static void module_initialize(CyEngine engine, CyInitLevel level, void* user_data) {
    CyBehaviourVTable vtable;
    CyExportDesc exports[3];
    (void)user_data;
    if (level != CY_INIT_LEVEL_SCENE) {
        return;
    }
    memset(exports, 0, sizeof(exports));
    exports[0].struct_size = (uint32_t)sizeof(exports[0]);
    exports[0].type = CY_VAR_I64;
    exports[0].name = "events";
    exports[1].struct_size = (uint32_t)sizeof(exports[1]);
    exports[1].type = CY_VAR_F32;
    exports[1].name = "density";
    exports[2].struct_size = (uint32_t)sizeof(exports[2]);
    exports[2].type = CY_VAR_F32;
    exports[2].name = "speed";
    memset(&vtable, 0, sizeof(vtable));
    vtable.struct_size = (uint32_t)sizeof(vtable);
    vtable.schema_version = 1;
    vtable.create = &guard_create;
    vtable.destroy = &guard_destroy;
    vtable.serialize = &guard_serialize;
    vtable.deserialize = &guard_deserialize;
    vtable.ready = &guard_ready;
    vtable.fixed_update = &guard_fixed_update;
    vtable.frame_update = &guard_frame_update;
    vtable.export_count = 3;
    vtable.exports = exports;
    vtable.get_export = &guard_get;
    vtable.set_export = &guard_set;
    (void)g_interface->register_behaviour(engine, "Guard", &vtable);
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
