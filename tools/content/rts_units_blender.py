# SPDX-License-Identifier: MIT
"""The first Blender half of make_rts_models.py: the characters of samples/12-rts.

    blender -b --factory-startup --disable-autoexec --python-exit-code 1 --python rts_units_blender.py -- \\
        --characters human_male.blend --rig animations_bake_human_male.blend \\
        --shield "Kite Shield 1.fbx" --bow bow.blend --out DIR

Writes `<unit>.glb` for every unit of rts_units_layout.py: one skinned mesh with its texture coordinates in
the unit's own skin, the skeleton, and the clips; and `clips.json`, which says how long each clip is. No
materials: the other half puts those in, with the skins.

The pack's skeleton has two bones for every finger, and a unit is a few dozen pixels high. The hands are
closed round what they hold here, once, and the fingers' bones taken out, with the toes' and the heels'.
"""

from __future__ import annotations

import argparse
import json
import math
import sys
from pathlib import Path

import bpy
from mathutils import Matrix, Vector

sys.path.insert(0, str(Path(__file__).resolve().parent))
from rts_units_layout import UNITS, Unit, swatch_uv  # noqa: E402
import rts_units_motion as motion  # noqa: E402

#: Metres from the soles to the top of the helmet, and from the ground to the node, which is its middle.
HEIGHT, MIDDLE = 1.8, 0.9
#: The same in the pack's own units, head of the bald default included.
PACK_HEIGHT = 4.2
SCALE = HEIGHT / PACK_HEIGHT
#: The pack faces Blender's -Y, which is glTF's +Z; the engine's characters face -Z.
ABOUT_FACE = Matrix.Rotation(math.pi, 4, "Z")
#: Joints a vertex may follow, which is what the skinning pass reads.
INFLUENCES = 4
RIG = "human_male"
FINGERS = ("thumb", "index", "middle", "ring", "pinky")
#: The motion whose hands are closed.
GRIP = "human_male_idle_combat_main_hand_melee"
#: The kite shield from its point to its top.
SHIELD_HEIGHT = 1.85
LEFT, RIGHT = "wep_pos_L", "wep_pos_R"
FACES = list[tuple[int, ...]]


def arguments() -> argparse.Namespace:
    parser = argparse.ArgumentParser()
    for name in ("characters", "rig", "shield", "bow", "out"):
        parser.add_argument(f"--{name}", required=True)
    return parser.parse_args(sys.argv[sys.argv.index("--") + 1 :])


def link(thing) -> None:
    if thing.name not in bpy.context.scene.collection.objects:
        bpy.context.scene.collection.objects.link(thing)
    thing.hide_viewport = False
    thing.hide_set(False)


def kept_bone(name: str) -> str:
    """The bone that carries what `name` carried."""
    side = name[-2:]
    if name.startswith(FINGERS):
        return "palm" + side
    if name.startswith(("toes", "heel")):
        return "foot" + side
    return name


# --- Gear -------------------------------------------------------------------------------------------------


def held(path: str, names: tuple[str, ...]) -> dict[str, tuple[list[Vector], FACES]]:
    """What the pack's animators put in the hands, as points in the space of the bone that holds it."""
    with bpy.data.libraries.load(path) as (_, wanted):
        wanted.objects = [*names, RIG]
    things = dict(zip((*names, RIG), wanted.objects))
    for thing in things.values():
        link(thing)
    bpy.context.view_layer.update()
    rig = things[RIG]
    out = {}
    for name in names:
        thing = things[name]
        bone = rig.matrix_world @ rig.pose.bones[thing.parent_bone].matrix
        into = bone.inverted() @ thing.matrix_world
        out[name] = ([into @ v.co for v in thing.data.vertices],
                     [tuple(p.vertices) for p in thing.data.polygons])
    for thing in things.values():
        bpy.data.objects.remove(thing)
    return out


