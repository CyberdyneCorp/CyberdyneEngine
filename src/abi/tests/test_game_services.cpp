// SPDX-License-Identifier: MIT
// ABI 1.3's game services: the rules every entry shares. `add-swift-game-api`.
//
// The per-service suites (test_game_<group>.cpp, one per implementer) test their thunks against
// fake backends. This file tests what they all stand on — the table carries every 1.3 entry, the
// phase check refuses what it should and nothing else, and `struct_size` is honoured in both
// directions — so a group's suite can take those as given rather than re-proving them seven times.

#include <cy/abi/cy_abi.h>
#include <cy/abi/errors.h>
#include <cy/abi/game/services.h>
#include <cy/abi/game/ui.h>
#include <cy/abi/host.h>
#include <cy/core/memory/system_allocator.h>
#include <cy/test/test.h>

#include <cstddef>
#include <cstring>

namespace {

const CyInterface& table() noexcept {
    const CyInterface* iface = cy_get_interface(CY_ABI_MAJOR, CY_ABI_MINOR);
    CY_REQUIRE(iface != nullptr);
    return *iface;
}

}  // namespace

CY_TEST_CASE("the 1.3 table carries every game-service entry, after every 1.2 entry") {
    const CyInterface& iface = table();
    CY_CHECK_GE(iface.header.abi_minor, 3U);
    CY_CHECK_EQ(iface.header.table_size, sizeof(CyInterface));

    // Appended, never inserted: the first 1.3 entry comes straight after the last 1.2 one.
    CY_CHECK_EQ(offsetof(CyInterface, time_get),
                offsetof(CyInterface, service_poll) + sizeof(void*));

    // Every entry is set. A null here is a table initialiser that fell out of step with the header.
    const bool entries[] = {
        iface.time_get != nullptr,
        iface.input_find_action != nullptr,
        iface.input_action_state != nullptr,
        iface.input_action_state_by_name != nullptr,
        iface.input_pointer != nullptr,
        iface.input_modifiers != nullptr,
        iface.input_find_context != nullptr,
        iface.input_push_context != nullptr,
        iface.input_pop_context != nullptr,
        iface.camera_active != nullptr,
        iface.camera_view != nullptr,
        iface.camera_screen_to_ray != nullptr,
        iface.camera_world_to_screen != nullptr,
        iface.camera_set_target != nullptr,
        iface.camera_set_pose != nullptr,
        iface.camera_clear_pose != nullptr,
        iface.physics_raycast != nullptr,
        iface.physics_raycast_all != nullptr,
        iface.physics_shape_cast != nullptr,
        iface.physics_overlap != nullptr,
        iface.nav_find_path != nullptr,
        iface.nav_request_path != nullptr,
        iface.nav_poll_path != nullptr,
        iface.nav_cancel_path != nullptr,
        iface.nav_agent_configure != nullptr,
        iface.nav_agent_move_to != nullptr,
        iface.nav_agent_stop != nullptr,
        iface.nav_agent_state != nullptr,
        iface.audio_find_cue != nullptr,
        iface.audio_play != nullptr,
        iface.audio_stop != nullptr,
        iface.audio_voice_playing != nullptr,
        iface.audio_find_bus != nullptr,
        iface.audio_set_bus_volume != nullptr,
        iface.spawn_resolve != nullptr,
        iface.spawn_instantiate != nullptr,
        iface.spawn_instantiate_many != nullptr,
        iface.spawn_destroy != nullptr,
    };
    CY_CHECK_EQ(sizeof(entries) / sizeof(entries[0]), 38U);
    for (const bool set : entries) {
        CY_CHECK(set);
    }
    // The 1.4 VFX entries follow the complete 1.3 game-service prefix.
    CY_CHECK_EQ(offsetof(CyInterface, spawn_destroy) + sizeof(void*),
                offsetof(CyInterface, vfx_effect_parameter_set));
    // And the 1.5 entries follow the 1.4 ones.
    CY_CHECK_EQ(offsetof(CyInterface, vfx_effect_parameter_get) + sizeof(void*),
                offsetof(CyInterface, register_system));
}

