"""What the description cannot say about a table entry, said once and checked. Task 3.1.

`tools/abi/abi_describe.py` records each entry's name and its signature with **parameter names
stripped** — deliberately, because a parameter name is not part of a C ABI and a baseline that
diffed on one would fail a review that renamed `entity` to `target`. Swift, though, has argument
labels, and a generated API whose labels read `_ a0:`, `_ a1:` is a generated API nobody will call.

So the labels live here, hand-written, beside two other things the C declaration genuinely does not
carry: whether an entry that returns `CyResult` is reporting a **failure** (the wrapper throws) or
answering a **question** (`get_last_error_code` returns a status and never fails), and whether a
returned pointer may be null.

THIS TABLE CANNOT DRIFT SILENTLY, WHICH IS THE ONLY REASON IT IS ACCEPTABLE. `validate()` refuses a
description containing an entry with no record here, refuses a record naming an entry that is not in
the description, and refuses a record whose label count differs from the signature's arity. So
appending an entry to `CyInterface` fails generation until somebody names its parameters — which is
the same shape as the ABI gate itself: the change is legal, and it is not silent.
"""

from __future__ import annotations

from dataclasses import dataclass


class EntryError(Exception):
    """The entry table and the ABI description disagree. Names every disagreement."""


@dataclass(frozen=True)
class Entry:
    """One table entry's Swift face.

    `result` is what the wrapper does with the C return value:
      `value`    — hand it back unchanged. A returned pointer becomes an Optional either way,
                   mechanically, because C cannot say that one is never null and a generator that
                   trusted the prose would trap on the day the prose was wrong.
      `throwing` — it is a `CyResult`; throw `CyberdyneError` on anything but `CY_RESULT_OK`.

    Only two kinds, and the distinction is real rather than cosmetic: `get_last_error_code` returns
    a `CyResult` and never fails — it *answers* with a status — so a mechanical "returns CyResult
    therefore throws" rule would make asking what went wrong itself throw.
    """

    labels: tuple[str, ...]
    result: str = "value"


