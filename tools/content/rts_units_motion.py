# SPDX-License-Identifier: MIT
"""How the units of samples/12-rts move: the clips rts_units_blender.py makes from the pack's motions.

The pack has a swing, a shot and a fall, each a few frames long and with no way back to where it began. The
game says when a blow lands, not when one is raised, so a clip that strikes BEGINS at the blow: it follows
through, comes back to the guard, and raises the arm in time for the next, one cooldown later. A worker's
stroke lands in the middle of its clip, which is where the game has its sound.
"""

from __future__ import annotations

import math
from dataclasses import dataclass

import bpy
from mathutils import Matrix, Quaternion, Vector

#: Keys a second.
RATE = 30
PACK_RATE = 24
#: Metres a second the game moves them at, and the seconds between two blows, shots and strokes: Soldier.swift's
#: and Worker.swift's.
SPEEDS = {"swordsman": 4.0, "archer": 4.0, "worker": 4.5}
BLOW, SHOT, STROKE = 1.0, 1.5, 50 / 60
FALL = 0.9
#: What is not in the hand is this much of its size, which is nothing to see and still a matrix.
HIDDEN = 0.001
#: Radians a bow leans from upright.
SLANT = 0.2

Key = tuple[float, str, float]


@dataclass(frozen=True)
class Clip:
    """Moments of the pack's motions, in seconds; between two of one motion it plays, else they blend."""

    keys: tuple[Key, ...]
    loop: bool = True
    #: The worker's tool in the hand.
    tool: str = ""
    #: From when the fingers have the string, and until when: the end of the clip is the release.
    drawn: tuple[float, float] | None = None


def whole(action: str, seconds: float) -> tuple[Key, ...]:
    return ((0.0, action, 1.0), (seconds, action, 19.0))


GUARD, SWING = "idle_combat_main_hand_melee", "cast_main_hand_melee"
AIM, DRAW, LOOSE = "idle_combat_two_handed_bow", "channel_two_handed_bow", "cast_two_handed_bow"
CHOP = "cast_two_handed_melee"
#: One who is on the ground when a match is gone on with settles there: an importer leaves a clip out that does
#: not move.
FALLS = {
    "fall": Clip(((0.0, "death", 1.0), (FALL, "death", 20.0)), loop=False),
    "lying": Clip(((0.0, "death", 18.5), (0.2, "death", 20.0)), loop=False),
}


def stroke(tool: str, swing: str) -> Clip:
    """Down in the middle, and slowly up again."""
    half = STROKE / 2
    return Clip(((0.0, swing, 2.0), (half - 0.2, swing, 1.0), (half, swing, 9.0), (half + 0.08, swing, 10.0),
                 (STROKE, swing, 2.0)), tool=tool)


CLIPS = {
    "swordsman": {
        "idle": Clip(whole("idle", 2.5)),
        "guard": Clip(whole(GUARD, 2.0)),
        "strike": Clip(((0.0, SWING, 8.5), (0.07, SWING, 10.0), (0.35, GUARD, 1.0), (0.5, GUARD, 4.0),
                        (0.7, SWING, 1.0), (BLOW, SWING, 8.5))),
        **FALLS,
    },
    "archer": {
        "idle": Clip(whole("idle", 2.5)),
        "guard": Clip(whole(AIM, 2.0)),
        "strike": Clip(((0.0, DRAW, 19.0), (0.1, LOOSE, 10.0), (0.35, LOOSE, 10.0), (0.6, AIM, 1.0),
                        (0.95, DRAW, 1.0), (SHOT, DRAW, 19.0)), drawn=(0.95, SHOT)),
        **FALLS,
    },
    "worker": {
        "idle": Clip(whole("idle", 2.5)),
        "dig": stroke("pick", CHOP),
        "chop": stroke("axe", CHOP),
        "hammer": stroke("hammer", SWING),
        **FALLS,
    },
}
RUN = "run"
#: How much of the pack's stride they take: it is a sprint's, and at a trot's speed it would float.
STRIDE = 0.76
LEGS = tuple(f"{bone}_{side}" for bone in ("leg_upper", "leg_lower", "foot") for side in "LR")


def full(action: str) -> str:
    return action if action.startswith("human_male_") else f"human_male_{action}"


def pose_at(rig, action: str, frame: float) -> None:
    """The rig as `action` has it, and at rest where that says nothing."""
    for bone in rig.pose.bones:
        bone.matrix_basis = Matrix()
    chosen = bpy.data.actions[full(action)]
    if rig.animation_data is None:
        rig.animation_data_create()
    rig.animation_data.action = chosen
    if chosen.slots:
        rig.animation_data.action_slot = chosen.slots[0]
    whole_frame = math.floor(frame)
    bpy.context.scene.frame_set(whole_frame, subframe=frame - whole_frame)
    bpy.context.view_layer.update()


Pose = dict[str, tuple]


def sampled(rig, names: list[str], action: str, frame: float) -> Pose:
    pose_at(rig, action, frame)
    return {name: rig.pose.bones[name].matrix_basis.decompose() for name in names}


def mixed(a: Pose, b: Pose, share: float) -> Pose:
    return between(a, b, share * share * (3 - 2 * share))


