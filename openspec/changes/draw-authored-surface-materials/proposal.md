# Proposal

## Why

The Linux viewport draws one kind of material graph: a constant colour into a diffuse closure. Any other
graph — a shine, a glow, an image, a product of two values, a vertex that moves — stops the whole viewport,
because the runtime refuses the world that uses it. Only the Mac viewport compiles a graph, and only for
its vertices. An author on Linux cannot see the material they are making.

## What changes

- **Every opaque surface graph is compiled and drawn** in the scene, on Linux: diffuse, specular with
  roughness, metal, emission, images, per-object overrides, tint and vertex movement, lit by the frame's
  own lighting and throwing the shadow of the shape it is drawn with.
- **One compile per distinct graph.** Objects share the program and keep their own parameters. An edit
  compiles beside the frame, which keeps the last look until the new one is ready.
- **A material that cannot be drawn costs its own object.** The object is drawn in an unlit-looking magenta
  and the runtime names the object, the material and the reason. The rest of the world is drawn.
- **Cut-out and see-through graphs are refused by name.** So is a graph that transmits light, and one that
  reads an environment field other than wind.
- **Lowering takes a graph's nodes in dependency order.** A node added after the one it feeds, which is
  what editing a graph does, was refused.

## Impact

- Specs: `editor-viewport-and-gizmos`, `material-compiler`.
- No new dependency: development builds already carry Slang. A build without it draws a graph of one
  constant colour, and reports every other by name.
- `samples/17-authored-world` compiles the same frame. A game still refuses to start with a material it
  cannot draw. Packaging graph materials is a separate change.
