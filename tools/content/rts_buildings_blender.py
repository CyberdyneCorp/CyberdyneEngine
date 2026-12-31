# SPDX-License-Identifier: MIT
"""The second Blender half of make_rts_models.py: the buildings of samples/12-rts.

    blender -b --factory-startup --disable-autoexec --python-exit-code 1 --python rts_buildings_blender.py -- \\
        --gatehouse GateHouse2Upload.blend --house2 House2_1Upload.blend --house3 House3Upload.blend --out DIR

Writes `buildings.glb` with one mesh a building and `plan-<building>.glb` for the two that are put up, in the
sizes the game has: it is their bodies, their places on the ground and their patterns that a model fits, and
not the other way round. The materials are names only, and make_rts_models.py fills them in.

A keep is the gatehouse with its two round towers and the same two again behind it; a tower is one of them.
The houses come without the handles of their doors and windows, which are half their triangles and a
centimetre long.
"""

from __future__ import annotations

import argparse
import math
import sys
from collections.abc import Callable
from pathlib import Path

import bmesh
import bpy
from mathutils import Matrix, Vector

#: In the order of the file, which is the order of a mesh's slots in the editor.
SLOTS = ("stone", "wood", "plaster", "brick", "trim", "roof", "flag")
#: What the originals call these. Anything else with a name of its own is wood.
MADE_OF = {
    "StoneWall": "stone", "Stone": "stone", "GreyBrick2": "brick", "GreyBricks": "brick", "GreyStone2": "stone",
    "Brick": "brick", "Plaster": "plaster", "RoofTiles": "roof", "RoofTiles3": "roof", "Flag": "flag",
    "DoorType1_1": "trim", "DoorType1_2": "trim", "WindowBlue1": "trim", "WindowBlue2": "trim",
    "RustedMetal": "trim", "LogEdgeWeathered": "trim", "Black": "trim",
}
#: The quarter of the trim's picture that each of its materials has: from the left, from the bottom.
TRIM = {"DoorType1_1": (0, 1), "DoorType1_2": (0, 1), "WindowBlue1": (1, 1), "WindowBlue2": (1, 1),
        "LogEdgeWeathered": (0, 0), "RustedMetal": (1, 0), "Black": (1, 0)}
#: Points in the last quarter that are plain iron and plain dark.
PLAIN = {"RustedMetal": (0.625, 0.25), "Black": (0.875, 0.25)}
#: Metres a shingle picture covers on what is built here, in the pack's scale.
SHINGLES = 3.2


def arguments() -> argparse.Namespace:
    parser = argparse.ArgumentParser()
    for name in ("gatehouse", "house2", "house3", "out"):
        parser.add_argument(f"--{name}", required=True)
    return parser.parse_args(sys.argv[sys.argv.index("--") + 1 :])