def between(a: Pose, b: Pose, share: float) -> Pose:
    return {name: (a[name][0].lerp(b[name][0], share), a[name][1].slerp(b[name][1], share),
                   a[name][2].lerp(b[name][2], share)) for name in a}


def pose_of(rig, names: list[str], clip: Clip, at: float) -> Pose:
    following = next((k for k in range(1, len(clip.keys)) if clip.keys[k][0] >= at - 1e-6), len(clip.keys) - 1)
    (start, one, first), (end, two, second) = clip.keys[following - 1], clip.keys[following]
    share = min(max((at - start) / (end - start), 0.0), 1.0)
    if one == two:
        return sampled(rig, names, one, first + (second - first) * share)
    return mixed(sampled(rig, names, one, first), sampled(rig, names, two, second), share)


def soles(rig) -> dict[str, Vector]:
    return {side: rig.pose.bones[f"foot_{side}"].tail.copy() for side in "LR"}


def running_poses(rig, names: list[str]) -> list[Pose]:
    """The pack's stride, shortened round its own middle, with the lower foot as low as it was."""
    frames = range(1, 20)
    stride = [sampled(rig, names, RUN, frame) for frame in frames]
    lows = []
    for frame in frames:
        pose_at(rig, RUN, frame)
        lows.append(min(foot.z for foot in soles(rig).values()))
    middle = {}
    for name in LEGS:
        turns = [pose[name][1] for pose in stride[:-1]]
        total = Vector((0, 0, 0, 0))
        for turn in turns:
            total += Vector(turn) * (1 if turn.dot(turns[0]) >= 0 else -1)
        middle[name] = Quaternion(total).normalized()
    for pose, low in zip(stride, lows):
        for name in LEGS:
            place, turn, size = pose[name]
            near = middle[name] if middle[name].dot(turn) >= 0 else -middle[name]
            pose[name] = (place, near.slerp(turn, STRIDE), size)
        wear_pose(rig, pose)
        lift = low - min(foot.z for foot in soles(rig).values())
        # The hips' own axes, which stand still but for a sway.
        into = rig.pose.bones["pelvis"].bone.matrix_local.to_3x3().inverted()
        place, turn, size = pose["pelvis"]
        pose["pelvis"] = (place + into @ Vector((0, 0, lift)), turn, size)
    return stride


def wear_pose(rig, pose: Pose) -> None:
    if rig.animation_data:
        rig.animation_data.action = None
    for name, (place, turn, size) in pose.items():
        rig.pose.bones[name].matrix_basis = Matrix.LocRotScale(place, turn, size)
    bpy.context.view_layer.update()