CY_TEST_CASE("the 1.5 table appends systems, nodes, bodies and characters after every 1.4 entry") {
    const CyInterface& iface = table();
    CY_CHECK_GE(iface.header.abi_minor, 5U);
    CY_CHECK_EQ(iface.header.table_size, sizeof(CyInterface));
    const bool entries[] = {
        iface.register_system != nullptr,      iface.node_find != nullptr,
        iface.physics_apply_force != nullptr,  iface.physics_apply_impulse != nullptr,
        iface.physics_apply_torque != nullptr, iface.physics_set_velocity != nullptr,
        iface.physics_get_velocity != nullptr, iface.character_create != nullptr,
        iface.character_destroy != nullptr,    iface.character_move != nullptr,
        iface.character_state != nullptr,
    };
    CY_CHECK_EQ(sizeof(entries) / sizeof(entries[0]), 11U);
    for (const bool set : entries) {
        CY_CHECK(set);
    }
    // Appended, never inserted: the first 1.5 entry is one pointer after the last 1.4 one, and the
    // last 1.5 entry is followed directly by the first 1.6 one, so nothing was declared and not
    // listed. test_game_ui.cpp holds the 1.6 entries together, and the case below holds the 1.7
    // ones to the end of the table.
    CY_CHECK_EQ(offsetof(CyInterface, register_system),
                offsetof(CyInterface, vfx_effect_parameter_get) + sizeof(void*));
    CY_CHECK_EQ(offsetof(CyInterface, character_state) + sizeof(void*),
                offsetof(CyInterface, ui_root));
}

CY_TEST_CASE("the 1.7 table appends animation after every 1.6 entry") {
    const CyInterface& iface = table();
    CY_CHECK_GE(iface.header.abi_minor, 7U);
    CY_CHECK_EQ(iface.header.table_size, sizeof(CyInterface));
    const bool entries[] = {
        iface.animation_attach != nullptr,
        iface.animation_detach != nullptr,
        iface.animation_play != nullptr,
        iface.animation_stop != nullptr,
        iface.animation_set_float != nullptr,
        iface.animation_set_bool != nullptr,
        iface.animation_fire_trigger != nullptr,
        iface.animation_get_float != nullptr,
        iface.animation_state != nullptr,
        iface.animation_events != nullptr,
        iface.animation_root_motion != nullptr,
        iface.animation_take_root_motion != nullptr,
        iface.animation_set_root_motion != nullptr,
        iface.animation_joint_pose != nullptr,
    };
    CY_CHECK_EQ(sizeof(entries) / sizeof(entries[0]), 14U);
    for (const bool set : entries) {
        CY_CHECK(set);
    }
    // Appended, never inserted: the first 1.7 entry is one pointer after the last 1.6 one, and the
    // last 1.7 entry is followed directly by the first 1.8 one, so nothing was declared and not
    // listed. The case below holds the 1.8 entries to the end of the table.
    CY_CHECK_EQ(offsetof(CyInterface, animation_attach),
                offsetof(CyInterface, ui_set_focus) + sizeof(void*));
    CY_CHECK_EQ(offsetof(CyInterface, animation_joint_pose) + sizeof(void*),
                offsetof(CyInterface, component_get_fixed));
}

CY_TEST_CASE(
    "the 1.8 table appends deterministic math and the lockstep path after every 1.7 entry") {
    const CyInterface& iface = table();
    CY_CHECK_GE(iface.header.abi_minor, 8U);
    CY_CHECK_EQ(iface.header.table_size, sizeof(CyInterface));
    const bool entries[] = {
        iface.component_get_fixed != nullptr,
        iface.component_set_fixed != nullptr,
        iface.detmath_kernel_version != nullptr,
        iface.detmath_sqrt != nullptr,
        iface.detmath_sin != nullptr,
        iface.detmath_cos != nullptr,
        iface.detmath_tan != nullptr,
        iface.detmath_atan != nullptr,
        iface.detmath_atan2 != nullptr,
        iface.detmath_asin != nullptr,
        iface.detmath_acos != nullptr,
        iface.detmath_exp2 != nullptr,
        iface.detmath_log2 != nullptr,
        iface.detmath_exp != nullptr,
        iface.detmath_log != nullptr,
        iface.detmath_pow != nullptr,
        iface.detmath_evaluate != nullptr,
        iface.lockstep_enlist != nullptr,
        iface.lockstep_order != nullptr,
        iface.lockstep_unit != nullptr,
        iface.lockstep_status != nullptr,
    };
    CY_CHECK_EQ(sizeof(entries) / sizeof(entries[0]), 21U);
    for (const bool set : entries) {
        CY_CHECK(set);
    }
    CY_CHECK_EQ(offsetof(CyInterface, lockstep_status) + sizeof(void*),
                offsetof(CyInterface, gi_get_settings));
}