class Building:
    """Triangles with a slot and texture coordinates, in the axes of the file they come from."""

    def __init__(self) -> None:
        self.mesh = bmesh.new()
        self.uv = self.mesh.loops.layers.uv.new("UV")

    def take(self, thing, wanted: Callable[[Vector], bool] | None = None,
             matrix: Matrix | None = None) -> None:
        """The faces of `thing` whose middles are `wanted`, moved by `matrix`."""
        data = thing.data
        layer = data.uv_layers.active.data
        names = [slot.name.split(".")[0] if slot else "" for slot in data.materials] or [""]
        place = (matrix or Matrix()) @ thing.matrix_world
        flips = place.determinant() < 0
        corners: dict[int, bmesh.types.BMVert] = {}
        for face in data.polygons:
            if wanted and not wanted(thing.matrix_world @ face.center):
                continue
            order = list(zip(face.vertices, face.loop_indices))
            if flips:
                order.reverse()
            points = []
            for vertex, _ in order:
                if vertex not in corners:
                    corners[vertex] = self.mesh.verts.new(place @ data.vertices[vertex].co)
                points.append(corners[vertex])
            self.face(points, [tuple(layer[loop].uv) for _, loop in order], names[face.material_index],
                      face.use_smooth)

    def face(self, points: list, uvs: list[tuple[float, float]], name: str, smooth: bool = False) -> None:
        try:
            made = self.mesh.faces.new(points)
        except ValueError:  # The pack has a few faces twice.
            return
        made.material_index = SLOTS.index(MADE_OF.get(name, "wood"))
        made.smooth = smooth
        for loop, uv in zip(made.loops, uvs):
            loop[self.uv].uv = trimmed(name, uv)

    def polygon(self, corners: list[Vector], uvs: list[tuple[float, float]], name: str) -> None:
        self.face([self.mesh.verts.new(corner) for corner in corners], uvs, name)

    def cone(self, foot: Vector, radius: float, rise: float, sides: int = 14) -> None:
        """A turret's roof, its shingles in courses round it."""
        tip = foot + Vector((0, 0, rise))
        slant = math.hypot(radius, rise) / SHINGLES
        ring = [foot + radius * Vector((math.cos(2 * math.pi * k / sides), math.sin(2 * math.pi * k / sides), 0))
                for k in range(sides)]
        wide = 2 * math.pi * radius / sides / SHINGLES
        for k in range(sides):
            self.polygon([ring[k], ring[(k + 1) % sides], tip], [(k * wide, 0), ((k + 1) * wide, 0),
                                                                 ((k + 0.5) * wide, slant)], "RoofTiles")
        self.polygon(list(reversed(ring)), [(0, 0)] * sides, "Wood")

    def pole(self, foot: Vector, high: float, thick: float, cloth: tuple[float, float]) -> None:
        """A flag on a pole: the cloth hangs to +X, seen from either side."""
        top = foot + Vector((0, 0, high))
        for k in range(4):
            a, b = (Vector((math.cos(t), math.sin(t), 0)) * thick
                    for t in (k * math.pi / 2, (k + 1) * math.pi / 2))
            self.polygon([foot + a, foot + b, top + b, top + a], [(0, 0), (0.1, 0), (0.1, 1), (0, 1)], "Wood")
        wide, tall = cloth
        steps = 4
        for k in range(steps):
            near, far = k / steps, (k + 1) / steps
            points = [top + Vector((share * wide, 0.12 * wide * math.sin(share * 5) * share, down * tall))
                      for share, down in ((near, -1), (far, -1), (far, 0), (near, 0))]
            uvs = [(0.05 + 0.9 * share, 0.1 + 0.8 * high) for share, high in ((near, 0), (far, 0), (far, 1), (near, 1))]
            self.polygon(points, uvs, "Flag")
            self.polygon(points[::-1], uvs[::-1], "Flag")

    def box(self, low: Vector, high: Vector) -> None:
        """A crate of boards."""
        for axis in range(3):
            u, v = (axis + 1) % 3, (axis + 2) % 3
            for end in (low, high):
                corners = []
                for du, dv in ((0, 0), (1, 0), (1, 1), (0, 1)):
                    corner = end.copy()
                    corner[u], corner[v] = (low, high)[du][u], (low, high)[dv][v]
                    corners.append(corner)
                uvs = [(0, 0), (0.5, 0), (0.5, 0.5), (0, 0.5)]
                self.polygon(corners if end is high else corners[::-1], uvs, "Wood")

    def barrel(self, foot: Vector, radius: float, high: float, sides: int = 9) -> None:
        rings = [(0.0, 0.85), (0.5, 1.0), (1.0, 0.85)]
        points = [[foot + Vector((radius * wide * math.cos(t), radius * wide * math.sin(t), share * high))
                   for t in (2 * math.pi * k / sides for k in range(sides))] for share, wide in rings]
        for lower, upper, row in zip(points, points[1:], (0.0, 0.5)):
            for k in range(sides):
                near, far = k / sides, (k + 1) / sides
                self.polygon([lower[k], lower[(k + 1) % sides], upper[(k + 1) % sides], upper[k]],
                             [(row, near), (row, far), (row + 0.5, far), (row + 0.5, near)], "Wood")
        self.polygon(points[-1], [(0.5 + 0.2 * math.cos(k), 0.5 + 0.2 * math.sin(k)) for k in range(sides)], "Wood")

    def bounds(self) -> tuple[Vector, Vector]:
        found = [vertex.co for vertex in self.mesh.verts]
        return (Vector([min(p[axis] for p in found) for axis in range(3)]),
                Vector([max(p[axis] for p in found) for axis in range(3)]))

    def fit(self, within: tuple[Vector, Vector], half: tuple[float, float], low: float, high: float) -> None:
        """Stretches it so that the box `within` it has these half sizes on the ground, and these heights."""
        least, most = within
        size = (2 * half[0] / (most.x - least.x), 2 * half[1] / (most.y - least.y), (high - low) / (most.z - least.z))
        middle = (least + most) / 2
        move = Matrix.Translation((0, 0, low)) @ Matrix.Diagonal((*size, 1))
        self.mesh.transform(move @ Matrix.Translation((-middle.x, -middle.y, -least.z)))

    def data(self, name: str) -> Stored:
        """What outlives the file it was made in."""
        self.mesh.normal_update()
        self.mesh.verts.index_update()
        faces = [(tuple(v.index for v in face.verts), face.material_index, face.smooth,
                  [tuple(loop[self.uv].uv) for loop in face.loops]) for face in self.mesh.faces]
        print("BUILDING", name, "triangles", sum(len(face[0]) - 2 for face in faces),
              "slots", sorted({SLOTS[face[1]] for face in faces}))
        return [tuple(v.co) for v in self.mesh.verts], faces


