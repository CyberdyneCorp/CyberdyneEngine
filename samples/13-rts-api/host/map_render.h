// SPDX-License-Identifier: MIT
#ifndef CY_SAMPLE_RTS_API_MAP_RENDER_H
#define CY_SAMPLE_RTS_API_MAP_RENDER_H
// map_render.h — the RTS session drawn on the RTS test map (content/rts/frontier.cymap).
//
//   cy_sample_rts-api --render <dir> --map <frontier.cypak>
//
// The same scripted session render.h draws over boxes, drawn instead on a map that looks like a
// game: the cooked package (map/map_load.h) loaded through the asset system — the terrain with its
// painted layers, the lake, the forest the engine's foliage placement grew, the buildings and the
// resources — and the game's units as the skinned worker, animated. Everything is the engine's
// own frame: `FrameAssembly` and `FrameRecorder` with the standard material and its texture
// table, the sun's shadow map with the percentage-closer soft filter, ambient occlusion
// (`occlusion::AmbientOcclusionPass`), the device GI over the level's `IlluminationSystem` the
// Swift game tunes (`gi_gpu::GpuGiFrame`), blue's fog of war (`fog_of_war::FogOfWarPass`), the
// skinning pass (`skinning::SkinnedScene`) and the HUD the game built (`ui::render::UiRenderer`).
//
// WHAT MOVES, AND FROM WHERE:
//
//   the workers        the host's units, posed by the engine's animation system the game drives
//                      (ABI 1.7): the matrices it published, uploaded as they are
//   the company        the lockstep session's sixteen units (ABI 1.8), on their field north of the
//                      level, walking or standing as the session says, the rig's clips sampled
//                      here; the first group is blue's, the second another side's, drawn only where
//                      blue's fog of war shows it
//   the battle         with `--battle` (ABI 1.16), the session's armed units in place of the
//                      company — striking, walking, falling and lying where they fell — red's two
//                      buildings darkening as they are damaged and sunk once they fall, the effects
//                      the game plays as particles and its blasts' lights; and on the HUD a
//                      topographic minimap of the whole map (cy::rendering-minimap)
//   the camp           two raiders and the watchtower, drawn by blue's sight (ABI 1.10)
//   the crate          where its body is
//
// THE MAP DOES NOT TOUCH THE GAME'S RULES. The level is the map's flat square at the origin and the
// game's rules run there as before; the map adds the GI's boxes for its buildings and the ground
// the fog of war's grid covers (`map::map_bounds`, fog_grid.h), so every surface drawn has a cell
// and ground blue never saw is black. `smoke.rts_api_map` holds the gameplay half of the report to
// the headless run on the same map, and every fog decision to the run without `--map`.
//
// What it prints: one line with the frame's wall time over the timed frames (from the start of the
// frame's recording to its readback, the device's work included), the worst frame, the GI's and
// the fog's device time, what the frame drew, and the map's load. It writes stills at the frames
// render.h does (`rts-map-<frame>.png`), and every frame to `--video <dir>` when asked.

#include <cy/core/base/expected.h>
#include <cy/core/base/types.h>
#include <cy/core/math/vec.h>
#include <cy/core/memory/allocator.h>
#include <cy/rendering/layered_ground/layered_ground.h>

#include <memory>
#include <string>
#include <vector>

#include "illumination.h"

namespace cy::rhi {
class Device;
}