CY_TEST_CASE("the 1.9 table appends global illumination after every 1.8 entry") {
    const CyInterface& iface = table();
    CY_CHECK_GE(iface.header.abi_minor, 9U);
    CY_CHECK_EQ(iface.header.table_size, sizeof(CyInterface));
    const bool entries[] = {
        iface.gi_get_settings != nullptr,      iface.gi_set_settings != nullptr,
        iface.gi_volume_create != nullptr,     iface.gi_volume_update != nullptr,
        iface.gi_volume_destroy != nullptr,    iface.gi_object_set_class != nullptr,
        iface.gi_object_class != nullptr,      iface.gi_emission_set != nullptr,
        iface.gi_sample_irradiance != nullptr, iface.gi_status != nullptr,
    };
    CY_CHECK_EQ(sizeof(entries) / sizeof(entries[0]), 10U);
    for (const bool set : entries) {
        CY_CHECK(set);
    }
    CY_CHECK_EQ(offsetof(CyInterface, gi_status) + sizeof(void*),
                offsetof(CyInterface, fog_set_vision));
}

CY_TEST_CASE("the 1.10 table appends fog of war after every 1.9 entry") {
    const CyInterface& iface = table();
    CY_CHECK_GE(iface.header.abi_minor, 10U);
    CY_CHECK_EQ(iface.header.table_size, sizeof(CyInterface));
    const bool entries[] = {
        iface.fog_set_vision != nullptr, iface.fog_get_vision != nullptr, iface.fog_cell != nullptr,
        iface.fog_sight != nullptr,      iface.fog_status != nullptr,
    };
    CY_CHECK_EQ(sizeof(entries) / sizeof(entries[0]), 5U);
    for (const bool set : entries) {
        CY_CHECK(set);
    }
    CY_CHECK_EQ(offsetof(CyInterface, fog_status) + sizeof(void*),
                offsetof(CyInterface, light_spawn));
}

CY_TEST_CASE("the 1.11 table appends lights after every 1.10 entry") {
    const CyInterface& iface = table();
    CY_CHECK_GE(iface.header.abi_minor, 11U);
    CY_CHECK_EQ(iface.header.table_size, sizeof(CyInterface));
    const bool entries[] = {
        iface.light_spawn != nullptr, iface.light_update != nullptr, iface.light_destroy != nullptr,
        iface.light_alive != nullptr, iface.light_status != nullptr,
    };
    CY_CHECK_EQ(sizeof(entries) / sizeof(entries[0]), 5U);
    for (const bool set : entries) {
        CY_CHECK(set);
    }
    CY_CHECK_EQ(offsetof(CyInterface, light_status) + sizeof(void*),
                offsetof(CyInterface, ui_load_document));
}