Stored = tuple[list[tuple[float, float, float]], list[tuple]]


def restored(name: str, stored: Stored, slots: list):
    points, faces = stored
    data = bpy.data.meshes.new(name)
    data.from_pydata(points, [], [face[0] for face in faces])
    layer = data.uv_layers.new(name="UV")
    for slot in slots:
        data.materials.append(slot)
    for made, (_, slot, smooth, uvs) in zip(data.polygons, faces):
        made.material_index, made.use_smooth = slot, smooth
        for loop, uv in zip(made.loop_indices, uvs):
            layer.data[loop].uv = uv
    data.validate()
    data.set_sharp_from_angle(angle=0.6)
    return bpy.data.objects.new(name, data)


def trimmed(name: str, uv: tuple[float, float]) -> tuple[float, float]:
    """`uv` in the trim's picture, for what is there."""
    if name in PLAIN:
        return PLAIN[name]
    if name not in TRIM:
        return uv
    column, row = TRIM[name]
    across, up = (min(max(value, 0.01), 0.99) for value in uv)
    return (column + across) / 2, (row + up) / 2


#: The pictures that are packed in the originals, by the name make_rts_models.py has for each.
PICTURES = {"stone": "StoneWall1.jpg", "wood": "Wood.jpg", "plaster": "Plaster.jpg", "brick": "GreyBricks2.jpg",
            "roof": "RoofTiles.jpg", "flag": "Flag.png", "door": "DoorType1_2.jpg", "window": "WindowBlue1",
            "log": "TreeLogEdgeWeathered.jpg"}


def opened(path: str, out: Path) -> dict:
    """The meshes of a file, once its pictures are written to `out` as they are."""
    bpy.ops.wm.open_mainfile(filepath=path, use_scripts=False)
    bpy.context.view_layer.update()
    for name, picture in PICTURES.items():
        found = bpy.data.images.get(picture)
        if found is not None and found.packed_file is not None:
            (out / f"{name}.picture").write_bytes(found.packed_file.data)
    return {thing.name: thing for thing in bpy.data.objects if thing.type == "MESH"}


# --- The four ---------------------------------------------------------------------------------------------

#: The gatehouse's left tower in its own axes: its middle, and its platform's height and radius.
TURRET, PLATFORM, INSIDE = Vector((-6.55, 2.42, 0)), 9.3, 3.1
#: How far behind the front towers the two at the back stand, and how much longer the hall between them is.
BEHIND, LONGER = 11.6, 1.9
#: The gatehouse's front is its +Y, and a house's its -Y.
ABOUT = Matrix.Rotation(math.pi, 4, "Z")


def islands(thing) -> list[set[int]]:
    """The faces of each piece of `thing` that hangs together."""
    mesh = bmesh.new()
    mesh.from_mesh(thing.data)
    left, pieces = set(mesh.faces), []
    while left:
        front, piece = [left.pop()], set()
        while front:
            face = front.pop()
            piece.add(face.index)
            near = {other for edge in face.edges for other in edge.link_faces} & left
            left -= near
            front += near
        pieces.append(piece)
    mesh.free()
    return pieces


def piece_of(thing, wanted: Callable[[int, Vector], bool]):
    """`thing` with only those pieces that are `wanted`, by their count of faces and their middle."""
    kept: set[int] = set()
    for piece in islands(thing):
        middle = sum((thing.data.polygons[index].center for index in piece), Vector()) / len(piece)
        if wanted(len(piece), thing.matrix_world @ middle):
            kept |= piece
    copy = thing.copy()
    copy.data = thing.data.copy()
    mesh = bmesh.new()
    mesh.from_mesh(copy.data)
    bmesh.ops.delete(mesh, geom=[face for face in mesh.faces if face.index not in kept], context="FACES")
    mesh.to_mesh(copy.data)
    mesh.free()
    return copy