namespace sample::rts {

using cy::rendering::layered::GroundTier;

class RtsHost;
struct PresentTarget;

namespace map {
struct MapContent;
}

/// Where the frame looks from.
enum class MapView : cy::u8 {
    /// The game's own camera: what the player sees.
    Game = 0,
    /// A slow orbit over the map that keeps the level, the company and the village in frame: the
    /// video's camera. The game's camera still runs the game.
    Overview,
    /// A still camera at `eye`, looking at `target`: how the ground is photographed close by.
    Fixed,
};

struct MapRenderOptions {
    /// Where the stills are written.
    std::string directory;
    /// Every `video_every`th frame, as `frame-<n>.png`, for a video. Empty writes none.
    std::string video_directory;
    cy::u32 video_every = 1;
    /// Online (`--host`, `--join`): video frames numbered from the frame the match's first tick
    /// ran on, rather than from the first frame — so two machines' videos of one match line up
    /// frame for frame, however long each waited in the lobby. A pause is filmed as it is.
    bool video_from_match = false;
    cy::u32 width = 1920;
    cy::u32 height = 1080;
    MapView view = MapView::Game;
    /// `MapView::Fixed`'s camera, world metres.
    cy::Vec3 eye{0.0F, 0.0F, 0.0F};
    cy::Vec3 target{0.0F, 0.0F, -1.0F};
    /// The frame's features. Each off is that feature's control.
    bool gi = true;
    bool fog = true;
    bool hud = true;
    bool ambient_occlusion = true;
    bool shadows = true;
    /// How the ground is shaded (`--ground`). The report's `ground` is the tier it was drawn at,
    /// which is `Baked` where the device cannot draw the one asked for.
    GroundTier ground = GroundTier::High;
    /// The cooked trees and bushes (samples/plants). Empty draws the map kit's stylised ones.
    std::string plants;
    /// Draw the plants from decoded images, as on a device that samples no blocks.
    bool uncompressed_plants = false;
    /// Draw the layers' textures as a device without BC5 and BC7 does: decoded, at half the edge.
    bool uncompressed_ground = false;
    /// The graphics API's validation layer, which every other run of this sample keeps on. Off is
    /// for measuring what the frame costs, which the layer's own checks would be part of.
    bool validation = true;
    /// `--play`: the units the game marks (`World.highlight`) outlined by the engine's selection
    /// outlines (`cy::rendering-selection`), and no stills — a person's session has no frame
    /// numbers worth a picture.
    bool outlines = false;
    bool stills = true;
    /// The battle's minimap re-made with `UiRenderer::upload_atlas` every time it is composed — a
    /// new page each sixth frame — rather than staged into the page it has with `stage_atlas`. The
    /// control for `fix-ui-atlas-upload-frame`: the path that once lost the device.
    bool minimap_upload = false;
};

/// One frame's costs: what `--frame-log` writes a line of. The processor's halves — the frame's
/// recording and submission — and the device's, as the wall clock after the submission and the
/// device's own timestamps for the GI and the fog.
struct MapFrameSample {
    /// A frame the averages count: past the warm-up, and neither a still nor a video frame.
    bool timed = false;
    /// The renderer's whole frame, presenting excluded: the wait for the frame before (what the
    /// host's frame did not cover of the device's time), then this one prepared — figures, fog,
    /// HUD — assembled into the frame's graph and uploaded, recorded and submitted.
    cy::f64 frame_ms = 0.0;
    cy::f64 prepare_ms = 0.0;
    cy::f64 assemble_ms = 0.0;
    cy::f64 record_ms = 0.0;
    cy::f64 device_wait_ms = 0.0;
    cy::f64 gi_device_ms = 0.0;
    cy::f64 fog_device_ms = 0.0;
    cy::f64 opaque_device_ms = 0.0;
    cy::f64 shadow_device_ms = 0.0;
    cy::f64 depth_device_ms = 0.0;
    cy::u32 draws = 0;
    cy::u32 skinned_draws = 0;
};

/// The frame's numbers, over the timed frames.
struct MapRenderReport {
    /// The last frame's, whether or not it was timed.
    MapFrameSample last;
    cy::u64 frames = 0;
    cy::u64 timed = 0;
    cy::f64 frame_ms = 0.0;
    cy::f64 worst_ms = 0.0;
    cy::f64 game_ms = 0.0;
    /// The frame's two halves: recording and submitting its command buffers on the processor, and
    /// waiting for the device to finish them — the device's own time, as near as a wall clock
    /// that starts at the submission can say.
    cy::f64 record_ms = 0.0;
    cy::f64 device_wait_ms = 0.0;
    cy::f64 gi_device_ms = 0.0;
    cy::f64 fog_device_ms = 0.0;
    cy::f64 opaque_device_ms = 0.0;
    cy::f64 shadow_device_ms = 0.0;
    cy::f64 depth_device_ms = 0.0;
    cy::u32 draws = 0;
    cy::u32 skinned_draws = 0;
    cy::u32 instances = 0;
    cy::u32 triangles = 0;
    cy::u32 plants = 0;
    /// Those drawn as samples/plants' trees and bushes, each an instance.
    cy::u32 grown = 0;
    cy::u32 stills = 0;
    GroundTier ground = GroundTier::Baked;
    /// The layers' textures were sampled as the cooked blocks, and the device memory all their
    /// levels took.
    bool ground_blocks = false;
    cy::u64 ground_bytes = 0;
    /// The same of the plants' images.
    bool plant_blocks = false;
    cy::u64 plant_bytes = 0;
    cy::u32 validation_errors = 0;
    /// On the last frame: figures of another side drawn because blue sees them, and withheld
    /// because it does not (the camp's raiders and the company's second group).
    cy::u32 enemies_shown = 0;
    cy::u32 enemies_hidden = 0;
    /// ABI 1.16's battle: the most particles and lights a frame drew, and the topographic minimap
    /// — its bake, and the compositions the HUD showed, their average cost.
    cy::u32 particles_peak = 0;
    cy::u32 lights_peak = 0;
    cy::f64 minimap_bake_ms = 0.0;
    cy::f64 minimap_ms = 0.0;
    cy::u64 minimap_composed = 0;
    /// `--play`: units outlined on the last frame, and frames presented to a window.
    cy::u32 outlined = 0;
    cy::u64 presented = 0;
    /// Waiting for the window's image, drawing the frame onto it and presenting it, over the
    /// timed frames: not part of `frame_ms`.
    cy::f64 present_ms = 0.0;
};

/// The map's buildings and resources as the level's GI holds them (`HostOptions::extra_gi_boxes`):
/// a box round each, coloured by its main part's material. The barracks and the beacon are the
/// level's own boxes already, and are left out.
[[nodiscard]] std::vector<FieldBox> map_gi_boxes(const map::MapContent& content);

class MapRenderer {
public:
    explicit MapRenderer(cy::Allocator& allocator) noexcept;
    ~MapRenderer();

