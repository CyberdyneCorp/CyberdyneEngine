## 1. Reflection composition

- [x] Carry the existing frame sky gradient in scene-linear radiance and blend only in the opt-in material.
- [x] Preserve resolved nearby planar reflections and fall back at low-confidence screen edges.

## 2. Evidence

- [x] Compare identical Metal takes with the directional fallback on and off.
- [x] Validate packed parameters, reproducible embedded headers and Vulkan SPIR-V.
- [ ] Exercise native Vulkan runtime and timestamp the ocean pass on representative GPUs.