# In the table's order, which is the order `CyInterface` declares and the order the gate protects.
# The list is not itself the contract — the description is — but keeping it in order makes a
# reviewer's diff of an append read as an append.
ENTRIES: dict[str, Entry] = {
    # diagnostics
    "log": Entry(("engine", "severity", "message")),
    "get_last_error": Entry(()),
    "get_last_error_code": Entry(()),
    "set_last_error": Entry(("result", "message")),
    # values
    "var_make_string": Entry(("engine", "utf8", "length")),
    "var_make_bytes": Entry(("engine", "data", "size")),
    "var_clone": Entry(("value",)),
    "var_release": Entry(("value",)),
    "var_live_count": Entry(("engine",)),
    # the world
    "engine_world": Entry(("engine",)),
    "world_create_entity": Entry(("world",)),
    "world_destroy_entity": Entry(("world", "entity"), result="throwing"),
    "world_entity_alive": Entry(("world", "entity")),
    "world_epoch": Entry(("world",)),
    # components
    "world_register_component": Entry(("world", "desc")),
    "world_find_component": Entry(("world", "name")),
    "world_add_component": Entry(("world", "entity", "component", "initial"), result="throwing"),
    "world_remove_component": Entry(("world", "entity", "component"), result="throwing"),
    "world_has_component": Entry(("world", "entity", "component")),
    "world_borrow_component": Entry(("world", "entity", "component")),
    "borrow_valid": Entry(("world", "borrow")),
    "component_get_var": Entry(("world", "entity", "component", "field", "into"),
                               result="throwing"),
    "component_set_var": Entry(("world", "entity", "component", "field", "value"),
                               result="throwing"),
    "component_get_f32": Entry(("world", "entity", "component", "field", "into"),
                               result="throwing"),
    "component_set_f32": Entry(("world", "entity", "component", "field", "value"),
                               result="throwing"),
    "component_get_vec3": Entry(("world", "entity", "component", "field", "into"),
                                result="throwing"),
    "component_set_vec3": Entry(("world", "entity", "component", "field", "xyz"),
                                result="throwing"),
    # behaviours
    "register_behaviour": Entry(("engine", "name", "vtable")),
    "find_behaviour": Entry(("engine", "name")),
    "behaviour_generation": Entry(("type",)),
    # 1.1: describing a world the caller did not build
    "world_component_count": Entry(("world",)),
    "world_component_info": Entry(("world", "component", "into"), result="throwing"),
    "world_component_field": Entry(("world", "component", "field", "into"), result="throwing"),
    # 1.1: the hierarchy
    "world_parent": Entry(("world", "entity")),
    "world_set_parent": Entry(("world", "child", "parent"), result="throwing"),
    "world_child_count": Entry(("world", "entity")),
    "world_child": Entry(("world", "entity", "index")),
    # 1.1: chunks
    "world_chunks": Entry(("world", "component", "into", "capacity", "count"), result="throwing"),
    # 1.2: asynchronous editor backend services
    "service_open": Entry(("engine", "into"), result="throwing"),
    "service_close": Entry(("engine", "session")),
    "service_submit": Entry(("engine", "session", "request"), result="throwing"),
    "service_cancel": Entry(("engine", "session", "requestId"), result="throwing"),
    "service_poll": Entry(("engine", "session", "event", "hasEvent"), result="throwing"),
    # 1.3: the game services (`add-swift-game-api`)
    "time_get": Entry(("engine", "into"), result="throwing"),
    "input_find_action": Entry(("engine", "name", "into"), result="throwing"),
    "input_action_state": Entry(("engine", "user", "action", "into"), result="throwing"),
    "input_action_state_by_name": Entry(("engine", "user", "name", "into"), result="throwing"),
    "input_pointer": Entry(("engine", "user", "into"), result="throwing"),
    "input_modifiers": Entry(("engine", "user", "into"), result="throwing"),
    "input_find_context": Entry(("engine", "name", "into"), result="throwing"),
    "input_push_context": Entry(("engine", "user", "context", "priority"), result="throwing"),
    "input_pop_context": Entry(("engine", "user", "context"), result="throwing"),
    "camera_active": Entry(("engine", "into"), result="throwing"),
    "camera_view": Entry(("engine", "camera", "into"), result="throwing"),
    "camera_screen_to_ray": Entry(("engine", "camera", "screen", "into"), result="throwing"),
    "camera_world_to_screen": Entry(("engine", "camera", "points", "count", "into"),
                                     result="throwing"),
    "camera_set_target": Entry(("engine", "camera", "target"), result="throwing"),
    "camera_set_pose": Entry(("engine", "camera", "pose"), result="throwing"),
    "camera_clear_pose": Entry(("engine", "camera"), result="throwing"),
    "physics_raycast": Entry(("engine", "ray", "filter", "into", "hasHit"), result="throwing"),
    "physics_raycast_all": Entry(("engine", "ray", "filter", "into", "capacity", "count"),
                                  result="throwing"),
    "physics_shape_cast": Entry(("engine", "shape", "start", "direction", "maxDistance", "filter",
                                 "into", "hasHit"),
                                 result="throwing"),
    "physics_overlap": Entry(("engine", "shape", "pose", "filter", "into", "capacity", "count"),
                              result="throwing"),
    "nav_find_path": Entry(("engine", "request", "into", "capacity", "result"), result="throwing"),
    "nav_request_path": Entry(("engine", "request", "into"), result="throwing"),
    "nav_poll_path": Entry(("engine", "query", "into", "capacity", "result"), result="throwing"),
    "nav_cancel_path": Entry(("engine", "query"), result="throwing"),
    "nav_agent_configure": Entry(("engine", "entity", "params"), result="throwing"),
    "nav_agent_move_to": Entry(("engine", "entity", "target"), result="throwing"),
    "nav_agent_stop": Entry(("engine", "entity"), result="throwing"),
    "nav_agent_state": Entry(("engine", "entity", "into"), result="throwing"),
    "audio_find_cue": Entry(("engine", "name", "into"), result="throwing"),
    "audio_play": Entry(("engine", "play", "voice"), result="throwing"),
    "audio_stop": Entry(("engine", "voice", "fadeOut"), result="throwing"),
    "audio_voice_playing": Entry(("engine", "voice")),
    "audio_find_bus": Entry(("engine", "name", "into"), result="throwing"),
    "audio_set_bus_volume": Entry(("engine", "bus", "volume", "fade"), result="throwing"),
    "spawn_resolve": Entry(("engine", "asset", "into"), result="throwing"),
    "spawn_instantiate": Entry(("engine", "prefab", "params", "root"), result="throwing"),
    "spawn_instantiate_many": Entry(("engine", "prefab", "parent", "poses", "count", "roots"),
                                     result="throwing"),
    "spawn_destroy": Entry(("engine", "root"), result="throwing"),
    # 1.4: live scene VFX instances
    "vfx_effect_parameter_set": Entry(("engine", "entity", "emitter", "parameter", "value"),
                                      result="throwing"),
    "vfx_effect_parameter_get": Entry(("engine", "entity", "emitter", "parameter", "into"),
                                      result="throwing"),
    # 1.5: scheduled systems, the scene tree, rigid bodies and characters
    "register_system": Entry(("engine", "desc"), result="throwing"),
    "node_find": Entry(("engine", "from", "path", "into"), result="throwing"),
    "physics_apply_force": Entry(("engine", "entity", "force"), result="throwing"),
    "physics_apply_impulse": Entry(("engine", "entity", "impulse", "point"), result="throwing"),
    "physics_apply_torque": Entry(("engine", "entity", "torque"), result="throwing"),
    "physics_set_velocity": Entry(("engine", "entity", "linear", "angular"), result="throwing"),
    "physics_get_velocity": Entry(("engine", "entity", "linear", "angular"), result="throwing"),
    "character_create": Entry(("engine", "entity", "desc"), result="throwing"),
    "character_destroy": Entry(("engine", "entity"), result="throwing"),
    "character_move": Entry(("engine", "entity", "input"), result="throwing"),
    "character_state": Entry(("engine", "entity", "into"), result="throwing"),
    # 1.6: the runtime interface
    "ui_root": Entry(("engine", "into"), result="throwing"),
    "ui_create": Entry(("engine", "parent", "desc", "into"), result="throwing"),
    "ui_destroy": Entry(("engine", "element"), result="throwing"),
    "ui_set_layout": Entry(("engine", "element", "layout"), result="throwing"),
    "ui_set_style": Entry(("engine", "element", "style"), result="throwing"),
    "ui_set_text": Entry(("engine", "element", "text", "colour", "pixelScale"), result="throwing"),
    "ui_set_image": Entry(("engine", "element", "page", "uv"), result="throwing"),
    "ui_set_progress": Entry(("engine", "element", "value"), result="throwing"),
    "ui_set_visibility": Entry(("engine", "element", "visibility"), result="throwing"),
    "ui_set_opacity": Entry(("engine", "element", "opacity"), result="throwing"),
    "ui_element_rect": Entry(("engine", "element", "into"), result="throwing"),
    "ui_hit_test": Entry(("engine", "position", "into"), result="throwing"),
    "ui_focus": Entry(("engine", "into"), result="throwing"),
    "ui_set_focus": Entry(("engine", "element"), result="throwing"),
    # 1.7: animation
    "animation_attach": Entry(("engine", "entity", "desc"), result="throwing"),
    "animation_detach": Entry(("engine", "entity"), result="throwing"),
    "animation_play": Entry(("engine", "entity", "state", "crossfade"), result="throwing"),
    "animation_stop": Entry(("engine", "entity", "blend"), result="throwing"),
    "animation_set_float": Entry(("engine", "entity", "parameter", "value"), result="throwing"),
    "animation_set_bool": Entry(("engine", "entity", "parameter", "value"), result="throwing"),
    "animation_fire_trigger": Entry(("engine", "entity", "parameter"), result="throwing"),
    "animation_get_float": Entry(("engine", "entity", "parameter", "into"), result="throwing"),
    "animation_state": Entry(("engine", "entity", "into"), result="throwing"),
    "animation_events": Entry(("engine", "into", "capacity", "count"), result="throwing"),
    "animation_root_motion": Entry(("engine", "entity", "into"), result="throwing"),
    "animation_take_root_motion": Entry(("engine", "entity", "into"), result="throwing"),
    "animation_set_root_motion": Entry(("engine", "entity", "mode"), result="throwing"),
    "animation_joint_pose": Entry(("engine", "entity", "joint", "into"), result="throwing"),
    # 1.8: deterministic math and the lockstep path
    "component_get_fixed": Entry(("world", "entity", "component", "field", "into"),
                                 result="throwing"),
    "component_set_fixed": Entry(("world", "entity", "component", "field", "value"),
                                 result="throwing"),
    "detmath_kernel_version": Entry(()),
    "detmath_sqrt": Entry(("x",)),
    "detmath_sin": Entry(("angle",)),
    "detmath_cos": Entry(("angle",)),
    "detmath_tan": Entry(("angle",)),
    "detmath_atan": Entry(("x",)),
    "detmath_atan2": Entry(("y", "x")),
    "detmath_asin": Entry(("x",)),
    "detmath_acos": Entry(("x",)),
    "detmath_exp2": Entry(("x",)),
    "detmath_log2": Entry(("x",)),
    "detmath_exp": Entry(("x",)),
    "detmath_log": Entry(("x",)),
    "detmath_pow": Entry(("x", "y")),
    "detmath_evaluate": Entry(("function", "x", "y", "into", "count"), result="throwing"),
    "lockstep_enlist": Entry(("engine", "desc", "into"), result="throwing"),
    "lockstep_order": Entry(("engine", "order"), result="throwing"),
    "lockstep_unit": Entry(("engine", "unit", "into"), result="throwing"),
    "lockstep_status": Entry(("engine", "into"), result="throwing"),
    # 1.9: global illumination
    "gi_get_settings": Entry(("engine", "into"), result="throwing"),
    "gi_set_settings": Entry(("engine", "settings"), result="throwing"),
    "gi_volume_create": Entry(("engine", "desc", "into"), result="throwing"),
    "gi_volume_update": Entry(("engine", "volume", "desc"), result="throwing"),
    "gi_volume_destroy": Entry(("engine", "volume"), result="throwing"),
    "gi_object_set_class": Entry(("engine", "entity", "klass"), result="throwing"),
    "gi_object_class": Entry(("engine", "entity", "into"), result="throwing"),
    "gi_emission_set": Entry(("engine", "entity", "material", "mode"), result="throwing"),
    "gi_sample_irradiance": Entry(("engine", "position", "normal", "into"), result="throwing"),
    "gi_status": Entry(("engine", "into"), result="throwing"),
    # 1.10: fog of war
    "fog_set_vision": Entry(("engine", "entity", "vision"), result="throwing"),
    "fog_get_vision": Entry(("engine", "entity", "into"), result="throwing"),
    "fog_cell": Entry(("engine", "team", "position", "into"), result="throwing"),
    "fog_sight": Entry(("engine", "team", "entity", "into"), result="throwing"),
    "fog_status": Entry(("engine", "into"), result="throwing"),
    # 1.11: lights
    "light_spawn": Entry(("engine", "desc", "into"), result="throwing"),
    "light_update": Entry(("engine", "light", "desc"), result="throwing"),
    "light_destroy": Entry(("engine", "light"), result="throwing"),
    "light_alive": Entry(("engine", "light", "into"), result="throwing"),
    "light_status": Entry(("engine", "into"), result="throwing"),
    # 1.12: the widget toolkit
    "ui_load_document": Entry(("engine", "parent", "desc", "into"), result="throwing"),
    "ui_load_stylesheet": Entry(("engine", "text", "size"), result="throwing"),
    "ui_find": Entry(("engine", "scope", "id", "into"), result="throwing"),
    "ui_create_widget": Entry(("engine", "parent", "desc", "into"), result="throwing"),
    "ui_widget_set_text": Entry(("engine", "widget", "text"), result="throwing"),
    "ui_widget_text": Entry(("engine", "widget", "buffer", "capacity", "size"), result="throwing"),
    "ui_widget_set_value": Entry(("engine", "widget", "value"), result="throwing"),
    "ui_widget_value": Entry(("engine", "widget", "into"), result="throwing"),
    "ui_widget_set_selected": Entry(("engine", "widget", "index"), result="throwing"),
    "ui_widget_selected": Entry(("engine", "widget", "into"), result="throwing"),
    "ui_widget_set_items": Entry(("engine", "widget", "items", "count"), result="throwing"),
    "ui_widget_set_enabled": Entry(("engine", "widget", "enabled"), result="throwing"),
    "ui_widget_set_classes": Entry(("engine", "widget", "classes"), result="throwing"),
    "ui_widget_open": Entry(("engine", "widget", "open"), result="throwing"),
    "ui_widget_animate": Entry(("engine", "widget", "animation"), result="throwing"),
    "ui_navigate": Entry(("engine", "action", "consumed"), result="throwing"),
    # 1.13: the first-person camera and the weapon view
    "first_person_configure": Entry(("engine", "camera", "desc"), result="throwing"),
    "first_person_input": Entry(("engine", "camera", "input"), result="throwing"),
    "first_person_kick": Entry(("engine", "camera", "pitch", "yaw"), result="throwing"),
    "first_person_reset": Entry(("engine", "camera", "yaw", "pitch"), result="throwing"),
    "first_person_state": Entry(("engine", "camera", "into"), result="throwing"),
    "first_person_release": Entry(("engine", "camera"), result="throwing"),
    "viewmodel_configure": Entry(("engine", "camera", "desc"), result="throwing"),
    "viewmodel_get": Entry(("engine", "camera", "into"), result="throwing"),
    # 1.14: foot placement and aim
    "animation_aim_at": Entry(("engine", "entity", "target", "point"), result="throwing"),
    "animation_foot_placement": Entry(("engine", "entity", "index", "into"), result="throwing"),
    # 1.15: effects and decals
    "effect_find": Entry(("engine", "name", "into"), result="throwing"),
    "effect_play": Entry(("engine", "effect", "play"), result="throwing"),
    "decal_find_material": Entry(("engine", "name", "into"), result="throwing"),
    "decal_spawn": Entry(("engine", "desc", "into"), result="throwing"),
    "decal_status": Entry(("engine", "into"), result="throwing"),
    # 1.16: combat in the lockstep path
    "lockstep_arm": Entry(("engine", "unit", "desc"), result="throwing"),
    "lockstep_fortify": Entry(("engine", "desc", "into"), result="throwing"),
    "lockstep_combatant": Entry(("engine", "unit", "into"), result="throwing"),
    "lockstep_structure": Entry(("engine", "structure", "into"), result="throwing"),
    "lockstep_events": Entry(("engine", "first", "into", "capacity", "count"), result="throwing"),
    "lockstep_projectiles": Entry(("engine", "into", "capacity", "count"), result="throwing"),
    # 1.17: what a game's menus need
    "input_rebind_begin": Entry(("engine", "user", "action", "scheme", "slot", "conflict"),
                                result="throwing"),
    "input_rebind_poll": Entry(("engine", "user", "into"), result="throwing"),
    "input_rebind_cancel": Entry(("engine", "user"), result="throwing"),
    "input_binding": Entry(("engine", "user", "action", "scheme", "slot", "buffer", "capacity",
                            "size"), result="throwing"),
    "input_profile_save": Entry(("engine", "user", "buffer", "capacity", "size"),
                                result="throwing"),
    "input_profile_load": Entry(("engine", "user", "text", "size"), result="throwing"),
    "input_profile_reset": Entry(("engine", "user"), result="throwing"),
    "video_get_settings": Entry(("engine", "into"), result="throwing"),
    "video_set_settings": Entry(("engine", "settings"), result="throwing"),
    "video_modes": Entry(("engine", "modes", "capacity", "count"), result="throwing"),
    "user_data_write": Entry(("engine", "name", "bytes", "size"), result="throwing"),
    "user_data_read": Entry(("engine", "name", "buffer", "capacity", "size"), result="throwing"),
    "ui_widget_set_tooltip": Entry(("engine", "widget", "text"), result="throwing"),
    # 1.18: streamed music and ambience
    "audio_find_track": Entry(("engine", "name", "into"), result="throwing"),
    "audio_stream_play": Entry(("engine", "play", "stream"), result="throwing"),
    "audio_stream_stop": Entry(("engine", "stream", "fadeOut"), result="throwing"),
    "audio_stream_seek": Entry(("engine", "stream", "seconds"), result="throwing"),
    "audio_stream_set_volume": Entry(("engine", "stream", "volume", "fade"), result="throwing"),
    "audio_stream_state": Entry(("engine", "stream", "into"), result="throwing"),
    # 1.19: online play
    "net_launch": Entry(("engine", "into"), result="throwing"),
    "net_replicate": Entry(("engine", "world", "component", "fields", "count"), result="throwing"),
    "net_host": Entry(("engine", "desc"), result="throwing"),
    "net_join": Entry(("engine", "desc"), result="throwing"),
    "net_leave": Entry(("engine",), result="throwing"),
    "net_status": Entry(("engine", "into"), result="throwing"),
    "net_players": Entry(("engine", "into", "capacity", "count"), result="throwing"),
    "net_submit": Entry(("engine", "input"), result="throwing"),
    "net_input": Entry(("engine", "player", "into"), result="throwing"),
    "net_hitscan": Entry(("engine", "shot", "into"), result="throwing"),
    "net_send": Entry(("engine", "event"), result="throwing"),
    "net_events": Entry(("engine", "first", "into", "capacity", "count"), result="throwing"),
    "net_control": Entry(("engine", "player", "control"), result="throwing"),
    # 1.20: online lockstep
    "net_match_status": Entry(("engine", "into"), result="throwing"),
    "net_match_slot": Entry(("engine", "index", "into"), result="throwing"),
    "net_match_set_ready": Entry(("engine", "ready"), result="throwing"),
    "net_match_start": Entry(("engine",), result="throwing"),
    "net_match_pause": Entry(("engine", "paused"), result="throwing"),
    "net_match_desync": Entry(("engine", "into"), result="throwing"),
    "net_match_unit_owner": Entry(("engine", "unit", "into"), result="throwing"),
    "net_match_leave": Entry(("engine",), result="throwing"),
    # 1.22: exported properties
    "behaviour_export_count": Entry(("type",)),
    "behaviour_export": Entry(("type", "index", "into"), result="throwing"),
    "nav_group_move_to": Entry(("engine", "entities", "count", "target", "spacing"),
                               result="throwing"),
    # 1.24: a prefab of an authored node
    "spawn_prefab_of": Entry(("engine", "entity", "into"), result="throwing"),
    # 1.25: combat
    "combat_arm": Entry(("engine", "entity", "spec"), result="throwing"),
    "combat_order": Entry(("engine", "entities", "count", "order"), result="throwing"),
    "combat_state": Entry(("engine", "entity", "into"), result="throwing"),
    # 1.26: combat to look at, and the fog of a picture
    "combat_set_health": Entry(("engine", "entity", "health"), result="throwing"),
    "combat_show_side": Entry(("engine", "side", "colour"), result="throwing"),
    "fog_show": Entry(("engine", "team"), result="throwing"),
    # 1.27: starting over, and ending
    "play_request": Entry(("engine", "request"), result="throwing"),
    # 1.28: a play that is gone on with
    "play_state_save": Entry(("engine", "buffer", "capacity", "out_size"), result="throwing"),
    "play_state_restore": Entry(("engine", "bytes", "size"), result="throwing"),
}