CY_TEST_CASE("the 1.12 table appends the widget toolkit after every 1.11 entry") {
    const CyInterface& iface = table();
    CY_CHECK_GE(iface.header.abi_minor, 12U);
    CY_CHECK_EQ(iface.header.table_size, sizeof(CyInterface));
    const bool entries[] = {
        iface.ui_load_document != nullptr,
        iface.ui_load_stylesheet != nullptr,
        iface.ui_find != nullptr,
        iface.ui_create_widget != nullptr,
        iface.ui_widget_set_text != nullptr,
        iface.ui_widget_text != nullptr,
        iface.ui_widget_set_value != nullptr,
        iface.ui_widget_value != nullptr,
        iface.ui_widget_set_selected != nullptr,
        iface.ui_widget_selected != nullptr,
        iface.ui_widget_set_items != nullptr,
        iface.ui_widget_set_enabled != nullptr,
        iface.ui_widget_set_classes != nullptr,
        iface.ui_widget_open != nullptr,
        iface.ui_widget_animate != nullptr,
        iface.ui_navigate != nullptr,
    };
    CY_CHECK_EQ(sizeof(entries) / sizeof(entries[0]), 16U);
    for (const bool set : entries) {
        CY_CHECK(set);
    }
    CY_CHECK_EQ(offsetof(CyInterface, ui_navigate) + sizeof(void*),
                offsetof(CyInterface, first_person_configure));
}

CY_TEST_CASE("the 1.13 table appends the first-person camera after every 1.12 entry") {
    const CyInterface& iface = table();
    CY_CHECK_GE(iface.header.abi_minor, 13U);
    CY_CHECK_EQ(iface.header.table_size, sizeof(CyInterface));
    const bool entries[] = {
        iface.first_person_configure != nullptr, iface.first_person_input != nullptr,
        iface.first_person_kick != nullptr,      iface.first_person_reset != nullptr,
        iface.first_person_state != nullptr,     iface.first_person_release != nullptr,
        iface.viewmodel_configure != nullptr,    iface.viewmodel_get != nullptr,
    };
    CY_CHECK_EQ(sizeof(entries) / sizeof(entries[0]), 8U);
    for (const bool set : entries) {
        CY_CHECK(set);
    }
    CY_CHECK_EQ(offsetof(CyInterface, viewmodel_get) + sizeof(void*),
                offsetof(CyInterface, animation_aim_at));
}

CY_TEST_CASE("the 1.14 table appends foot placement and aim after every 1.13 entry") {
    const CyInterface& iface = table();
    CY_CHECK_GE(iface.header.abi_minor, 14U);
    CY_CHECK_EQ(iface.header.table_size, sizeof(CyInterface));
    CY_CHECK(iface.animation_aim_at != nullptr);
    CY_CHECK(iface.animation_foot_placement != nullptr);
    CY_CHECK_EQ(offsetof(CyInterface, animation_aim_at) + sizeof(void*),
                offsetof(CyInterface, animation_foot_placement));
    CY_CHECK_EQ(offsetof(CyInterface, animation_foot_placement) + sizeof(void*),
                offsetof(CyInterface, effect_find));
}

CY_TEST_CASE("the 1.15 table appends effects and decals after every 1.14 entry") {
    const CyInterface& iface = table();
    CY_CHECK_GE(iface.header.abi_minor, 15U);
    CY_CHECK_EQ(iface.header.table_size, sizeof(CyInterface));
    const bool entries[] = {
        iface.effect_find != nullptr,         iface.effect_play != nullptr,
        iface.decal_find_material != nullptr, iface.decal_spawn != nullptr,
        iface.decal_status != nullptr,
    };
    CY_CHECK_EQ(sizeof(entries) / sizeof(entries[0]), 5U);
    for (const bool set : entries) {
        CY_CHECK(set);
    }
    CY_CHECK_EQ(offsetof(CyInterface, effect_find) + sizeof(void*),
                offsetof(CyInterface, effect_play));
    CY_CHECK_EQ(offsetof(CyInterface, decal_status) + sizeof(void*),
                offsetof(CyInterface, lockstep_arm));
}

CY_TEST_CASE("the 1.16 table appends lockstep combat after every 1.15 entry") {
    const CyInterface& iface = table();
    CY_CHECK_GE(iface.header.abi_minor, 16U);
    CY_CHECK_EQ(iface.header.table_size, sizeof(CyInterface));
    const bool entries[] = {
        iface.lockstep_arm != nullptr,       iface.lockstep_fortify != nullptr,
        iface.lockstep_combatant != nullptr, iface.lockstep_structure != nullptr,
        iface.lockstep_events != nullptr,    iface.lockstep_projectiles != nullptr,
    };
    CY_CHECK_EQ(sizeof(entries) / sizeof(entries[0]), 6U);
    for (const bool set : entries) {
        CY_CHECK(set);
    }
    CY_CHECK_EQ(offsetof(CyInterface, lockstep_arm) + sizeof(void*),
                offsetof(CyInterface, lockstep_fortify));
    CY_CHECK_EQ(offsetof(CyInterface, lockstep_projectiles) + sizeof(void*),
                offsetof(CyInterface, input_rebind_begin));
}