class Shape:
    """A piece of gear in the space of the bone it hangs on, and where its corners are in the skin."""

    def __init__(self, bone: str, tile: str = "swatches") -> None:
        self.bone, self.tile = bone, tile
        self.points: list[Vector] = []
        self.faces: FACES = []
        self.corners: list[tuple[float, float]] = []

    def add(self, points: list[Vector], faces: FACES, swatch: str) -> None:
        """More of it, in one plain colour."""
        first = len(self.points)
        self.points += points
        for face in faces:
            self.faces.append(tuple(first + index for index in face))
            self.corners += [swatch_uv(swatch)] * len(face)

    def tube(self, rings: list[tuple[Vector, float]], swatch: str, sides: int = 6, flat: float = 1.0) -> None:
        """A closed tube through `rings` of a middle and a radius, `flat` as thick one way as the other."""
        along = (rings[-1][0] - rings[0][0]).normalized()
        across = along.orthogonal().normalized()
        up = along.cross(across)
        points = [middle + radius * (math.cos(turn) * across + flat * math.sin(turn) * up)
                  for middle, radius in rings
                  for turn in (2 * math.pi * k / sides for k in range(sides))]
        faces = [(ring * sides + k, ring * sides + (k + 1) % sides,
                  (ring + 1) * sides + (k + 1) % sides, (ring + 1) * sides + k)
                 for ring in range(len(rings) - 1) for k in range(sides)]
        last = (len(rings) - 1) * sides
        faces += [tuple(reversed(range(sides))), tuple(last + k for k in range(sides))]
        self.add(points, faces, swatch)

    def box(self, low: Vector, high: Vector, frame: Matrix, swatch: str) -> None:
        points = [frame @ Vector((x, y, z)) for x in (low.x, high.x) for y in (low.y, high.y)
                  for z in (low.z, high.z)]
        self.add(points, [(0, 1, 3, 2), (4, 6, 7, 5), (0, 4, 5, 1), (2, 3, 7, 6), (0, 2, 6, 4), (1, 5, 7, 3)],
                 swatch)


def blade_axis(sword: list[Vector]) -> tuple[Vector, Vector]:
    """Which way what a hand holds points, and which way its edge does, in the space of the bone."""
    far = max(sword, key=lambda p: p.length).normalized()
    side = max(sword, key=lambda p: (p - p.dot(far) * far).length)
    return far, (side - side.dot(far) * far).normalized()


def head_frame(pack: dict, reach: float) -> Matrix:
    """X along the edge and Z along the shaft of what the right hand holds, `reach` up it."""
    along, edge = blade_axis(pack["main_hand_sword_old"][0])
    frame = Matrix((edge, along.cross(edge), along)).transposed().to_4x4()
    return Matrix.Translation(along * reach) @ frame


def make_sword(pack: dict) -> Shape:
    """A plain arming sword, where the pack's own is held: its blade ends in a cleaver's."""
    shape, frame = Shape(RIGHT), head_frame(pack, 0.0)

    def ring(high: float, wide: float, thick: float) -> list[Vector]:
        return [frame @ Vector(p) for p in ((wide, 0, high), (0, thick, high), (-wide, 0, high), (0, -thick, high))]

    points = ring(0.2, 0.085, 0.03) + ring(1.75, 0.06, 0.02) + [frame @ Vector((0, 0, 2.0))]
    sides = [(k, (k + 1) % 4, 4 + (k + 1) % 4, 4 + k) for k in range(4)]
    shape.add(points, [*sides, *((4 + k, 4 + (k + 1) % 4, 8) for k in range(4))], "steel")
    shape.box(Vector((-0.3, -0.05, 0.13)), Vector((0.3, 0.05, 0.21)), frame, "brass")
    shape.tube([(frame @ Vector((0, 0, -0.2)), 0.045), (frame @ Vector((0, 0, 0.13)), 0.045)], "leather", sides=5)
    shape.box(Vector((-0.07, -0.06, -0.3)), Vector((0.07, 0.06, -0.19)), frame, "brass")
    return shape


def tool(pack: dict, bone: str) -> tuple[Shape, Matrix]:
    """A shaft where the sword's grip is, and the frame of its head."""
    shape = Shape(bone)
    frame = head_frame(pack, 0.0)
    shape.tube([(frame @ Vector((0, 0, -0.55)), 0.05), (frame @ Vector((0, 0, 1.45)), 0.045)], "ash", sides=5)
    return shape, head_frame(pack, 1.35)


def make_pick(pack: dict) -> Shape:
    shape, head = tool(pack, "tool_pick")
    shape.tube([(head @ Vector((-0.75, 0, -0.22)), 0.01), (head @ Vector((-0.4, 0, -0.03)), 0.06),
                (head @ Vector((0, 0, 0.03)), 0.09), (head @ Vector((0.4, 0, -0.03)), 0.06),
                (head @ Vector((0.75, 0, -0.22)), 0.01)], "iron", sides=5)
    return shape