def make_keep(things: dict) -> Building:
    keep = Building()
    walls = things["GateHouse"]
    tower = piece_of(walls, lambda faces, at: 300 < faces < 500 and at.x < 0)
    hall = piece_of(walls, lambda faces, at: faces > 500)
    across = Matrix.Diagonal((-1, 1, 1, 1))
    back = Matrix.Translation((0, 2 * TURRET.y - BEHIND, 0)) @ Matrix.Diagonal((1, -1, 1, 1))
    front = 3.13
    longer = Matrix.Translation((0, front, 0)) @ Matrix.Diagonal((1, LONGER, 1, 1)) @ Matrix.Translation((0, -front, 0))
    places = [Matrix(), across, back, back @ across]
    for place in places:
        keep.take(tower, matrix=ABOUT @ place)
    keep.take(hall, matrix=ABOUT @ longer)
    whole = keep.bounds()
    # A door in either end of the passage under the hall, which would be open to the sky behind.
    for way, y in ((1, 1.9), (-1, front - LONGER * 6.4)):
        gate = [Vector((way * 1.9, y, -4)), Vector((-way * 1.9, y, -4)), Vector((-way * 1.9, y, 1.6)),
                Vector((way * 1.9, y, 1.6))]
        keep.polygon([ABOUT @ corner for corner in gate], [(0, 0), (1, 0), (1, 1), (0, 1)], "DoorType1_2")
    for place in places:
        foot = ABOUT @ place @ Vector((TURRET.x, TURRET.y, PLATFORM))
        keep.cone(foot, INSIDE, 4.6)
        keep.pole(foot + Vector((0, 0, 4.3)), 2.6, 0.12, (2.6, 1.5))
    hang(keep, ABOUT @ Vector((0, front + 0.25, 5.6)), 3.0, 5.0)
    keep.fit(whole, (4.0, 3.5), KEEP_FOOT, KEEP_FOOT + 6.0)
    return keep


def make_tower(things: dict) -> Building:
    tower = Building()
    walls = piece_of(things["GateHouse"], lambda faces, at: 300 < faces < 500 and at.x < 0)
    tower.take(walls, matrix=ABOUT @ Matrix.Translation(-TURRET))
    whole = tower.bounds()
    foot = Vector((0, 0, PLATFORM))
    tower.cone(foot, INSIDE, 5.0)
    tower.pole(foot + Vector((0, 0, 4.7)), 3.0, 0.14, (3.4, 1.9))
    hang(tower, Vector((0, -3.75, 5.2)), 2.4, 5.0)
    tower.fit(whole, (1.4, 1.4), TOWER_FOOT, TOWER_FOOT + 6.1)
    return tower


def hang(building: Building, top: Vector, wide: float, tall: float) -> None:
    """A banner down a wall that looks to -Y, on a rod."""
    left, right = top - Vector((wide / 2, 0, 0)), top + Vector((wide / 2, 0, 0))
    down = Vector((0, 0, tall))
    building.polygon([left - down, right - down, right, left], [(0.03, 0.03), (0.97, 0.03), (0.97, 0.97), (0.03, 0.97)],
                     "Flag")
    rise, out = Vector((0, 0, 0.18)), Vector((0, -0.12, 0))
    building.polygon([left - rise + out, right - rise + out, right + rise + out, left + rise + out],
                     [(0, 0), (1, 0), (1, 0.1), (0, 0.1)], "Wood")


def make_barracks(things: dict) -> Building:
    """The long house, without the balcony and the stair at its back."""
    house = Building()
    for name, thing in things.items():
        if "Handle" not in name and not name.startswith(("BackBalcony", "WoodenStair", "Door3", "Chimney")):
            house.take(thing)
    whole = house.bounds()
    house.take(things["Chimney"])
    for x in (-3.6, -0.6):
        hang(house, Vector((x, -1.2, 2.75)), 0.95, 2.1)
    house.pole(Vector((-8.4, -0.6, 4.5)), 4.6, 0.09, (2.4, 1.3))
    house.fit(whole, (4.2, 3.4), GROUND, 6.0)
    return house