CY_TEST_CASE("the 1.17 table appends what a game's menus need after every 1.16 entry") {
    const CyInterface& iface = table();
    CY_CHECK_GE(iface.header.abi_minor, 17U);
    CY_CHECK_EQ(iface.header.table_size, sizeof(CyInterface));
    const bool entries[] = {
        iface.input_rebind_begin != nullptr,    iface.input_rebind_poll != nullptr,
        iface.input_rebind_cancel != nullptr,   iface.input_binding != nullptr,
        iface.input_profile_save != nullptr,    iface.input_profile_load != nullptr,
        iface.input_profile_reset != nullptr,   iface.video_get_settings != nullptr,
        iface.video_set_settings != nullptr,    iface.video_modes != nullptr,
        iface.user_data_write != nullptr,       iface.user_data_read != nullptr,
        iface.ui_widget_set_tooltip != nullptr,
    };
    CY_CHECK_EQ(sizeof(entries) / sizeof(entries[0]), 13U);
    for (const bool set : entries) {
        CY_CHECK(set);
    }
    CY_CHECK_EQ(offsetof(CyInterface, ui_widget_set_tooltip) + sizeof(void*),
                offsetof(CyInterface, audio_find_track));
}

CY_TEST_CASE("the 1.18 table appends streamed tracks after every 1.17 entry") {
    const CyInterface& iface = table();
    CY_CHECK_GE(iface.header.abi_minor, 18U);
    CY_CHECK_EQ(iface.header.table_size, sizeof(CyInterface));
    const bool entries[] = {
        iface.audio_find_track != nullptr,        iface.audio_stream_play != nullptr,
        iface.audio_stream_stop != nullptr,       iface.audio_stream_seek != nullptr,
        iface.audio_stream_set_volume != nullptr, iface.audio_stream_state != nullptr,
    };
    CY_CHECK_EQ(sizeof(entries) / sizeof(entries[0]), 6U);
    for (const bool set : entries) {
        CY_CHECK(set);
    }
    CY_CHECK_EQ(offsetof(CyInterface, audio_find_track) + sizeof(void*),
                offsetof(CyInterface, audio_stream_play));
    CY_CHECK_EQ(offsetof(CyInterface, audio_stream_state) + sizeof(void*),
                offsetof(CyInterface, net_launch));
}

CY_TEST_CASE("the 1.19 table appends online play after every 1.18 entry") {
    const CyInterface& iface = table();
    CY_CHECK_GE(iface.header.abi_minor, 19U);
    CY_CHECK_EQ(iface.header.table_size, sizeof(CyInterface));
    const bool entries[] = {
        iface.net_launch != nullptr,  iface.net_replicate != nullptr, iface.net_host != nullptr,
        iface.net_join != nullptr,    iface.net_leave != nullptr,     iface.net_status != nullptr,
        iface.net_players != nullptr, iface.net_submit != nullptr,    iface.net_input != nullptr,
        iface.net_hitscan != nullptr, iface.net_send != nullptr,      iface.net_events != nullptr,
        iface.net_control != nullptr,
    };
    CY_CHECK_EQ(sizeof(entries) / sizeof(entries[0]), 13U);
    for (const bool set : entries) {
        CY_CHECK(set);
    }
    CY_CHECK_EQ(offsetof(CyInterface, net_launch) + sizeof(void*),
                offsetof(CyInterface, net_replicate));
    CY_CHECK_EQ(offsetof(CyInterface, net_control) + sizeof(void*),
                offsetof(CyInterface, net_match_status));
}

