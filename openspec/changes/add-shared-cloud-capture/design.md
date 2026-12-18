## Reference and shipping paths

Keep the default device dome as a control. The opt-in capture samples `compose_sky()` using the
same `CloudField`, world time and wind as the shadow producer, from the actual capture eye.
The renderer uploads those colours and must not run the stand-in cloud dispatch afterward. Terrain,
foam and ground shadows still take the same path. The reference is CPU work at dome directions,
interpolated by the rasterizer, so it is deliberately outside the real-time frame-budget gate.

## Unreal Engine 5 comparison

Compare the [Epic Volumetric Cloud component](https://dev.epicgames.com/documentation/en-us/unreal-engine/volumetric-cloud-component-in-unreal-engine)
with original content in both engines; use it as a visual reference, not as code or asset input.
Lock output resolution, FOV, camera path, solar angles and as closely as possible cloud coverage.
Save captures at noon and low sun, plus a moving-camera and a fixed-camera windy sequence.
Assess distinct cumulus silhouettes, internal light and self-shadowing, continuity at the horizon,
and the relationship between wind-driven cloud motion and ground shadows. Review the images and
motion side by side; a passing smoke test is not a visual sign-off.

[Cloudscape](https://github.com/Fishypants/cloudscape/tree/3bd765e12016e016c66c17efe46278ca639da3a3)
is a permissively licensed external technique reference for volume integration and temporal
upsampling, not a dependency or a drop-in shader. It uses WebGL/GLSL and kilometres; CyberSky
uses metres and extinction per metre. No external source is included in this change.

For the shipping path, port density/erosion, per-layer wind and lighting to a bounded per-pixel
GPU march over the same weather/layer inputs, then add half-resolution temporal reconstruction
with weather invalidation and camera/wind motion. GPU/CPU density and transmittance probes,
pass timing and A/B captures are separate checks. Propose 1080p/60 for the test scene on a
named desktop device and log p95 cloud-pass and frame times; record Metal and Vulkan separately
instead of extending a result from one API to the other. Freeze the performance budget and image
acceptance before moving the preview to the default path.