RESULT_KINDS = frozenset({"value", "throwing"})


def signature(entry: dict) -> tuple[str, list[str]]:
    """Split `void(*)(CyEngine, uint32_t, const char*)` into its return type and its parameters."""
    text = entry["type"]
    marker = "(*)("
    index = text.find(marker)
    if index < 0 or not text.endswith(")"):
        raise EntryError(f"entry {entry['name']!r}: {text!r} is not a function-pointer signature")
    returns = text[:index].strip()
    inside = text[index + len(marker) : -1].strip()
    parameters = [item.strip() for item in inside.split(",")] if inside else []
    return returns, parameters


def function_entries(description: dict) -> list[dict]:
    """The table's function-pointer entries: everything but the `CyInterfaceHeader` at index 0."""
    return [entry for entry in description["table"]["entries"] if "(*)(" in entry["type"]]


def validate(description: dict) -> None:
    """Refuse a description this table does not exactly cover. Reports every problem, not the first.

    Reporting all of them matters when the ABI grows by several entries at once, which is what
    `native-abi`'s append-only rule makes the normal shape of a change: being told about one missing
    label, fixing it, and being told about the next is three round trips for one edit.
    """
    problems: list[str] = []
    described = {entry["name"]: entry for entry in function_entries(description)}

    for name, entry in described.items():
        record = ENTRIES.get(name)
        if record is None:
            problems.append(
                f"  {name}: in CyInterface, absent here. Add an Entry naming its parameters; the "
                f"signature is {entry['type']}")
            continue
        _, parameters = signature(entry)
        if len(record.labels) != len(parameters):
            problems.append(
                f"  {name}: {len(record.labels)} label(s) for {len(parameters)} parameter(s) "
                f"({entry['type']})")
        if record.result not in RESULT_KINDS:
            problems.append(f"  {name}: result kind {record.result!r} is not one of "
                            f"{sorted(RESULT_KINDS)}")

    for name in ENTRIES:
        if name not in described:
            problems.append(f"  {name}: named here, absent from CyInterface. Remove the Entry — the "
                            f"ABI is append-only, so this means it was never added or the parser "
                            f"stopped recognising it")

    if problems:
        raise EntryError(
            "tools/gen/swift/overlay/entries.py does not cover the ABI description:\n"
            + "\n".join(problems))