def make_axe(pack: dict) -> Shape:
    shape, head = tool(pack, "tool_axe")
    points = [head @ Vector(p) for p in ((-0.12, -0.07, -0.12), (-0.12, 0.07, -0.12), (-0.12, 0.07, 0.12),
                                         (-0.12, -0.07, 0.12), (0.5, 0, -0.34), (0.58, 0, 0), (0.5, 0, 0.3))]
    shape.add(points, [(0, 3, 2, 1), (0, 1, 4), (1, 2, 5, 4), (2, 6, 5), (3, 0, 4, 5), (3, 5, 6), (2, 3, 6)],
              "steel")
    return shape


def make_hammer(pack: dict) -> Shape:
    shape, head = tool(pack, "tool_hammer")
    shape.box(Vector((-0.3, -0.12, -0.13)), Vector((0.3, 0.12, 0.13)), head, "iron")
    return shape


def make_shield(pack: dict, path: str) -> Shape:
    """The kite shield, on the left fist and before it."""
    before = set(bpy.data.objects)
    bpy.ops.import_scene.fbx(filepath=path)
    fresh = set(bpy.data.objects) - before
    kite = next(thing for thing in fresh if thing.type == "MESH")
    bpy.context.view_layer.update()
    stands = kite.matrix_world.copy()
    down, out = pack["shield_down"], pack["shield_out"]
    centre = out * 0.12 + down * 0.1
    shape = Shape(LEFT, "shield")
    # The original stands on its point with its painted face to -Y.
    turn = Matrix((down.cross(out), -out, -down)).transposed()
    highs = [(stands @ v.co).z for v in kite.data.vertices]
    size = SHIELD_HEIGHT / (max(highs) - min(highs))
    into = Matrix.Translation(centre) @ turn.to_4x4() @ Matrix.Scale(size, 4) @ stands
    shape.points = [into @ v.co for v in kite.data.vertices]
    layer = kite.data.uv_layers.active.data
    for face in kite.data.polygons:
        shape.faces.append(tuple(face.vertices))
        shape.corners += [tuple(layer[index].uv) for index in face.loop_indices]
    for thing in fresh:
        bpy.data.objects.remove(thing)
    return shape


def bow_frame(pack: dict) -> tuple[Matrix, float]:
    """Where a bow is held: X from the hand to the string, Y up along it, from the pack's own bow."""
    points = pack["bow"][0]
    ends = max(((a, b) for a in points for b in points), key=lambda pair: (pair[0] - pair[1]).length)
    up = (ends[0] - ends[1]).normalized()
    if up.dot(pack["bow_down"]) > 0:
        up.negate()
    middle = (ends[0] + ends[1]) / 2
    back = (middle - middle.dot(up) * up).normalized()
    # The string is on the archer's side of the hand.
    if back.dot(pack["bow_back"]) < 0:
        back.negate()
    grip = Matrix((back, up, back.cross(up))).transposed().to_4x4()
    return grip, (ends[0] - ends[1]).length


def make_bow(pack: dict, path: str) -> Shape:
    with bpy.data.libraries.load(path) as (names, wanted):
        wanted.objects = list(names.objects)
    stick = next(thing for thing in wanted.objects if thing and thing.type == "MESH")
    grip, length = bow_frame(pack)
    low = min(v.co.y for v in stick.data.vertices)
    high = max(v.co.y for v in stick.data.vertices)
    belly = min(v.co.x for v in stick.data.vertices), max(v.co.x for v in stick.data.vertices)
    tips_at = belly[0] if abs(max(stick.data.vertices, key=lambda v: v.co.y).co.x - belly[0]) < abs(
        max(stick.data.vertices, key=lambda v: v.co.y).co.x - belly[1]) else belly[1]
    hand_at = belly[1] if tips_at == belly[0] else belly[0]
    size = length / (high - low)
    toward = 1.0 if tips_at > hand_at else -1.0
    # Thicker than life, or it is lost at the height of the camera.
    into = grip @ Matrix.Diagonal((size * toward, size, size * 1.6, 1)) @ Matrix.Translation((-hand_at, 0, 0))
    shape = Shape(LEFT)
    order = 1 if toward > 0 else -1
    shape.add([into @ v.co for v in stick.data.vertices],
              [tuple(face.vertices)[::order] for face in stick.data.polygons], "yew")
    for thing in wanted.objects:
        if thing:
            bpy.data.objects.remove(thing)
    return shape