CY_TEST_CASE("the 1.20 table appends the online match after every 1.19 entry") {
    const CyInterface& iface = table();
    CY_CHECK_GE(iface.header.abi_minor, 20U);
    CY_CHECK_EQ(iface.header.table_size, sizeof(CyInterface));
    const bool entries[] = {
        iface.net_match_status != nullptr,     iface.net_match_slot != nullptr,
        iface.net_match_set_ready != nullptr,  iface.net_match_start != nullptr,
        iface.net_match_pause != nullptr,      iface.net_match_desync != nullptr,
        iface.net_match_unit_owner != nullptr, iface.net_match_leave != nullptr,
    };
    CY_CHECK_EQ(sizeof(entries) / sizeof(entries[0]), 8U);
    for (const bool set : entries) {
        CY_CHECK(set);
    }
    CY_CHECK_EQ(offsetof(CyInterface, net_match_status) + sizeof(void*),
                offsetof(CyInterface, net_match_slot));
    CY_CHECK_EQ(offsetof(CyInterface, net_match_leave) + sizeof(void*),
                offsetof(CyInterface, behaviour_export_count));
}

CY_TEST_CASE("the 1.22 table appends the export descriptions after every 1.20 entry") {
    const CyInterface& iface = table();
    CY_CHECK_GE(iface.header.abi_minor, 22U);
    CY_CHECK(iface.behaviour_export_count != nullptr);
    CY_CHECK(iface.behaviour_export != nullptr);
    CY_CHECK_EQ(offsetof(CyInterface, behaviour_export_count) + sizeof(void*),
                offsetof(CyInterface, behaviour_export));
    CY_CHECK_EQ(offsetof(CyInterface, behaviour_export) + sizeof(void*),
                offsetof(CyInterface, nav_group_move_to));
}

CY_TEST_CASE("the 1.23 table appends the group order") {
    const CyInterface& iface = table();
    CY_CHECK_GE(iface.header.abi_minor, 23U);
    CY_CHECK(iface.nav_group_move_to != nullptr);
    CY_CHECK_EQ(offsetof(CyInterface, nav_group_move_to) + sizeof(void*),
                offsetof(CyInterface, spawn_prefab_of));
}

CY_TEST_CASE("the 1.24 table appends the prefab of an authored node") {
    const CyInterface& iface = table();
    CY_CHECK_GE(iface.header.abi_minor, 24U);
    CY_CHECK(iface.spawn_prefab_of != nullptr);
    CY_CHECK_EQ(offsetof(CyInterface, spawn_prefab_of) + sizeof(void*),
                offsetof(CyInterface, combat_arm));
}

CY_TEST_CASE("the 1.25 table appends combat") {
    const CyInterface& iface = table();
    CY_CHECK_GE(iface.header.abi_minor, 25U);
    CY_CHECK(iface.combat_arm != nullptr);
    CY_CHECK(iface.combat_order != nullptr);
    CY_CHECK(iface.combat_state != nullptr);
    CY_CHECK_EQ(offsetof(CyInterface, combat_state) + sizeof(void*),
                offsetof(CyInterface, combat_set_health));
}

CY_TEST_CASE("the 1.26 table appends health, bars and the picture's fog") {
    const CyInterface& iface = table();
    CY_CHECK_GE(iface.header.abi_minor, 26U);
    CY_CHECK(iface.combat_set_health != nullptr);
    CY_CHECK(iface.combat_show_side != nullptr);
    CY_CHECK(iface.fog_show != nullptr);
    CY_CHECK_EQ(offsetof(CyInterface, fog_show) + sizeof(void*),
                offsetof(CyInterface, play_request));
}

CY_TEST_CASE("the 1.27 table appends what a game asks of its host") {
    const CyInterface& iface = table();
    CY_CHECK_GE(iface.header.abi_minor, 27U);
    CY_CHECK(iface.play_request != nullptr);
    CY_CHECK_EQ(offsetof(CyInterface, play_request) + sizeof(void*),
                offsetof(CyInterface, play_state_save));
}