def make_storehouse(things: dict) -> Building:
    """The low wing of the tall house, with goods before it."""
    store = Building()
    for name in ("RightLevel1", "RightLevel2", "WoodRight", "StoneRight", "DoorRight1", "DoorRightFrame1",
                 "DoorLeft1Step.001", "Window1RightLevel1", "Window2RightLevel1", "Window1RightLevel2",
                 "Window2RightLevel2", "Window3RightLevel2", "Window4RightLevel2", "Window3LeftLevel1",
                 "Window1RightLevel3"):
        store.take(things[name])
    for name in ("Roof", "WindowFrames"):
        store.take(piece_of(things[name], lambda _, at: at.x > 3.4 and at.z < 6.6 and at.y > -0.5))
    whole = store.bounds()
    hang(store, Vector((6.7, -0.45, 4.6)), 1.3, 2.4)
    store.pole(Vector((8.6, 0.2, 4.0)), 3.6, 0.09, (2.1, 1.2))
    store.fit(whole, (3.2, 2.2), GROUND, 4.9)
    store.mesh.transform(Matrix.Translation((0, 0.5, 0)))
    store.box(Vector((-2.9, -2.6, GROUND)), Vector((-2.0, -1.75, 0.75)))
    store.box(Vector((-1.9, -2.55, GROUND)), Vector((-1.2, -1.85, 0.55)))
    store.box(Vector((-2.75, -2.45, 0.75)), Vector((-2.15, -1.9, 1.3)))
    store.barrel(Vector((-0.6, -2.2, 0)), 0.33, 0.85)
    store.barrel(Vector((0.15, -2.3, 0)), 0.33, 0.85)
    return store


#: What is under the ground of a building's walls, for a slope; and of the two whose node is in the middle.
GROUND = -0.3
KEEP_FOOT, TOWER_FOOT = GROUND - 2.2, GROUND - 2.8
#: The ground that a building put up takes, as its plan shows it: across, and from front to back.
PLOTS = {"barracks": (9.0, 7.0), "storehouse": (7.0, 6.0)}


def make_banner() -> Building:
    """Where the player sent somebody: a flag on a pole, whose node is in the middle of it."""
    banner = Building()
    banner.pole(Vector((0, 0, -2.5)), 5.0, 0.07, (1.7, 1.1))
    return banner


def export(things: list, path: Path) -> None:
    for thing in things:
        bpy.context.scene.collection.objects.link(thing)
    bpy.ops.object.select_all(action="DESELECT")
    for thing in things:
        thing.select_set(True)
    bpy.ops.export_scene.gltf(filepath=str(path), export_format="GLB", use_selection=True, export_yup=True,
                              export_materials="EXPORT", export_cameras=False, export_lights=False,
                              export_extras=False, export_animations=False, export_tangents=False)
    for thing in things:
        bpy.data.objects.remove(thing)


def plan_of(thing, plot: tuple[float, float]):
    """`thing` in one colour, on a slab that is the ground it takes: where it would stand."""
    data = thing.data.copy()
    data.materials.clear()
    data.materials.append(bpy.data.materials.get("allowed") or bpy.data.materials.new("allowed"))
    mesh = bmesh.new()
    mesh.from_mesh(data)
    slab = bmesh.ops.create_cube(mesh, size=1.0)["verts"]
    bmesh.ops.transform(mesh, verts=slab, matrix=Matrix.Translation((0, 0, -0.45)) @ Matrix.Diagonal((*plot, 1.5, 1)))
    for face in mesh.faces:
        face.material_index = 0
    mesh.to_mesh(data)
    mesh.free()
    data.name = f"plan-{thing.name}"
    return bpy.data.objects.new(data.name, data)


def main() -> None:
    paths = arguments()
    made = {}
    for path, makers in ((paths.gatehouse, {"keep": make_keep, "tower": make_tower}),
                         (paths.house2, {"barracks": make_barracks}), (paths.house3, {"storehouse": make_storehouse})):
        things = opened(path, Path(paths.out))
        made |= {name: maker(things).data(name) for name, maker in makers.items()}
    made["banner"] = make_banner().data("banner")
    bpy.ops.wm.read_factory_settings(use_empty=True)
    slots = [bpy.data.materials.new(name) for name in SLOTS]
    things = [restored(name, stored, slots) for name, stored in made.items()]
    plans = {thing.name: plan_of(thing, PLOTS[thing.name]) for thing in things if thing.name in PLOTS}
    export(things, Path(paths.out) / "buildings.glb")
    for name, plan in plans.items():
        export([plan], Path(paths.out) / f"plan-{name}.glb")


if __name__ == "__main__":
    main()
