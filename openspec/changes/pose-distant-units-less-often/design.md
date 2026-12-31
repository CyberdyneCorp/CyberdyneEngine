## Ahead, and not behind

A blend between the last two poses is late by an interval: a soldier's feet would lag his place by four ticks and slide. So the
next pose is worked out for the tick in which it is due, from a copy of the state the animation is in, with its clocks run
forward. The parameters are those of now: a soldier who is told to stop in between goes on with the old step for the rest of the
interval, 67 ms at most at 35 pixels, and is right in the next.

## How often

Between two poses a joint goes straight where it should swing. The thresholds are where that is under half a pixel for a walk,
measured on the locomotion fixture: 0.0076 m off at 60 pixels and every second tick, 0.0151 m at 25 pixels and every fourth. A
unit that stands at a threshold keeps the rate it has until it is a seventh smaller.

## What is deferred

The clocks, the transitions, root motion and events of every character still advance in every tick. Only the pose of the skeleton
is put off. `settle` works out the one that was put off for whoever asks, from the state of that tick; it is called before a
request changes the state, so the answer does not depend on what the camera sees.

Only the pose of a character that is evaluated in every tick can be put off. At a tier with a rate of its own (30 or 12 a second,
or never) the pose of a tick is that of an earlier one, whose state is gone when somebody asks. Such a character is posed at its
own rate and drawn so, however small it is: a game that asked for that has said what it wants to pay. One whose tier changes is
settled at the tier it had first.

## Who is in the picture

Everybody who is shown and not hidden by the fog of war. The way the camera looks is not asked. A soldier behind it may throw a
shadow into the picture, and one that a quick turn brings in would be seen in a mix of poses that is meant for a small figure. In a
battle seen from above that is few of them.

## Pops

- One that comes near is mixed from the pose it was drawn in towards its exact one over six ticks.
- One that goes away begins at its exact pose.
- A camera that went more than four metres since the last picture shows another one, and nobody remembers the pose of a soldier
  who was somewhere else in it. The near ones are exact at once.

## The rest of the requirement

`AnimationLod` has tiers with fewer bones and with poses shared by a crowd. A soldier has nineteen joints, and what is left of
the cost is not the number of them. The skinning on the device is still done for each character in each frame.