def make_string(pack: dict, bow: Shape) -> Shape:
    """Two halves that meet at the bone the fingers draw: its middle vertices follow `nock`."""
    grip, length = bow_frame(pack)
    back = max((grip.inverted() @ p).x for p in bow.points)
    shape = Shape(LEFT)
    for end in (-1, 1):
        tip = grip @ Vector((back * 0.97, end * length * 0.49, 0))
        middle = grip @ Vector((back * 0.97, 0, 0))
        shape.tube([(tip, 0.02), (middle, 0.02)], "string", sides=3)
    return shape


def make_arrow(pack: dict, bow: Shape) -> Shape:
    grip, _ = bow_frame(pack)
    back = max((grip.inverted() @ p).x for p in bow.points)
    nock = grip @ Vector((back * 0.97, 0, 0))
    ahead = -(grip.to_3x3() @ Vector((1, 0, 0)))
    shape = Shape("nock")
    shape.tube([(nock, 0.022), (nock + ahead * 1.75, 0.022)], "ash", sides=3)
    shape.tube([(nock + ahead * 1.75, 0.05), (nock + ahead * 1.95, 0.004)], "iron", sides=4)
    shape.tube([(nock + ahead * 0.08, 0.075), (nock + ahead * 0.4, 0.03)], "feather", sides=3)
    return shape


def make_quiver() -> Shape:
    """On the back, its mouth over the right shoulder. In the armature's space, as is the hat."""
    shape = Shape("torso")
    low, high = Vector((0.24, 0.42, 2.25)), Vector((-0.30, 0.46, 3.45))
    shape.tube([(low, 0.13), (high, 0.17)], "leather", sides=7)
    along = (high - low).normalized()
    for shift in ((-0.07, 0.0), (0.05, 0.05), (0.02, -0.07)):
        foot = high + Vector((shift[0], shift[1], 0))
        shape.tube([(foot, 0.02), (foot + along * 0.22, 0.06), (foot + along * 0.36, 0.05)], "feather", sides=3)
    return shape


def make_hat() -> Shape:
    shape = Shape("head")
    at = Vector((0, 0.01, 0))
    rings = [(4.00, 0.56), (4.05, 0.55), (4.09, 0.27), (4.27, 0.23), (4.36, 0.10)]
    shape.tube([(at + Vector((0, 0, high)), radius) for high, radius in rings], "straw", sides=12)
    # A band in the side's colour, wide enough to be seen from above.
    shape.tube([(at + Vector((0, 0, high)), radius) for high, radius in ((4.07, 0.33), (4.23, 0.27))], "cloth", sides=12)
    return shape


def gear(pack: dict, paths: argparse.Namespace) -> dict[str, list[Shape]]:
    bow = make_bow(pack, paths.bow)
    return {
        "sword": [make_sword(pack)],
        "shield": [make_shield(pack, paths.shield)],
        "bow": [bow, make_string(pack, bow)],
        "arrow": [make_arrow(pack, bow)],
        "quiver": [make_quiver()],
        "hat": [make_hat()],
        "pick": [make_pick(pack)],
        "axe": [make_axe(pack)],
        "hammer": [make_hammer(pack)],
    }


# --- The mesh ---------------------------------------------------------------------------------------------


def place_uv(uv: tuple[float, float], unit: Unit, name: str) -> tuple[float, float]:
    tile = unit.tiles[name]
    left, top, right, bottom = tile.crop
    across = (uv[0] - left) / (right - left)
    down = (1.0 - uv[1] - top) / (bottom - top)
    # A texel's width off the edges, which the smaller copies of the skin blend across.
    across, down = (min(max(value, 0.004), 0.996) for value in (across, down))
    return ((tile.at[0] + across * tile.size[0]) / unit.skin[0],
            1.0 - (tile.at[1] + down * tile.size[1]) / unit.skin[1])


