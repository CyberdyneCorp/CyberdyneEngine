# SPDX-License-Identifier: MIT
"""What a unit of samples/12-rts is made of, for the two halves of make_rts_models.py.

A unit wears parts of the pack's character, each with a painted skin of its own. They become one mesh with
one skin, so that a unit is one draw: every part's skin gets a tile of the unit's, and the part's texture
coordinates move there.
"""

from __future__ import annotations

from dataclasses import dataclass

#: The sides, and the colour each paints its cloth with, sRGB.
SIDES = {"blue": (52, 110, 224), "red": (220, 44, 36)}

WHOLE = (0.0, 0.0, 1.0, 1.0)
#: Which pixels of a tile take the side's colour, by the name make_rts_models.py knows them under.
PLAIN, STEEL, GREEN, WOOD, SHIRT, BAND = "", "steel", "green", "wood", "shirt", "band"


@dataclass(frozen=True)
class Tile:
    """Where one original skin, or `crop` of it (left, top, right, bottom), lies in the unit's skin."""

    source: str
    at: tuple[int, int]
    size: tuple[int, int] = (256, 256)
    crop: tuple[float, float, float, float] = WHOLE
    dyed: str = PLAIN
    #: Roughness, and how metal its bright and grey parts are.
    rough: float = 0.9
    metal: float = 0.0


@dataclass(frozen=True)
class Part:
    """A mesh of the pack, and the tile of each of its material slots: None drops the slot's faces."""

    mesh: str
    tiles: tuple[str | None, ...]


@dataclass(frozen=True)
class Unit:
    parts: tuple[Part, ...]
    tiles: dict[str, Tile]
    #: Gear by the name rts_units_blender.py builds it under.
    gear: tuple[str, ...]
    #: The skin, across and down, in texels.
    skin: tuple[int, int] = (1024, 512)


#: Plain colours for what is built and not painted: one row of squares.
SWATCHES = {
    "steel": (150, 154, 160),
    "iron": (74, 76, 80),
    "brass": (150, 112, 50),
    "leather": (84, 54, 34),
    "ash": (128, 94, 58),
    "straw": (190, 156, 92),
    "feather": (206, 202, 192),
    "string": (214, 204, 180),
    "yew": (92, 48, 24),
    "cloth": (200, 200, 200),
}
SWATCH_TILE = "swatches"


def swatch_uv(name: str) -> tuple[float, float]:
    """The middle of a swatch in its tile, which has them side by side."""
    return (list(SWATCHES).index(name) + 0.5) / len(SWATCHES), 0.5


def swatches(at: tuple[int, int]) -> Tile:
    return Tile(SWATCH_TILE, at, (250, 28), dyed=BAND, rough=0.6)


UNITS = {
    "swordsman": Unit(
        parts=(
            Part("human_male_heavy_armor", ("armour",)),
            Part("human_male_heavy_boots", ("boots",)),
            Part("human_male_heavy_gloves", ("gloves",)),
            Part("human_male_heavy_helmet", ("helmet",)),
            Part("human_male_head_4", ("head",)),
            Part("human_male_medium_armor", (None, "tabard")),
        ),
        tiles={
            "armour": Tile("tex_human_female_heavy_armor", (0, 0), (512, 512), dyed=STEEL, rough=0.5, metal=0.5),
            "boots": Tile("tex_human_female_heavy_boots", (512, 0), rough=0.45, metal=0.5),
            "gloves": Tile("tex_human_female_heavy_gloves", (768, 0), rough=0.45, metal=0.5),
            "helmet": Tile("tex_human_female_heavy_helmet", (512, 256), rough=0.4, metal=0.5),
            "head": Tile("tex_human_male_head_4", (768, 256), rough=0.65),
            "tabard": Tile("tex_human_male_medium_armor", (0, 512), crop=(0.5, 0.5, 1.0, 1.0), dyed=GREEN),
            "shield": Tile("kite", (512, 512), (512, 512), dyed=WOOD, rough=0.6),
            "swatches": swatches((0, 992)),
        },
        gear=("sword", "shield"),
        skin=(1024, 1024),
    ),
    "archer": Unit(
        parts=(
            Part("human_male_medium_armor", ("leathers", "leathers")),
            Part("human_male_medium_boots", ("boots",)),
            Part("human_male_medium_gloves", ("gloves",)),
            Part("human_male_medium_helmet", ("hood",)),
            Part("human_male_head_5", ("head",)),
        ),
        tiles={
            # The skirt is painted in the same picture as the rest.
            "leathers": Tile("tex_human_male_medium_armor", (0, 0), (512, 512), dyed=GREEN, rough=0.85),
            "boots": Tile("tex_human_female_medium_boots", (512, 0), rough=0.8),
            "gloves": Tile("tex_human_female_medium_gloves", (768, 0), rough=0.8),
            "hood": Tile("tex_human_female_medium_helmet", (512, 256), dyed=GREEN),
            "head": Tile("tex_human_male_head_5", (768, 256), rough=0.65),
            "swatches": swatches((256, 208)),
        },
        gear=("bow", "arrow", "quiver"),
    ),
    "worker": Unit(
        parts=(
            Part("human_male_light_armor_2", ("clothes",)),
            Part("human_male_light_boots_2", ("boots",)),
            Part("human_male_light_gloves_3", ("hands",)),
            Part("human_male_head_2", ("head",)),
        ),
        tiles={
            "clothes": Tile("tex_human_male_light_armor_2", (0, 0), (512, 512), crop=(0.0, 0.0, 0.5, 1.0),
                            dyed=SHIRT),
            "boots": Tile("tex_human_female_light_boots_2", (512, 0), rough=0.8),
            "hands": Tile("tex_human_male_light_gloves_3", (768, 0), rough=0.65),
            "head": Tile("tex_human_male_head_2", (768, 256), rough=0.65),
            "swatches": swatches((512, 256)),
        },
        gear=("hat", "pick", "axe", "hammer"),
    ),
}