CY_TEST_CASE("the 1.28 table appends a play's state, and ends") {
    const CyInterface& iface = table();
    CY_CHECK_GE(iface.header.abi_minor, 28U);
    CY_CHECK(iface.play_state_save != nullptr);
    CY_CHECK(iface.play_state_restore != nullptr);
    CY_CHECK_EQ(offsetof(CyInterface, play_state_restore) + sizeof(void*), sizeof(CyInterface));
}

CY_TEST_CASE("each scheduler stage runs in the phase cy_abi.h states") {
    using cy::abi::game::phase_of_stage;
    CY_CHECK_EQ(phase_of_stage(CY_STAGE_PRE_SIMULATION), CY_PHASE_FIXED_UPDATE);
    CY_CHECK_EQ(phase_of_stage(CY_STAGE_PHYSICS), CY_PHASE_FIXED_UPDATE);
    CY_CHECK_EQ(phase_of_stage(CY_STAGE_SIMULATION), CY_PHASE_FIXED_UPDATE);
    CY_CHECK_EQ(phase_of_stage(CY_STAGE_POST_SIMULATION), CY_PHASE_FIXED_UPDATE);
    CY_CHECK_EQ(phase_of_stage(CY_STAGE_FRAME), CY_PHASE_FRAME_UPDATE);
    CY_CHECK_EQ(phase_of_stage(CY_STAGE_ANIMATION), CY_PHASE_FRAME_UPDATE);
    CY_CHECK_EQ(phase_of_stage(CY_STAGE_UI), CY_PHASE_FRAME_UPDATE);
    CY_CHECK_EQ(phase_of_stage(CY_STAGE_RENDER), CY_PHASE_NONE);
}

CY_TEST_CASE("a new host starts with no game backend and in no phase") {
    cy::abi::Host host(cy::system_allocator(cy::MemoryDomain::Scripting));
    CY_CHECK(host.game.input == nullptr);
    CY_CHECK(host.game.camera == nullptr);
    CY_CHECK(host.game.physics == nullptr);
    CY_CHECK(host.game.navigation == nullptr);
    CY_CHECK(host.game.audio == nullptr);
    CY_CHECK(host.game.spawn == nullptr);
    CY_CHECK(host.game.scene == nullptr);
    CY_CHECK(host.game.bodies == nullptr);
    CY_CHECK(host.game.characters == nullptr);
    CY_CHECK(host.game.ui == nullptr);
    CY_CHECK(host.game.illumination == nullptr);
    CY_CHECK(host.game.fog == nullptr);
    CY_CHECK(host.game.lights == nullptr);
    CY_CHECK(host.game.first_person == nullptr);
    CY_CHECK(host.game.effects == nullptr);
    CY_CHECK(host.game.decals == nullptr);
    CY_CHECK_EQ(host.game.clock.phase, CY_PHASE_NONE);
    CY_CHECK_FALSE(host.game.clock.resimulating());
}

CY_TEST_CASE("the phase check refuses exactly the phases an entry does not list") {
    using namespace cy::abi::game;
    GameServices services;

    services.clock.phase = CY_PHASE_FIXED_UPDATE;
    cy::abi::clear_last_error();
    CY_CHECK_EQ(require_phase(services, kPhaseFixed | kPhaseFrame, "physics_raycast"),
                CY_RESULT_OK);
    // Allowed calls leave the last error alone, so a successful thunk does not report a failure.
    CY_CHECK_EQ(cy::abi::last_error_code(), CY_RESULT_OK);

    CY_CHECK_EQ(require_phase(services, kPhaseNone | kPhaseFrame, "input_pointer"),
                CY_RESULT_PERMISSION_DENIED);
    CY_CHECK_EQ(cy::abi::last_error_code(), CY_RESULT_PERMISSION_DENIED);
    // The message names the entry and the phase, so a Swift `CyberdyneError` says what to fix.
    CY_CHECK(std::strstr(cy::abi::last_error_message(), "input_pointer") != nullptr);
    CY_CHECK(std::strstr(cy::abi::last_error_message(), "fixed update") != nullptr);

    services.clock.phase = CY_PHASE_NONE;
    CY_CHECK_EQ(require_phase(services, kPhaseFixed, "nav_request_path"),
                CY_RESULT_PERMISSION_DENIED);
    CY_CHECK_EQ(require_phase(services, kPhaseAny, "time_get"), CY_RESULT_OK);

    services.clock.phase = CY_PHASE_FRAME_UPDATE;
    CY_CHECK_EQ(require_phase(services, kPhaseNone | kPhaseFixed, "spawn_instantiate"),
                CY_RESULT_PERMISSION_DENIED);
    CY_CHECK(std::strstr(cy::abi::last_error_message(), "frame update") != nullptr);
    cy::abi::clear_last_error();
}