def wear(part, unit: Unit):
    """One of the pack's meshes as this unit wears it: closed hands, whole bones, its corner of the skin."""
    thing = bpy.data.objects[part.mesh].copy()
    thing.data = thing.data.copy()
    thing.parent = None
    link(thing)
    for modifier in list(thing.modifiers):
        thing.modifiers.remove(modifier)
    rig = bpy.data.objects[RIG]
    thing.modifiers.new("rig", "ARMATURE").object = rig
    bpy.context.view_layer.objects.active = thing
    with bpy.context.temp_override(object=thing, active_object=thing):
        bpy.ops.object.modifier_apply(modifier="rig")
    dropped = {slot for slot, tile in enumerate(part.tiles) if tile is None}
    layer = thing.data.uv_layers[0]
    layer.name = "UV"
    for face in thing.data.polygons:
        face.select = face.material_index in dropped
        name = part.tiles[face.material_index]
        for index in face.loop_indices:
            if name:
                layer.data[index].uv = place_uv(tuple(layer.data[index].uv), unit, name)
    if dropped:
        cut_selected(thing)
    thing.data.materials.clear()
    merge_groups(thing)
    return thing


def cut_selected(thing) -> None:
    import bmesh

    mesh = bmesh.new()
    mesh.from_mesh(thing.data)
    bmesh.ops.delete(mesh, geom=[face for face in mesh.faces if face.select], context="FACES")
    mesh.to_mesh(thing.data)
    mesh.free()


def merge_groups(thing) -> None:
    """Every vertex on the bones that stay."""
    names = [group.name for group in thing.vertex_groups]
    shares = [{} for _ in thing.data.vertices]
    for vertex in thing.data.vertices:
        for element in vertex.groups:
            bone = kept_bone(names[element.group])
            shares[vertex.index][bone] = shares[vertex.index].get(bone, 0.0) + element.weight
    thing.vertex_groups.clear()
    for index, share in enumerate(shares):
        for bone, weight in sorted(share.items()):
            if weight > 0.01:
                group = thing.vertex_groups.get(bone) or thing.vertex_groups.new(name=bone)
                group.add([index], weight, "REPLACE")


def attach(name: str, shape: Shape, unit: Unit, hold: Matrix):
    """A piece of gear as a mesh on its bone. What hangs on the body is built in the armature's space."""
    data = bpy.data.meshes.new(name)
    data.from_pydata([hold @ point for point in shape.points], [], shape.faces)
    layer = data.uv_layers.new(name="UV")
    for index, uv in enumerate(shape.corners):
        layer.data[index].uv = place_uv(uv, unit, shape.tile)
    data.validate()
    thing = bpy.data.objects.new(name, data)
    link(thing)
    thing.vertex_groups.new(name=shape.bone).add(range(len(shape.points)), 1.0, "REPLACE")
    return thing


def pull_string(thing, nock: Vector) -> None:
    near = [v.index for v in thing.data.vertices if (v.co - nock).length < 0.1]
    thing.vertex_groups[LEFT].remove(near)
    thing.vertex_groups.new(name="nock").add(near, 1.0, "REPLACE")


def join(things: list, name: str):
    bpy.ops.object.select_all(action="DESELECT")
    for thing in things:
        thing.select_set(True)
    bpy.context.view_layer.objects.active = things[0]
    bpy.ops.object.join()
    body = bpy.context.view_layer.objects.active
    body.name = body.data.name = name
    return body


# --- The skeleton -----------------------------------------------------------------------------------------


def close_hands(rig) -> None:
    """The fingers as the pack's fighter holds them, everything else at rest."""
    motion.pose_at(rig, GRIP, 1)
    for bone in rig.pose.bones:
        if not bone.name.startswith(FINGERS):
            bone.matrix_basis = Matrix()
    rig.animation_data.action = None
    bpy.context.view_layer.update()


def make_skeleton(rig, unit: str, nock: Vector):
    """The unit's own: the pack's without the bones nobody sees, and with those of what it holds."""
    own = rig.copy()
    own.data = rig.data.copy()
    own.animation_data_clear()
    own.name = own.data.name = f"{unit}_rig"
    link(own)
    for bone in own.pose.bones:
        bone.matrix_basis = Matrix()
    bpy.context.view_layer.objects.active = own
    bpy.ops.object.mode_set(mode="EDIT")
    bones = own.data.edit_bones
    for bone in [b for b in bones if kept_bone(b.name) != b.name]:
        bones.remove(bone)
    extra = {"nock": (LEFT, nock)} if "arrow" in UNITS[unit].gear else {}
    hand = bones[RIGHT].head.copy()
    extra |= {f"tool_{name}": (RIGHT, hand) for name in ("pick", "axe", "hammer") if name in UNITS[unit].gear}
    for name, (parent, head) in extra.items():
        bone = bones.new(name)
        bone.parent = bones[parent]
        # The same axes as the bone it hangs on, so that a move of it is a move there.
        bone.matrix = bones[parent].matrix.copy()
        bone.length = bones[parent].length
        bone.translate(head - bone.head)
    if "sword" not in UNITS[unit].gear and not any(name.startswith("tool_") for name in extra):
        bones.remove(bones[RIGHT])
    if "shield" not in UNITS[unit].gear and "bow" not in UNITS[unit].gear:
        bones.remove(bones[LEFT])
    for bone in bones:
        bone.use_deform = True
    bpy.ops.object.mode_set(mode="OBJECT")
    return own