    /// Frames submitted and not waited for: the host builds one while the device draws the other.
    static constexpr cy::u32 kFramesInFlight = 2;

    MapRenderer(const MapRenderer&) = delete;
    MapRenderer& operator=(const MapRenderer&) = delete;

    /// A Vulkan device, the map's geometry, materials and textures made resident, and the frame's
    /// stages over `host`. Unavailable, naming it, where the machine has no device. `content` is
    /// the map as the loader read it; it is copied to the device and not kept.
    [[nodiscard]] cy::Status start(RtsHost& host, const map::MapContent& content,
                                   const MapRenderOptions& options) noexcept;
    /// Draw the frame `host` just ran; with `present`, onto that swapchain image too, letterboxed
    /// (present_pass.h), waiting for its acquire and signalling its presentation.
    [[nodiscard]] cy::Status frame(RtsHost& host, const PresentTarget* present = nullptr) noexcept;
    /// Wait for the frame BEFORE the last one `frame` submitted; the last may still be drawing.
    /// `frame` waits for neither when it returns. The host's GI update waits here (`start` sets it
    /// as the `RtsHost::set_device_fence`), and so does a window, before it reuses the acquire
    /// semaphore that frame waited on.
    [[nodiscard]] cy::Status settle_oldest() noexcept;
    /// The device the frame is drawn on: what a window's swapchain is made with.
    [[nodiscard]] cy::rhi::Device* device() const noexcept;
    [[nodiscard]] const MapRenderReport& report() const noexcept;
    /// The report line.
    void print_report() const noexcept;

private:
    struct State;
    cy::Allocator* allocator_;
    std::unique_ptr<State> state_;
};

}  // namespace sample::rts

#endif  // CY_SAMPLE_RTS_API_MAP_RENDER_H
