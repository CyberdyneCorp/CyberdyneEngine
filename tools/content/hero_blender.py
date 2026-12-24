# SPDX-License-Identifier: MIT
"""The Blender half of make_hero_assets.py: two originals in, two glTF binaries out.

    blender -b --factory-startup --python-exit-code 1 --python hero_blender.py -- \\
        --mesh Mesh.blend --motions AnimationLibrary_Godot_Standard.glb --out DIR

`soldier.glb` is the character: the body, the right hand and the helmet as one skinned mesh, in the
scale the demo's capsule asks for, facing −Z as the engine's characters do. Its REST POSE IS THE MOTION LIBRARY'S: every
limb is turned to the direction the library's own rest holds it in, and the mesh is deformed with
it, because a retarget transfers each joint's turn from rest, and a turn measured from arms held out
means something else on arms held down.

`motions.glb` is the library's skeleton and the clips the demo plays, with nothing to draw but the
one triangle that makes the exporter write the skin.
"""

import argparse
import sys

import bpy
from mathutils import Matrix, Vector

#: The parts of the pack this character is made of, and whether a part's points are stored Y-up.
PARTS = {"Body": False, "HandSimple": False, "Head2": True}
#: Metres from the soles to the top of the helmet, inside the demo's 1.8 m capsule.
HEIGHT = 1.8
#: Both originals face glTF's +Z; the engine's characters face −Z.
ABOUT_FACE = Matrix.Rotation(3.141592653589793, 4, "Z")
#: Joints a vertex may follow, which is what the skinning pass reads.
INFLUENCES = 4
#: (soldier's joint, soldier's child it points at, library's joint, library's child).
LIMBS = (
    ("upper_arm.{s}", "forearm.{s}", "DEF-upper_arm.{s}", "DEF-forearm.{s}"),
    ("forearm.{s}", "hand.{s}", "DEF-forearm.{s}", "DEF-hand.{s}"),
    ("hand.{s}", "f_middle.01.{s}", "DEF-hand.{s}", "DEF-f_middle.01.{s}"),
    ("thigh.{s}", "shin.{s}", "DEF-thigh.{s}", "DEF-shin.{s}"),
    ("shin.{s}", "foot.{s}", "DEF-shin.{s}", "DEF-foot.{s}"),
)
CLIPS = ("Idle_Loop", "Walk_Loop", "Jog_Fwd_Loop", "Jump_Start", "Jump_Loop", "Jump_Land")
#: The frame each clip is kept from: the jump's wind-up is dropped, because the game's hero has left
#: the ground on the tick the button goes down.
FIRST_FRAME = {"Jump_Start": 2}


def arguments() -> argparse.Namespace:
    parser = argparse.ArgumentParser()
    parser.add_argument("--mesh", required=True)
    parser.add_argument("--motions", required=True)
    parser.add_argument("--out", required=True)
    return parser.parse_args(sys.argv[sys.argv.index("--") + 1 :])


def head_of(rig, bone: str) -> Vector:
    return rig.matrix_world @ rig.data.bones[bone].head_local


def library_directions(path: str) -> dict[str, Vector]:
    """Each limb's direction in the library's rest pose, in Blender's axes."""
    bpy.ops.wm.read_factory_settings(use_empty=True)
    bpy.ops.import_scene.gltf(filepath=path)
    rig = next(o for o in bpy.data.objects if o.type == "ARMATURE")
    directions = {}
    for side in "LR":
        for joint, _, source, child in LIMBS:
            step = head_of(rig, child.format(s=side)) - head_of(rig, source.format(s=side))
            directions[joint.format(s=side)] = step.normalized()
    return directions


def turn(rig, bone: str, child: str, wanted: Vector) -> None:
    """Pose `bone` so its child lies along `wanted`, turning it the shortest way."""
    bpy.context.view_layer.update()
    pose = rig.pose.bones[bone]
    found = rig.pose.bones[child].head - pose.head
    swing = found.rotation_difference(wanted).to_matrix().to_4x4()
    pivot = Matrix.Translation(pose.head)
    pose.matrix = pivot @ swing @ pivot.inverted() @ pose.matrix


def export(path: str, **options) -> None:
    bpy.ops.export_scene.gltf(filepath=path, export_format="GLB", export_yup=True,
                              export_materials="NONE", export_cameras=False, export_lights=False,
                              export_extras=False, **options)