def limit_weights(body) -> None:
    bpy.ops.object.select_all(action="DESELECT")
    body.select_set(True)
    bpy.context.view_layer.objects.active = body
    bpy.ops.object.vertex_group_limit_total(group_select_mode="ALL", limit=INFLUENCES)
    bpy.ops.object.vertex_group_normalize_all(group_select_mode="ALL", lock_active=False)


def make_unit(name: str, pieces: dict[str, list[Shape]], pack: dict, out: Path) -> dict:
    unit = UNITS[name]
    rig = bpy.data.objects[RIG]
    close_hands(rig)
    grip, _ = bow_frame(pack)
    back = max((grip.inverted() @ p).x for p in pieces["bow"][0].points)
    rests = {bone.name: bone.matrix_local.copy() for bone in rig.data.bones}
    nock = rests[LEFT] @ (grip @ Vector((back * 0.97, 0, 0)))
    things = [wear(part, unit) for part in unit.parts]
    for piece in unit.gear:
        for number, shape in enumerate(pieces[piece]):
            holder = {"nock": LEFT}.get(shape.bone, RIGHT if shape.bone.startswith("tool_") else shape.bone)
            worn = shape.bone in ("torso", "head")
            thing = attach(f"{piece}{number}", shape, unit, Matrix() if worn else rests[holder])
            if piece == "bow" and number == 1:
                pull_string(thing, nock)
            things.append(thing)
    own = make_skeleton(rig, name, nock)
    body = join(things, name)
    limit_weights(body)
    body.data.shade_smooth()
    body.data.set_sharp_from_angle(angle=0.9)

    clips = motion.make_clips(name, rig, own, grip, SCALE)
    fit = ABOUT_FACE @ Matrix.Scale(SCALE, 4)
    fit = Matrix.Translation((0, 0, -MIDDLE)) @ fit
    body.data.transform(fit)
    motion.fit(own, fit, SCALE)
    body.modifiers.new("rig", "ARMATURE").object = own
    body.parent = own
    export(body, own, out / f"{name}.glb")
    print("UNIT", name, "triangles", sum(len(p.vertices) - 2 for p in body.data.polygons),
          "joints", len(own.data.bones), "clips", clips)
    for thing in (body, own):
        bpy.data.objects.remove(thing)
    for action in [a for a in bpy.data.actions if a.name in clips]:
        bpy.data.actions.remove(action)
    return clips


def export(body, rig, path: Path) -> None:
    # Here, as the import of the shield brought its own.
    render = bpy.context.scene.render
    render.fps, render.fps_base = motion.RATE, 1.0
    bpy.ops.object.select_all(action="DESELECT")
    body.select_set(True)
    rig.select_set(True)
    bpy.ops.export_scene.gltf(
        filepath=str(path), export_format="GLB", use_selection=True, export_yup=True, export_materials="NONE",
        export_cameras=False, export_lights=False, export_extras=False, export_skins=True,
        export_def_bones=False, export_tangents=False, export_animations=True,
        export_animation_mode="NLA_TRACKS", export_force_sampling=True, export_optimize_animation_size=True)


def main() -> None:
    paths = arguments()
    out = Path(paths.out)
    bpy.ops.wm.open_mainfile(filepath=paths.characters, use_scripts=False)
    rig = bpy.data.objects[RIG]
    link(rig)
    pack = held(paths.rig, ("main_hand_sword_old", "bow"))
    pack |= motion.held_directions(rig)
    pieces = gear(pack, paths)
    clips = {name: make_unit(name, pieces, pack, out) for name in UNITS}
    (out / "clips.json").write_text(json.dumps(clips, indent=1))


if __name__ == "__main__":
    main()
