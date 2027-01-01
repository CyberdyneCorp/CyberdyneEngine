## Who was where

`InstanceHistory` compared the identity in a slot with the one that was in the slot a frame ago, and gave up when they
differed. The host's list is in the order of the world, so one soldier less moves every one after him by a slot. It now looks
the identity up among last frame's when the slot does not match. The table for that is made in the first frame that needs
it, so a frame in which nobody came or went costs what it did.

A frame that gives no identities goes by the slot, as before.

## Put there, or moved there

An instance keeps its identity when a game teleports it. Four metres in a frame is 240 metres a second, more than anything a
camera follows, and less than any distance worth teleporting. Beyond it the instance has the camera's motion alone.

## The last pose

The skinning scene has two halves, this frame's vertices and the last one's. It is made again when more characters arrive than
fit, and the other half is empty then. `SkinnedScene::set_previous_pose` names the matrices of the last pose for one frame;
the scene skins those into the other half first. The host keeps last frame's matrices for that. It costs a second dispatch
for each character in that one frame.

## A fast turn

`FrameHistory` drops the picture's history when the camera turns by more than half a degree in a frame: that is about what the
history shows, and has nothing to do with where things were. The instances' rows were dropped with it. They are kept now for
that one cause. A cut, another camera and a change of size drop them still.

## Smoke

A sprite writes neither depth nor motion, because what is behind it is seen too and a pixel has one vector. So the resolve is
told how much of the pixel is not the surface behind: sprites add what they cover to the target's alpha, and the resolve
weighs the history by what is left of it. Opaque surfaces leave alpha at one or less, and nothing else reads what is over one.

Alternatives:
- A target of its own for the mask, as the upscaler makes from a copy of the opaque picture: a copy of the whole picture in
  every frame, for a frame that has nowhere to keep it.
- Motion vectors of the sprites over those of the surface: right for the middle of a thick puff, and a smear of the ground
  through a thin one.

The motion blur takes the vector of the surface behind the smoke, as before. Smoke that drifts over still ground is not
blurred, and smoke in front of a runner is blurred with him. It would need a second vector for each pixel.

## Not in the engine

`vfx::publish_mesh_instances` writes rows for mesh particles that no frame draws: a mesh particle can not smear as it is never
seen. Arrows of a game are not particles. They are nodes' models drawn once more (`FlownNode`), with an identity each, and
have motion vectors like any other instance.