def make_soldier(mesh_path: str, directions: dict[str, Vector], out: str) -> None:
    bpy.ops.wm.open_mainfile(filepath=mesh_path, use_scripts=False)
    rig = bpy.data.objects["metarig"]
    for other in list(bpy.data.objects):
        if other is not rig and other.name not in PARTS:
            bpy.data.objects.remove(other)
    parts = [bpy.data.objects[name] for name in PARTS]
    shown = bpy.data.collections.new("soldier")
    bpy.context.scene.collection.children.link(shown)
    for part in (rig, *parts):
        # The pack keeps its alternatives on hidden layers, where no operator reaches them.
        shown.objects.link(part)
        part.hide_viewport = False
        part.hide_set(False)
    for part in parts:
        # Into the armature's own space, whatever the object's transform said.
        stored_y_up = Matrix.Rotation(1.5707963267948966, 4, "X") if PARTS[part.name] else Matrix()
        part.data.transform(stored_y_up @ part.matrix_world)
        part.parent = None
        part.matrix_world = Matrix()
    bpy.context.view_layer.update()

    bpy.context.view_layer.objects.active = rig
    bpy.ops.object.mode_set(mode="POSE")
    for side in "LR":
        for joint, child, _, _ in LIMBS:
            turn(rig, joint.format(s=side), child.format(s=side), directions[joint.format(s=side)])
    bpy.ops.object.mode_set(mode="OBJECT")
    bpy.context.view_layer.update()
    for part in parts:
        bpy.context.view_layer.objects.active = part
        bpy.ops.object.modifier_apply(modifier="ARMATURE" if "ARMATURE" in part.modifiers
                                      else part.modifiers[0].name)
    bpy.context.view_layer.objects.active = rig
    bpy.ops.object.mode_set(mode="POSE")
    bpy.ops.pose.armature_apply(selected=False)
    bpy.ops.object.mode_set(mode="OBJECT")

    bpy.ops.object.select_all(action="DESELECT")
    for part in parts:
        part.select_set(True)
    bpy.context.view_layer.objects.active = parts[0]
    bpy.ops.object.join()
    body = bpy.context.view_layer.objects.active
    body.name = body.data.name = "soldier"

    low = min(v.co.z for v in body.data.vertices)
    high = max(v.co.z for v in body.data.vertices)
    fit = ABOUT_FACE @ Matrix.Scale(HEIGHT / (high - low), 4) @ Matrix.Translation(Vector((0, 0, -low)))
    body.data.transform(fit)
    rig.data.transform(fit)
    modifier = body.modifiers.new("ARMATURE", "ARMATURE")
    modifier.object = rig
    body.parent = rig
    bpy.ops.object.vertex_group_limit_total(group_select_mode="ALL", limit=INFLUENCES)
    bpy.ops.object.vertex_group_normalize_all(group_select_mode="ALL", lock_active=False)
    body.data.validate()
    body.data.shade_smooth()
    # Hard armour edges stay hard; the curved plates do not facet.
    body.data.set_sharp_from_angle(angle=0.7)
    export(out, use_selection=False, export_animations=False, export_skins=True,
           export_def_bones=False, export_tangents=False)


def make_motions(path: str, out: str) -> None:
    bpy.ops.wm.read_factory_settings(use_empty=True)
    # The library's own rate, set first: the importer places its keys by the scene's.
    bpy.context.scene.render.fps = 30
    bpy.ops.import_scene.gltf(filepath=path)
    rig = next(o for o in bpy.data.objects if o.type == "ARMATURE")
    for other in list(bpy.data.objects):
        if other is not rig:
            bpy.data.objects.remove(other)
    # A pose is kept relative to the rest, so turning the rest turns every clip with it.
    rig.data.transform(ABOUT_FACE)
    kept = set()
    for track in list(rig.animation_data.nla_tracks):
        if track.strips and track.strips[0].action.name.split("_Rig")[0] in CLIPS:
            kept.add(track.strips[0].action.name)
        else:
            rig.animation_data.nla_tracks.remove(track)
    for action in list(bpy.data.actions):
        if action.name not in kept and action.name not in CLIPS:
            bpy.data.actions.remove(action)
    for action in bpy.data.actions:
        first = FIRST_FRAME.get(action.name.split("_Rig")[0])
        if first is not None:
            last = action.frame_range[1]
            action.use_frame_range = True
            action.frame_start, action.frame_end = first, last
    data = bpy.data.meshes.new("binding")
    data.from_pydata([(0, 0, 0), (0.001, 0, 0), (0, 0.001, 0)], [], [(0, 1, 2)])
    binding = bpy.data.objects.new("binding", data)
    bpy.context.scene.collection.objects.link(binding)
    for bone in rig.data.bones:
        binding.vertex_groups.new(name=bone.name)
    binding.vertex_groups["DEF-hips"].add([0, 1, 2], 1.0, "REPLACE")
    binding.parent = rig
    binding.modifiers.new("ARMATURE", "ARMATURE").object = rig
    print("kept", sorted(a.name for a in bpy.data.actions))
    export(out, export_animations=True, export_skins=True, export_animation_mode="ACTIONS",
           export_force_sampling=True,
           export_anim_slide_to_zero=True, export_optimize_animation_size=True)


def main() -> None:
    args = arguments()
    directions = library_directions(args.motions)
    make_soldier(args.mesh, directions, f"{args.out}/soldier.glb")
    make_motions(args.motions, f"{args.out}/motions.glb")


main()