CY_TEST_CASE("a phase scope sets the phase and restores the previous one, nested") {
    using namespace cy::abi::game;
    GameClock clock;
    {
        const PhaseScope fixed(clock, CY_PHASE_FIXED_UPDATE);
        CY_CHECK_EQ(clock.phase, CY_PHASE_FIXED_UPDATE);
        {
            const PhaseScope frame(clock, CY_PHASE_FRAME_UPDATE);
            CY_CHECK_EQ(clock.phase, CY_PHASE_FRAME_UPDATE);
        }
        CY_CHECK_EQ(clock.phase, CY_PHASE_FIXED_UPDATE);
    }
    CY_CHECK_EQ(clock.phase, CY_PHASE_NONE);
}

CY_TEST_CASE("a sized struct read in is whole, whatever size the caller compiled") {
    using namespace cy::abi::game;
    CyTime in{};
    in.phase = CY_PHASE_FIXED_UPDATE;
    in.tick = 42;
    in.flags = CY_TIME_PAUSED;

    // Zero is "the size this header declares".
    CyTime out{};
    in.struct_size = 0;
    CY_CHECK(read_sized(in, out));
    CY_CHECK_EQ(out.struct_size, sizeof(CyTime));
    CY_CHECK_EQ(out.tick, 42U);
    CY_CHECK_EQ(out.flags, CY_TIME_PAUSED);

    // An older, shorter caller: only its prefix is read and the rest is zero, not stale.
    in.struct_size = static_cast<uint32_t>(offsetof(CyTime, fixed_delta));
    std::memset(&out, 0xAB, sizeof(out));
    CY_CHECK(read_sized(in, out));
    CY_CHECK_EQ(out.struct_size, sizeof(CyTime));
    CY_CHECK_EQ(out.tick, 42U);
    CY_CHECK_EQ(out.flags, 0U);

    // A size too small to hold even itself is malformed rather than old.
    in.struct_size = 2;
    CY_CHECK_FALSE(read_sized(in, out));
}

CY_TEST_CASE("a sized struct written out stops at the caller's size and says how much it wrote") {
    using namespace cy::abi::game;
    CyTime value{};
    value.struct_size = sizeof(CyTime);
    value.tick = 7;
    value.flags = CY_TIME_RESIMULATING;

    CyTime whole{};
    whole.struct_size = 0;
    CY_CHECK(write_sized(whole, value));
    CY_CHECK_EQ(whole.struct_size, sizeof(CyTime));
    CY_CHECK_EQ(whole.flags, CY_TIME_RESIMULATING);

    // A caller that knows only up to `tick` gets exactly that, and nothing past it is touched.
    CyTime shorter{};
    std::memset(&shorter, 0xCD, sizeof(shorter));
    const auto prefix = static_cast<uint32_t>(offsetof(CyTime, fixed_delta));
    shorter.struct_size = prefix;
    CY_CHECK(write_sized(shorter, value));
    CY_CHECK_EQ(shorter.struct_size, prefix);
    CY_CHECK_EQ(shorter.tick, 7U);
    CY_CHECK_EQ(shorter.flags, 0xCDCDCDCDU);

    // A larger caller — a module built against a later minor — is written this build's size.
    CyTime larger{};
    larger.struct_size = sizeof(CyTime) + 16U;
    CY_CHECK(write_sized(larger, value));
    CY_CHECK_EQ(larger.struct_size, sizeof(CyTime));

    CyTime malformed{};
    malformed.struct_size = 1;
    CY_CHECK_FALSE(write_sized(malformed, value));
    CY_CHECK_EQ(malformed.tick, 0U);
}