def running_pace(rig, stride: list[Pose]) -> float:
    """How fast the ground goes by under the foot that stands, in the pack's units a frame."""
    found = []
    for pose in stride:
        wear_pose(rig, pose)
        found.append(soles(rig))
    steps = sorted((min(one[side].z, two[side].z), two[side].y - one[side].y)
                   for one, two in zip(found, found[1:]) for side in "LR")
    standing = [move for _, move in steps[: len(steps) // 5]]
    return sum(standing) / len(standing)


def run_of(rig, unit: str, stride: list[Pose], scale: float) -> list[Pose]:
    """One stride, as long as the ground the feet cover in it takes at the unit's speed."""
    covered = running_pace(rig, stride) * (len(stride) - 1) * scale
    frames = max(1, round(covered / SPEEDS[unit] * RATE))
    slide = covered / (frames / RATE) - SPEEDS[unit]
    print(f"RUN {unit}: a stride of {covered:.2f} m in {frames} frames, feet slide {slide:+.2f} m/s")
    out = []
    for frame in range(frames + 1):
        at = frame / frames * (len(stride) - 1)
        first = min(int(at), len(stride) - 2)
        out.append(between(stride[first], stride[first + 1], at - first))
    return out


def aim_bow(own, clip: Clip, at: float, grip: Matrix) -> None:
    """The bow upright in the fist, and square to the shot, while it shoots: the pack's wrist lays it flat."""
    if clip.drawn is None:
        return
    drawing = clip.drawn[0]
    away = max(at - drawing * 0.35, 0.0) if at < drawing * 0.7 else max(drawing - at, 0.0)
    share = 1.0 - min(away / 0.2, 1.0)
    share = share * share * (3 - 2 * share)
    bpy.context.view_layer.update()
    hand = own.pose.bones["wep_pos_L"]
    found = hand.matrix.copy()
    up = Vector((-math.sin(SLANT), 0, math.cos(SLANT)))
    # The string is behind it, and it faces -Y.
    back = Vector((0, 1, 0))
    aimed = Matrix((back, up, back.cross(up))).transposed() @ grip.to_3x3().inverted()
    turn = found.to_quaternion().slerp(aimed.to_quaternion(), share)
    hand.matrix = Matrix.LocRotScale(found.translation, turn, None)
    bpy.context.view_layer.update()


def draw_string(own, clip: Clip, at: float) -> None:
    """The nock with the fingers while they have it, and its arrow; the arrow is gone when it has flown."""
    if "nock" not in own.pose.bones:
        return
    nock = own.pose.bones["nock"]
    nock.matrix_basis = Matrix()
    if clip.drawn is None or not clip.drawn[0] <= at <= clip.drawn[1]:
        nock.scale = (HIDDEN,) * 3
        return
    bpy.context.view_layer.update()
    fingers = own.pose.bones["palm_R"].tail
    rests = nock.matrix.copy()
    grip = own.pose.bones["wep_pos_L"].head
    # It was built to point from the string through the hand that holds the bow.
    before, now = grip - rests.translation, grip - fingers
    share = min((at - clip.drawn[0]) / 0.12, 1.0)
    turned = before.rotation_difference(now).to_matrix().to_4x4() @ rests.to_3x3().to_4x4()
    turned.translation = rests.translation.lerp(fingers, share)
    nock.matrix = turned


def show_tool(own, clip: Clip) -> None:
    for bone in own.pose.bones:
        if bone.name.startswith("tool_"):
            bone.matrix_basis = Matrix()
            bone.scale = (1.0 if bone.name == f"tool_{clip.tool}" else HIDDEN,) * 3


def make_clips(unit: str, rig, own, grip: Matrix, scale: float) -> dict[str, dict]:
    """Every clip of `unit`, on tracks of `own`; how long each is, and whether it goes round.

    `grip` is how a bow lies in the left hand: X to its string and Y up it."""
    names = [bone.name for bone in own.pose.bones if bone.name in rig.pose.bones]
    own.animation_data_create()
    for bone in own.pose.bones:
        bone.rotation_mode = "QUATERNION"
    made = {}
    for name, clip in CLIPS[unit].items():
        frames = round(clip.keys[-1][0] * RATE)
        poses = [pose_of(rig, names, clip, frame / RATE) for frame in range(frames + 1)]
        write(own, name, clip, poses, grip)
        made[name] = {"seconds": clip.keys[-1][0], "loop": clip.loop}
    run = run_of(rig, unit, running_poses(rig, names), scale)
    write(own, "run", Clip(()), run, grip)
    made["run"] = {"seconds": (len(run) - 1) / RATE, "loop": True}
    return dict(sorted(made.items()))


def dressed(own, clip: Clip, at: float, moment: Pose, grip: Matrix) -> Pose:
    """`moment` on the unit's own skeleton, with what it holds where the clip wants it."""
    for bone, (place, turn, _) in moment.items():
        own.pose.bones[bone].matrix_basis = Matrix.LocRotScale(place, turn, None)
    show_tool(own, clip)
    aim_bow(own, clip, at, grip)
    draw_string(own, clip, at)
    return {bone.name: bone.matrix_basis.decompose() for bone in own.pose.bones}


def write(own, name: str, clip: Clip, poses: list[Pose], grip: Matrix) -> None:
    """One clip as a track of `own`, a key a frame."""
    # Posed first and keyed after: with keys to follow, the skeleton would go by those.
    poses = [dressed(own, clip, frame / RATE, moment, grip) for frame, moment in enumerate(poses)]
    action = bpy.data.actions.new(name)
    own.animation_data.action = action
    last: dict = {}
    for frame, moment in enumerate(poses):
        for bone, (place, turn, size) in moment.items():
            pose = own.pose.bones[bone]
            # The nearer of the two that mean one turn, or the keys pass through the wrong side.
            if bone in last and last[bone].dot(turn) < 0:
                turn.negate()
            last[bone] = turn
            pose.location, pose.rotation_quaternion, pose.scale = place, turn, size
            for channel in ("location", "rotation_quaternion", "scale"):
                pose.keyframe_insert(channel, frame=frame)
    track = own.animation_data.nla_tracks.new()
    track.name = name
    track.strips.new(name, 0, action)
    track.mute = True
    own.animation_data.action = None


def fit(own, transform: Matrix, scale: float) -> None:
    """The skeleton at its size, and what its clips move by with it."""
    own.data.transform(transform)
    for track in own.animation_data.nla_tracks:
        track.mute = False
        for strip in track.strips:
            for layer in strip.action.layers:
                for part in layer.strips:
                    for bag in part.channelbags:
                        for curve in bag.fcurves:
                            if curve.data_path.endswith("location"):
                                for key in curve.keyframe_points:
                                    key.co.y *= scale


def held_directions(rig) -> dict[str, Vector]:
    """What the left hand's things need to know, in its own space: which way is down, out and to the chest."""
    pose_at(rig, GUARD, 1)
    into = rig.pose.bones["wep_pos_L"].matrix.to_3x3().inverted()
    # The face of a shield is to the enemy, and a little to its bearer's own side.
    out = {"shield_down": into @ Vector((0, 0, -1)), "shield_out": into @ Vector((0.4, -0.9, 0)).normalized()}
    pose_at(rig, DRAW, 1)
    into = rig.pose.bones["wep_pos_L"].matrix.to_3x3().inverted()
    chest = rig.pose.bones["torso"].tail - rig.pose.bones["wep_pos_L"].head
    return out | {"bow_down": into @ Vector((0, 0, -1)), "bow_back": (into @ chest).normalized()}
