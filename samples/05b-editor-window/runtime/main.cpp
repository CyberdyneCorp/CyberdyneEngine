// `cy_editor_window_runtime` — the ENGINE, on the far end of the editor's viewport. M7 task 5b.1.
//
// ================================================================================================
// WHAT THIS REPLACES, AND WHY IT IS THE MILESTONE'S MOST VISIBLE OUTCOME
// ================================================================================================
//
// Six milestones of editor work produced a viewport that had never shown anything the engine drew.
// The thing on the far end of the transport was `cy-viewport-publisher` — a Vulkan fixture in the
// editor's own Cargo workspace that clears an image to a colour and moves a white bar — because M6
// shipped only the CONTROL half of the engine's side: `src/servers/render/viewport_transport.h`
// carries frame identity, view state and cost, and its own header says there is no device and no
// swapchain there.
//
// This program is the other half. It renders a real scene through the engine's render graph on a
// real device, publishes the frames over the transport the editor already speaks, and answers the
// editor's gizmo intents with the geometry it drew. The editor did not change to accept it; if it
// had, the wire would have been re-negotiated rather than implemented.
//
// ================================================================================================
// THE FOUR PIECES, AND WHOSE THEY ARE
// ================================================================================================
//
//   cy::sample-first-light      the scene and the renderer. M3's artefact, as a library — a lit,
//                               shadowed, textured, camera-relative frame through the render graph.
//                               Reused rather than reimplemented: a second renderer written for
//                               this artefact would drift from the one the golden images
//                               photograph.
//   cy::backends-viewport       the pixel half of the transport: exported dma-buf images, timeline
//                               semaphores, the shared announcement page, the socket.
//   cy::servers-render          `build_gizmo_layout` — where the handles are, in this frame's
//                               pixels, at a constant screen size.
//   cy::runtime-editor-bridge   the control socket the editor's `--host` connects to.
//   cy::gameplay-play           M8.a's play session: the authored world becomes an ECS world with
//                               bodies, steps in the `Physics` stage, and is restored EXACTLY when
//                               play ends. This program is what presses it.
//
// This file is the loop that joins them, and it holds the one thing none of them can: which of the
// scene's objects the editor's selection means. `session.h` says why that association exists and
// what it is a stand-in for.
//
// ================================================================================================
// USAGE
// ================================================================================================
//
//   cy_editor_window_runtime [--socket PATH] [--host PATH] [--project DIR] [--world PATH]
//                            [--physics jolt|reference]
//                            [--width W] [--height H]
//                            [--buffers N] [--seconds S] [--frames N] [--rate HZ]
//                            [--adapter SUBSTRING] [--orbit TURNS-PER-SECOND]
//                            [--layout PATH] [--no-validation]
//
// `--layout` writes the gizmo layout this runtime published, as one line of JSON, every time the
// published geometry changes (`layout_file.h` says why not every time). It is how `window.py` aims
// a drag at a HANDLE rather than at a coordinate — M7 task 5b.4, whose defect was that M6's
// artefact dragged from a hard-coded (47 %, 38 %) hoping a handle was there.

#include <cy/backends/rhi/backend.h>
#include <cy/backends/rhi/device.h>
#include <cy/backends/rhi/null/null_device.h>
#if defined(__APPLE__)
#    include <cy/backends/rhi-metal/backend.h>
#else
#    include <cy/backends/rhi/vulkan/vulkan_backend.h>
#endif
#include <cy/backends/viewport/publisher.h>
#include <cy/core/math/quat.h>
#include <cy/core/memory/system_allocator.h>
#include <cy/core/reflect/registry.h>
#include <cy/gameplay/play/session.h>
#include <cy/servers/physics/reference/server.h>
#if defined(CY_PHYSICS)
#    include <cy/backends/physics/jolt/server.h>
#endif
#include <cy/editor/composite_service.h>
#include <cy/editor/foliage_service.h>
#include <cy/editor/illumination_service.h>
#include <cy/editor/material_service.h>
#include <cy/editor/navigation_service.h>
#include <cy/editor/terrain_service.h>
#if defined(CY_EDITOR_HAS_UI_LAYOUT)
#    include <cy/editor/ui_layout_service.h>
#endif
#include <cy/game_backend/illumination_backend.h>
#include <cy/rendering/gi/debug_views.h>
#include <cy/runtime/editor_bridge/bridge.h>
#include <cy/servers/render/gizmo.h>
#include <cy/servers/render/picking.h>
#include <cy/servers/render/viewport_transport.h>
#include <cy/terrain/detail.h>
#include <cy_reflect_generated_scene.h>

#include "../../plants/plant_trunks.h"
#include "../../play/pipeline_store.h"
#include "actor_marks.h"
#include "authored_frame.h"
#include "layout_file.h"
#include "material_runtime.h"
#include "nav_overlay.h"
#include "nav_runtime.h"
#include "overlay.h"
#include "physics_overlay.h"
#include "pick_wire.h"
#include "played_picture.h"
#if defined(CY_EDITOR_WINDOW_HAS_VFX)
#    include "scene_vfx_runtime.h"
#endif
#include "driven_camera.h"
#include "gi_runtime.h"
#include "graph_runtime.h"
#include "service_queue.h"
#if defined(CY_EDITOR_HAS_ANIMATION)
#    include <cy/editor/animation_preview.h>
#    include <cy/editor/animation_rig.h>

#    include "animation_assets.h"
#    include "play_animation.h"
#endif
#include "scene_audio.h"
#include "script_runtime.h"
#include "selection_overlay.h"
#if defined(CY_EDITOR_WINDOW_HAS_INTERFACE)
#    include "viewport_interface.h"
#endif
#include "water_bodies.h"
#include "world_view.h"

#include "renderer.h"
#include "scene.h"

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include <deque>
#include <filesystem>
#include <optional>
#include <string>
#include <vector>

#include <csignal>

namespace {

using namespace cy;
using namespace cy::sample::editor_window;
namespace first_light = cy::sample::first_light;
namespace effects = cy::sample::effects;

constexpr const char* kTag = "editor-window-runtime";

volatile std::sig_atomic_t g_stop = 0;

extern "C" void on_signal(int) {
    g_stop = 1;
}

struct Options {
    const char* socket = "/tmp/cy-viewport.sock";
    const char* host = "";
    /// The project directory the world lives in, and the path the EDITOR names the world by.
    /// Separate on purpose: see `WorldView::open`.
    const char* project = "";
    const char* world = "";
    const char* adapter = "";
    const char* layout_path = "";
    /// Which solver a play session simulates in. `jolt` where this build has it — the reference
    /// backend integrates motion and resolves no contacts, so a sphere would fall through the
    /// floor and the artefact would photograph it doing so.
    const char* physics = "";
    /// `device`, `simulated` or `off`: scene_audio.h.
    const char* audio = "device";
    u32 width = 1280;
    u32 height = 720;
    u32 buffers = 4;
    f64 seconds = 180.0;
    u64 frames = 0;
    f64 rate = 60.0;
    f64 orbit = 0.008;
    bool validation = true;
};

[[nodiscard]] std::filesystem::path cache_directory() {
    if (const char* named = std::getenv("XDG_CACHE_HOME"); named != nullptr && *named != '\0') {
        return named;
    }
    const char* home = std::getenv("HOME");
    if (home == nullptr || *home == '\0') {
        return {};
    }
#if defined(__APPLE__)
    return std::filesystem::path(home) / "Library" / "Caches";
#else
    return std::filesystem::path(home) / ".cache";
#endif
}

/// `CY_EDITOR_PIPELINE_CACHE` when it is set, else a file in the user's cache directory. Empty when
/// there is no such directory, and then nothing is kept.
[[nodiscard]] std::string pipeline_store_path() {
    if (const char* named = std::getenv("CY_EDITOR_PIPELINE_CACHE"); named != nullptr) {
        return named;
    }
    const std::filesystem::path directory = cache_directory();
    return directory.empty() ? std::string{}
                             : (directory / "cyberdyne-engine" / "viewport-pipelines.bin").string();
}

struct DeviceOwner {
    Allocator& allocator;
    rhi::Device* device;
    ~DeviceOwner() { rhi::destroy_device(allocator, device); }
};

[[nodiscard]] const char* value_of(int argc, char** argv, const char* key,
                                   const char* fallback) noexcept {
    for (int index = 1; index + 1 < argc; ++index) {
        if (std::strcmp(argv[index], key) == 0) {
            return argv[index + 1];
        }
    }
    return fallback;
}

[[nodiscard]] f64 number_of(int argc, char** argv, const char* key, f64 fallback) noexcept {
    const char* text = value_of(argc, argv, key, nullptr);
    return (text != nullptr) ? std::strtod(text, nullptr) : fallback;
}

[[nodiscard]] bool flag(int argc, char** argv, const char* key) noexcept {
    for (int index = 1; index < argc; ++index) {
        if (std::strcmp(argv[index], key) == 0) {
            return true;
        }
    }
    return false;
}

[[nodiscard]] Options parse(int argc, char** argv) noexcept {
    Options options;
    options.socket = value_of(argc, argv, "--socket", options.socket);
    options.host = value_of(argc, argv, "--host", options.host);
    options.project = value_of(argc, argv, "--project", options.project);
    options.world = value_of(argc, argv, "--world", options.world);
    options.adapter = value_of(argc, argv, "--adapter", options.adapter);
    options.layout_path = value_of(argc, argv, "--layout", options.layout_path);
    options.physics = value_of(argc, argv, "--physics", options.physics);
    options.audio = value_of(argc, argv, "--audio", options.audio);
    options.width = static_cast<u32>(number_of(argc, argv, "--width", options.width));
    options.height = static_cast<u32>(number_of(argc, argv, "--height", options.height));
    options.buffers = static_cast<u32>(number_of(argc, argv, "--buffers", options.buffers));
    options.seconds = number_of(argc, argv, "--seconds", options.seconds);
    options.frames = static_cast<u64>(number_of(argc, argv, "--frames", 0.0));
    options.rate = number_of(argc, argv, "--rate", options.rate);
    options.orbit = number_of(argc, argv, "--orbit", options.orbit);
    options.validation = !flag(argc, argv, "--no-validation");
    return options;
}

[[nodiscard]] u64 monotonic_nanos() noexcept {
    timespec now{};
    (void)::clock_gettime(CLOCK_MONOTONIC, &now);
    return (static_cast<u64>(now.tv_sec) * 1'000'000'000ULL) + static_cast<u64>(now.tv_nsec);
}

void report(const char* what, const Error& error) noexcept {
    std::fprintf(stderr, "%s: %s failed: %s\n", kTag, what, error.message);
}

/// The engine `View` that describes the frame the renderer just drew.
///
/// CAMERA-RELATIVE, exactly as the renderer is: the camera sits at the origin of the space its own
/// positions are relative to, so the view matrix is a rotation with no translation in it. That is
/// what makes `cy::render::project_to_pixel` and `first_light::view_projection` agree — they are
/// the same two matrices, built from the same three numbers, and a gizmo placed by one and drawn by
/// the other would otherwise be off by whatever the two disagreed about.
[[nodiscard]] render::View view_of(const first_light::Camera& camera, u32 width,
                                   u32 height) noexcept {
    render::View view;
    view.desc.purpose = render::ViewPurpose::EditorViewport;
    view.desc.viewport = render::ViewportRect{0, 0, width, height};
    view.desc.projection.kind = render::ProjectionKind::Perspective;
    view.desc.projection.fov_y_radians = camera.fov_y_radians;
    view.desc.projection.near_plane = camera.near_plane;
    view.desc.projection.far_plane = 0.0F;  // infinite, which is what the renderer builds

    // The camera looks down its own −Z, so the basis is (right, up, −forward).
    const Vec3 forward = normalize(camera.forward);
    const Vec3 right = normalize(cross(forward, camera.up));
    const Vec3 up = cross(right, forward);
    view.desc.camera.rotation = Quat::from_basis(right, up, -forward);
    view.desc.camera.translation = Vec3{0.0F, 0.0F, 0.0F};
    view.refresh();
    return view;
}

/// The rotation a camera's forward and up describe. The inverse of `Camera::forward`/`up`.
[[nodiscard]] Quat rotation_of(const first_light::Camera& camera) noexcept {
    const Vec3 forward = normalize(camera.forward);
    const Vec3 right = normalize(cross(forward, camera.up));
    const Vec3 up = cross(right, forward);
    return Quat::from_basis(right, up, -forward);
}

/// The phase of the scene's own orbit the runtime offers the editor as an opening view.
///
/// A quarter turn in: the pillar is off centre, the ring of boxes reads as a ring, and the sun is
/// behind the camera's shoulder — which is the framing `render.golden` photographs and therefore
/// the one a reader of this project has already seen.
constexpr f32 kFramingPhase = 0.12F;

/// One object's position, relative to the camera. The space everything on this side works in.
[[nodiscard]] Vec3 relative_position(const first_light::Object& object,
                                     const first_light::Camera& camera) noexcept {
    return Vec3{static_cast<f32>(object.world_position[0] - camera.position[0]),
                static_cast<f32>(object.world_position[1] - camera.position[1]),
                static_cast<f32>(object.world_position[2] - camera.position[2])};
}

/// Everything the loop needs, gathered so the frame function is readable.
struct PickFrame {
    u64 identity = 0;
    render::View view;
    first_light::Camera camera{};
    bool editor_view = false;
    std::vector<render::GpuInstance> instances;
    std::vector<render::DrawItem> draws;
    std::vector<LightMarker> lights;
    std::vector<CameraMarker> cameras;
    std::vector<editor::EmitterMarker> emitters;
    std::vector<effects::AuthoredDecal> decals;
};

class HostedMaterialPreview final : public editor::MaterialAuthoringRuntime {
public:
    HostedMaterialPreview(AuthoredFrame* frame, MetalMaterialRuntime* mesh) noexcept
        : frame_(frame), mesh_(mesh) {}

    [[nodiscard]] Status preview(std::string_view reference,
                                 std::string_view canonical_graph) noexcept override {
        if (frame_ != nullptr) {
            return frame_->preview(reference, canonical_graph);
        }
#if defined(CY_EDITOR_MATERIAL_RUNTIME) && CY_EDITOR_MATERIAL_RUNTIME
        if (mesh_ != nullptr) {
            return mesh_->preview_graph(canonical_graph);
        }
#endif
        return fail(ErrorCode::Unavailable, "the material preview renderer is unavailable");
    }

private:
    AuthoredFrame* frame_;
    [[maybe_unused]] MetalMaterialRuntime* mesh_;
};

/// What a game played here draws over the picture of its world.
class GameOverlays {
public:
    explicit GameOverlays(Allocator& allocator) noexcept
        : selection_(allocator),
          played_(allocator)
#if defined(CY_EDITOR_WINDOW_HAS_INTERFACE)
          ,
          interface_(allocator)
#endif
    {
    }

    [[nodiscard]] Status add_to(AuthoredFrame& frame) noexcept {
        frame_ = &frame;
        Status added = frame.add_overlay(selection_);
        added = added ? played_.add_to(frame) : added;
#if defined(CY_EDITOR_WINDOW_HAS_INTERFACE)
        return added ? frame.add_overlay(interface_) : added;
#else
        return added;
#endif
    }
    void lend(ScriptRuntime& scripts) noexcept {
#if defined(CY_EDITOR_WINDOW_HAS_INTERFACE)
        scripts.bind_interface(&interface_);
#else
        (void)scripts;
#endif
    }
    /// The game's marks now, and its interface when the picture is the game's.
    [[nodiscard]] Status show(game_backend::AuthoredPlay& game, bool game_view) noexcept {
#if defined(CY_EDITOR_WINDOW_HAS_INTERFACE)
        interface_.show(game_view);
#else
        (void)game_view;
#endif
        if (frame_ != nullptr) {
            played_.show(game, *frame_, game_view);
        }
        return game.gather_marks(selection_.marks());
    }

private:
    SelectionOverlay selection_;
    PlayedPicture played_;
    AuthoredFrame* frame_ = nullptr;
#if defined(CY_EDITOR_WINDOW_HAS_INTERFACE)
    ViewportInterface interface_;
#endif
};

struct Host {
    Options options;
    AuthoredFrame* authored_frame = nullptr;
    /// Those last reported.
    std::vector<MaterialProblem> material_problems;
    /// How many of the frame's unshadowed spots have been named.
    usize unshadowed_spots_named = 0;
#if defined(CY_EDITOR_WINDOW_HAS_VFX)
    SceneVfxRuntime* scene_vfx = nullptr;
#endif
    first_light::Scene* scene = nullptr;
    first_light::Renderer* renderer = nullptr;
#if defined(CY_EDITOR_MATERIAL_RUNTIME) && CY_EDITOR_MATERIAL_RUNTIME
    MetalMaterialRuntime* material_runtime = nullptr;
#endif
    viewport::Publisher* publisher = nullptr;
    /// M6'S CONTROL HALF, JOINED TO M7'S PIXEL HALF. `cy::render::ViewportTransport` records the
    /// frame's identity, the view state it was rendered with, and what it cost; its own header says
    /// the bytes "are the business of the module that owns a device", and until this artefact
    /// nothing owned one, so it was reachable from its tests and from nothing else.
    ///
    /// It is published to with the SAME frame identity the dma-buf ring announces, so the pacing it
    /// reports is about the frames the editor actually received rather than about a second count.
    render::ViewportTransport transport{render::ViewportTransportKind::SharedTexture};
    runtime::EditorBridge* bridge = nullptr;
    /// ONE BINDING, SEVERAL SERVICES (issue #28). Every editor request goes to `editor_service`, a
    /// `CompositeEditorService` routing `material.`, `vfx.` and `preview.` to MaterialService and
    /// `navigation.` to NavigationService. The two child sessions are kept for the children's own
    /// accessors: the VFX preview world, and the navigation meshes and overlay flags the frame
    /// draws.
    abi::EditorServiceBackend* editor_service = nullptr;
    CyServiceSession service_session = nullptr;
    /// Editor requests the service was too busy to take yet, submitted as it frees up.
    PendingServiceRequests service_queue;
    editor::MaterialService* material_service = nullptr;
    CyServiceSession material_session = nullptr;
    CyServiceSession navigation_session = nullptr;
    /// The navigation seam over the open world, and the runtime's own navigation requests.
    AuthoredNavigationSource* nav_source = nullptr;
    NavigationDriver* nav_driver = nullptr;
    std::vector<NavOverlayWorld> nav_overlays;
    /// The GI seam over the open world (#35): the GI view the editor's viewport asked for, its
    /// volumes' boxes, and `illumination.report`'s source. Null with no world.
    AuthoredIllumination* gi_source = nullptr;
    /// The debug view the editor's viewport asked for (`GizmoIntent::debug_view`), and the texels
    /// of the GI view drawn for it.
    render::DebugViewMode debug_view = render::DebugViewMode::Off;
    Array<u32> gi_texels;
    /// ABI 1.9 during Play: a project's Swift game tunes the GI the viewport is lit by, through
    /// this adapter over the preview's system. Made when Play starts and again when the GI is
    /// rebuilt under it; gone when Play stops.
    std::unique_ptr<game_backend::IlluminationAdapter> gi_play;
    u64 gi_play_generation = 0;
    u64 gi_play_roster = 0;
    /// THE WORLD, and the whole of what M7's `EditorSession` used to stand in for. See
    /// `world_view.h`: there is no association here, because the runtime opened the same file the
    /// editor did and a node's identity is derived on both sides from the same two numbers.
    WorldView* view_world = nullptr;
    /// M8.a TASK 5.1: what pressing play actually does. Null until a world is open — a play session
    /// over M3's ring would be a simulation of a fixture, which is what this milestone ends.
    gameplay::PlaySession* play = nullptr;
    ScriptRuntime* scripts = nullptr;
    GameOverlays* overlays = nullptr;
    /// #29, visual scripting: the gameplay graphs Play runs, and the editor's `script.*` seam.
    GraphRuntime* graphs = nullptr;
    /// #29: the mixer editor, cue preview and Play's audio, over one server. Never null in a
    /// running host; its backend is null when no device opened, which every reply names.
    SceneAudio* audio = nullptr;
    /// When the previous frame's audio was pumped, so a frame mixes exactly the time it covered.
    f32 audio_time = -1.0F;
#if defined(CY_EDITOR_HAS_ANIMATION)
    /// #29: the animation panel's preview character, evaluated by the engine and drawn skinned in
    /// the authored frame while the panel previews.
    editor::AnimationPreview* animation = nullptr;
    /// When the previous frame advanced a playing preview.
    f32 animation_time = -1.0F;
    /// Play's animation: the project's baked rigs, animated for the Swift behaviours.
    PlayAnimation* play_animation = nullptr;
#endif
    /// The solver a session simulates in. Owned by `main`, not by the session: which backend a
    /// project uses is the host's decision (`cy::physics::PhysicsBridge`'s header argues it), and a
    /// session that created one would create and destroy a whole backend per press of play.
    physics::PhysicsServer* physics = nullptr;
    /// What the sessions did, for the report. Cumulative across presses of play, because a session
    /// that left something behind would show up in the SECOND one.
    /// The mode the current or most recent session was asked for. M11.b task 3.1.
    ///
    /// Held on the host rather than read back out of the session, because the answer to a `Play`
    /// that never reached a session — no world open, a refused state — still has to name a mode.
    gameplay::PlayMode play_mode = gameplay::PlayMode::InEditor;
    u64 play_sessions = 0;
    u64 play_ticks = 0;
    u64 play_bodies = 0;
    /// The static bodies the painted trees' trunks were made into at the last start.
    u32 play_trunks = 0;
    /// False the moment any session's stop failed to restore the authored world byte for byte,
    /// which is task 5.2's claim measured rather than asserted. Starts true and can only fall.
    bool play_restored_exactly = true;
    /// What the editor last asked for the gizmo of: the selection, the mode, the space and the
    /// pivot. It decides which handles are drawn and where, and not what a changed value meant,
    /// which the transaction says.
    render::GizmoIntent intent;
    /// The identity of the active object, which is the last selected; zero for no gizmo.
    u64 anchored_identity = 0;
    /// Whether the "that is not my document" warning has already been printed. Once, not per
    /// message: a wall of them would bury the one line that says what to do.
    bool warned_about_document = false;
    /// The frame identity the pixel half last announced. What a pick is resolved against.
    u64 published_frame = 0;
    /// The gizmo in the FRAME's pixels, which is what is drawn into the frame.
    render::GizmoLayout layout;
    /// Where `--layout` is written, rewritten only when the geometry changes. See `layout_file.h`
    /// for the quarter-second renames that made this necessary.
    LayoutFile layout_file;
    /// The size the editor last said its viewport is, or zero. What the published layout is scaled
    /// into — see `cy::render::rescale_gizmo_layout` and `GizmoIntent::viewport_width`.
    u32 asked_width = 0;
    u32 asked_height = 0;
    /// The camera the editor last asked to see, and whether it has asked at all.
    ///
    /// THE FRAME IS THE EDITOR'S VIEW, which is what makes the editor's manipulation arithmetic
    /// and this runtime's gizmo geometry two halves of one thing rather than two answers. Until an
    /// editor asks, the runtime's own orbit is what is rendered — which is what a headless run and
    /// a `cy-viewport-transport-probe` see.
    first_light::Camera asked_camera{};
    bool editor_camera = false;
    u64 game_camera = ~u64{0};
    /// Whether this play session has been drawn through the game's own camera yet.
    bool play_shown = false;
    render::View view;
    first_light::Camera camera{};
    u64 frames_published = 0;
    u64 gizmos_answered = 0;
    u64 moves_applied = 0;
    u64 picks_answered = 0;
    u64 pick_candidates = 0;
    u64 transactions_applied = 0;
    u64 nodes_created = 0;
    u64 nodes_deleted = 0;
    /// TASK 1.3, MEASURED RATHER THAN ASSERTED. When a transaction is applied, the number of frames
    /// published so far is recorded; the next frame published carries the change, so the difference
    /// is how many frames the editor waited to see its own edit. Zero is the claim, and the worst
    /// case over the run is what the report prints — an average would hide the one frame that was
    /// late.
    bool change_pending = false;
    u64 change_at_frame = 0;
    u64 change_at_micros = 0;
    u64 worst_frames_to_visible = 0;
    u64 worst_micros_to_visible = 0;
    u64 changes_measured = 0;
    /// The frame's records, kept across frames so a pick does not allocate on the message path.
    Array<render::GpuInstance> instances{system_allocator(MemoryDomain::Gpu)};
    Array<render::DrawItem> draws{system_allocator(MemoryDomain::Gpu)};
    std::deque<PickFrame> pick_frames;
    /// What the editor sent, by kind. Printed at the end rather than logged per message: an
    /// artefact that reports "0 gizmos answered" needs to be able to say whether the editor asked
    /// and the runtime refused, or whether nothing arrived at all — which is two very different
    /// places to look, and the difference cost this milestone an afternoon.
    /// SIZED BY THE LAST TAG, not by the last one this runtime answers: `Play` is 15 and
    /// `GizmoGeometry` is 13, so an array sized by the latter would be written past its end by the
    /// counter above the switch the first time an editor pressed play.
    u64 received[static_cast<usize>(runtime::EditorMessage::PlayInput) + 1] = {};
    /// The physics debug layers the editor last asked for, as `cy::physics::DebugDrawFlags` bits,
    /// and what drawing them and the selected joint's gizmo produced over the run.
    u32 physics_overlays = 0;
    u64 physics_segments = 0;
    u64 joint_gizmos = 0;
    u64 unknown_messages = 0;
};

/// Take the camera the editor asked for, when it asked for one.
///
/// A zero field of view means the editor did not say — an orthographic viewport, or an editor built
/// before the intent carried a camera — and the runtime keeps rendering its own view. Anything else
/// is the editor navigating, and the frame follows it.
void adopt_camera(Host& host, const render::GizmoIntent& intent) noexcept {
    if (!(intent.fov_y_radians > 0.0F)) {
        return;
    }
    const Quat rotation{intent.camera_rotation[0], intent.camera_rotation[1],
                        intent.camera_rotation[2], intent.camera_rotation[3]};
    host.asked_camera.position[0] = static_cast<f64>(intent.camera_position[0]);
    host.asked_camera.position[1] = static_cast<f64>(intent.camera_position[1]);
    host.asked_camera.position[2] = static_cast<f64>(intent.camera_position[2]);
    // The camera looks down its local −Z, which is the same convention on both sides.
    host.asked_camera.forward = normalize(rotation * Vec3{0.0F, 0.0F, -1.0F});
    host.asked_camera.up = normalize(rotation * Vec3{0.0F, 1.0F, 0.0F});
    host.asked_camera.fov_y_radians = intent.fov_y_radians;
    host.asked_camera.near_plane = (intent.near_plane > 0.0F) ? intent.near_plane : 0.1F;
    host.editor_camera = true;
}

/// Send the gizmo the editor asked for, in the pixels the editor asked about.
///
/// TWO LAYOUTS, ONE COMPUTATION. `host.layout` is in the frame's pixels and is what `draw_gizmo`
/// puts on the screen; what the editor receives is that same layout moved into the viewport's
/// pixels, because the editor stretches the frame to fill its panel and hit-tests a pointer in the
/// panel's coordinates. Rescaling rather than recomputing is what keeps "what is grabbed is what
/// was drawn" true across the stretch — a second `build_gizmo_layout` at the other size would be a
/// second answer.
[[nodiscard]] Status publish_layout(Host& host, u64 request) noexcept {
    render::GizmoLayout published;
    published.frame_id = host.layout.frame_id;
    published.mode = host.layout.mode;
    published.centre_x = host.layout.centre_x;
    published.centre_y = host.layout.centre_y;
    published.extent = host.layout.extent;
    if (Status copied = published.spots.append(host.layout.spots.span()); !copied) {
        return copied;
    }
    render::rescale_gizmo_layout(published, host.options.width, host.options.height,
                                 host.asked_width, host.asked_height);
    Array<u8> bytes;
    if (Status encoded = render::encode_gizmo_layout(published, bytes); !encoded) {
        return encoded;
    }
    if (Status sent = host.bridge->send_gizmo_geometry(request, bytes.span()); !sent) {
        return sent;
    }
    (void)host.layout_file.write(host.options.layout_path, published);
    return ok();
}

/// The last selected of what this runtime holds, which is the active one; zero when it holds none.
[[nodiscard]] u64 active_identity(const Host& host) noexcept {
    const Array<u64>& selected = host.intent.identities;
    for (usize left = selected.size(); left > 0; --left) {
        if (host.view_world->object_for(selected[left - 1]) != WorldView::kNoObject) {
            return selected[left - 1];
        }
    }
    return 0;
}

/// Where the gizmo of what is selected stands, relative to the camera.
[[nodiscard]] render::GizmoAnchor anchor_of(const Host& host) {
    const Span<const u64> selected = host.intent.identities.span();
    std::vector<render::GizmoObject> objects;
    if (host.authored_frame != nullptr) {
        host.authored_frame->gizmo_objects(selected, objects);
        for (render::GizmoObject& object : objects) {
            object.origin = object.origin - Vec3{static_cast<f32>(host.camera.position[0]),
                                                 static_cast<f32>(host.camera.position[1]),
                                                 static_cast<f32>(host.camera.position[2])};
        }
    } else {
        for (const u64 identity : selected) {
            const u32 object = host.view_world->object_for(identity);
            if (object < host.scene->objects().size()) {
                objects.push_back(
                    {.origin = relative_position(host.scene->objects()[object], host.camera)});
            }
        }
    }
    return render::gizmo_anchor(host.intent, host.view,
                                Span<const render::GizmoObject>(objects.data(), objects.size()));
}

/// Answer one gizmo intent: where this runtime would draw the handles, in the frame it just
/// published.
void answer_gizmo(Host& host, const runtime::EditorRequest& request) noexcept {
    render::GizmoIntent intent;
    if (Status decoded = render::decode_gizmo_intent(request.payload, intent); !decoded) {
        (void)host.bridge->send_rejected(request.request, "read the gizmo intent",
                                         "rebuild the editor and the runtime together");
        return;
    }
    host.asked_width = intent.viewport_width;
    host.asked_height = intent.viewport_height;
    adopt_camera(host, intent);
    host.game_camera = intent.game_camera;
    host.physics_overlays = intent.physics_overlays;
    host.debug_view = intent.debug_view;
    // THE OBJECT THE EDITOR NAMED, by identity. Not the next unused one: the world this runtime
    // holds is the world the editor has open, so an identity either names a node in it or names
    // nothing, and naming nothing must take the gizmo off the screen rather than move it to an
    // unrelated object.
    host.intent = std::move(intent);
    host.anchored_identity = active_identity(host);
    if (host.anchored_identity == 0) {
        // An empty selection is a REQUEST, not an absence: it must take the gizmo off the screen.
        host.layout.spots.clear();
        host.layout.extent = 0.0F;
        // THE FRAME THE INTENT NAMED, which is inside the intent rather than on the message.
        // `Message::GizmoIntent` carries a request and a viewport and no frame — the frame is the
        // first field of `cy_editor_services::gizmo::Request` — and answering with the message's
        // empty `frame` publishes every layout as frame 0, which the editor then refuses because
        // it names a frame the viewport is not showing. The gizmo simply never appears, and both
        // sides are individually correct.
        host.layout.frame_id = host.intent.frame_id;
        (void)publish_layout(host, request.request);
        return;
    }
    // THE FRAME THE EDITOR IS SHOWING, not the one this runtime has since rendered. The editor
    // refuses a layout that names a different frame, and it is right to: hit-testing a click
    // against a layout from another frame is the same defect as resolving a pick against a newer
    // camera.
    host.layout = render::build_gizmo_layout(host.view, anchor_of(host), host.intent.mode,
                                             host.intent.frame_id);
    if (Status sent = publish_layout(host, request.request); sent) {
        host.gizmos_answered += 1;
    }
}

[[nodiscard]] Vec3 eye_of(const first_light::Camera& camera) noexcept {
    return Vec3{static_cast<f32>(camera.position[0]), static_cast<f32>(camera.position[1]),
                static_cast<f32>(camera.position[2])};
}

[[nodiscard]] bool marker_pixel(const Host& host, Vec3 position, Vec2& pixel) noexcept {
    const MarkedFrame frame{&host.view, eye_of(host.camera), host.options.width,
                            host.options.height};
    return mark_pixel(frame, position, pixel);
}

[[nodiscard]] u64 picked_actor_marker(const PickFrame& frame, const PickRequest& pick, u32 width,
                                      u32 height) {
    if (!frame.editor_view) {
        return kNoMark;
    }
    std::vector<ActorMark> marks;
    marks.reserve(frame.lights.size() + frame.cameras.size() + frame.emitters.size() +
                  frame.decals.size());
    for (const LightMarker& light : frame.lights) {
        marks.push_back({light.identity, light.position});
    }
    for (const CameraMarker& camera : frame.cameras) {
        marks.push_back({camera.identity, camera.position});
    }
    for (const editor::EmitterMarker& source : frame.emitters) {
        marks.push_back({source.identity, source.position});
    }
    for (const effects::AuthoredDecal& decal : frame.decals) {
        marks.push_back({decal.identity, decal.placed.center});
    }
    return picked_mark({&frame.view, eye_of(frame.camera), width, height}, pick,
                       {marks.data(), marks.size()});
}

/// Answer one pick against the frame the editor was looking at. M8.a task 1.4.
///
/// **M7 refused this by name**, and its reason was exact: *"this runtime renders through M3's
/// sample renderer, which publishes no draw list for cy::render::pick_ray to resolve against"*.
/// There is one now. `WorldView::publish` writes a `GpuInstance` and a `DrawItem` for every object
/// the frame drew, out of the same placement the frame was drawn from, so what is picked is what
/// was rendered rather than a second traversal that agrees on the day it is written.
void answer_pick(Host& host, const runtime::EditorRequest& request) noexcept {
    Allocator& allocator = system_allocator(MemoryDomain::Gpu);
    PickRequest pick(allocator);
    if (!decode_pick_request(request.payload, pick)) {
        (void)host.bridge->send_rejected(request.request, "read the pick request",
                                         "rebuild the editor and the runtime together");
        return;
    }
    // THE FRAME THE CLICK WAS AIMED AT. The records were published with the frame that produced
    // them, and a click against a frame this runtime has moved past would be resolved against a
    // camera the user never saw. A pick that names no frame — a probe, or a test — is answered
    // against the current one, which is the only frame there is to answer against.
    Array<render::PickCandidate> candidates(allocator);
    const PickFrame* frame = nullptr;
    for (const PickFrame& candidate : host.pick_frames) {
        if (candidate.identity == (pick.frame == 0 ? host.published_frame : pick.frame)) {
            frame = &candidate;
            break;
        }
    }
    if (frame != nullptr) {
        scale_pick_to_rendered_frame(pick, host.options.width, host.options.height);
        if (Status resolved =
                resolve_pick(pick, frame->view, frame->instances, frame->draws, candidates);
            !resolved) {
            (void)host.bridge->send_rejected(request.request, resolved.error().message,
                                             "the pick names an intent or a size this runtime "
                                             "cannot resolve");
            return;
        }
        const u64 marker_id =
            picked_actor_marker(*frame, pick, host.options.width, host.options.height);
        if (marker_id != kNoMark) {
            candidates.clear();
            render::PickCandidate marker;
            marker.stable_id = marker_id;
            if (Status added = candidates.push_back(marker); !added) {
                (void)host.bridge->send_rejected(request.request, "pick the scene actor",
                                                 "the runtime ran out of memory");
                return;
            }
        }
    }
    Array<u8> reply(allocator);
    if (Status encoded = encode_pick_response(pick.frame, candidates.span(), reply); !encoded) {
        (void)host.bridge->send_rejected(request.request, "encode the pick answer",
                                         "the runtime ran out of memory");
        return;
    }
    if (Status sent = host.bridge->send_picked(request.request, reply.span()); sent) {
        host.picks_answered += 1;
        host.pick_candidates += candidates.size();
    }
}

/// A document change reached the world: bring the navigation meshes up to date with it (task 3.4).
/// The update runs in process and the overlay shows it on the next frame the service answers in.
void note_navigation_change(Host& host) noexcept {
    // The GI reads the same document: the next view or report brings it up to date.
    if (host.gi_source != nullptr) {
        host.gi_source->world_changed();
    }
    if (host.nav_driver == nullptr || host.nav_source == nullptr) {
        return;
    }
    if (Status noted = host.nav_driver->document_changed(*host.nav_source); !noted) {
        report("navigation update", noted.error());
    }
}

/// Apply what the editor committed, to THE WORLD, so the next frame is the world it authored.
///
/// M7 applied a translation to a scene object it had associated with the identity in first-seen
/// order, and declined everything else — its own message said so: *"this runtime holds its own
/// scene; M8's live editing shares one"*. It shares one now. The bytes go to
/// `cy::scene::serialization::apply_transaction`, which addresses the world by the identity the
/// editor allocated and by the field identifiers the world file itself declared, so a create
/// creates, a delete deletes and a scale scales.
void apply_transaction(Host& host, const runtime::EditorRequest& request) noexcept {
    scene::serialization::TransactionReport report;
    if (Status applied = host.view_world->apply(request.payload, report); !applied) {
        // Still a refusal, but a different one: the stream was unreadable, not the operation
        // unsupported. The editor is told which, because they are two very different places to
        // look.
        (void)host.bridge->send_rejected(request.request, applied.error().message,
                                         "rebuild the editor and the runtime together");
        return;
    }
    if (!scene::serialization::verify_document_identity(host.view_world->world(),
                                                        report.document)) {
        // NOT AN ERROR, and worth saying once rather than per message: an editor may hold documents
        // this runtime never loaded, and a transaction for one of them changes nothing here.
        if (!host.warned_about_document) {
            std::fprintf(stderr,
                         "%s: warning: a transaction names a document this runtime did not load. "
                         "--world must be the path the editor opened, spelled the same way\n",
                         kTag);
            host.warned_about_document = true;
        }
    }
    host.transactions_applied += 1;
    note_navigation_change(host);
    host.moves_applied += report.applied;
    host.nodes_created += report.created;
    host.nodes_deleted += report.deleted;
    if (host.authored_frame != nullptr) {
        (void)host.view_world->present_authored();
        if (Status prepared = host.authored_frame->prepare_world(host.view_world->world());
            !prepared) {
            std::fprintf(stderr, "%s: authored scene: %s\n", kTag, prepared.error().message);
        }
    }
#if defined(CY_EDITOR_WINDOW_HAS_VFX)
    if (host.scene_vfx != nullptr) {
        if (Status loaded = host.scene_vfx->load(host.view_world->world()); !loaded) {
            (void)host.bridge->send_rejected(request.request, loaded.error().message,
                                             "check the scene VFX effect asset and parameters");
            return;
        }
    }
#endif
    if (report.applied > 0 && !host.change_pending) {
        // TASK 1.3, MEASURED. The next frame published is the one that carries this change; the
        // report says how many frames it actually took, worst case over the run.
        host.change_pending = true;
        host.change_at_frame = host.frames_published;
        host.change_at_micros = monotonic_nanos() / 1000ULL;
    }
    (void)host.bridge->send_applied(request.request, request.frame, request.payload);
}

void sync_world(Host& host, const runtime::EditorRequest& request) noexcept {
    const std::string_view text(reinterpret_cast<const char*>(request.payload.data()),
                                request.payload.size());
    const Expected<SyncReport, Error> synced = host.view_world->sync(text);
    if (!synced) {
        (void)host.bridge->send_rejected(request.request, synced.error().message,
                                         "reopen the same world in the editor and runtime");
        return;
    }
    // A snapshot replaces transactions the editor could not forward one by one, so what it created
    // and deleted is counted with theirs — the `world` line's "n created" is the claim that every
    // entity the editor made exists here, whichever path brought it.
    host.nodes_created += synced->created;
    host.nodes_deleted += synced->deleted;
    note_navigation_change(host);
    if (host.authored_frame != nullptr) {
        if (Status prepared = host.authored_frame->prepare_world(host.view_world->world());
            !prepared) {
            (void)host.bridge->send_rejected(request.request, prepared.error().message,
                                             "check the imported mesh and material assets");
            return;
        }
    }
#if defined(CY_EDITOR_WINDOW_HAS_VFX)
    if (host.scene_vfx != nullptr) {
        if (Status loaded = host.scene_vfx->load(host.view_world->world()); !loaded) {
            (void)host.bridge->send_rejected(request.request, loaded.error().message,
                                             "check the scene VFX effect asset and parameters");
            return;
        }
    }
#endif
    (void)host.bridge->send_applied(request.request, host.frames_published, {});
}

/// The mode the editor asked for, or `InEditor` when it named none.
///
/// An editor built before M11.b sends a `Play` with no mode word, and the two ends are versioned
/// rather than lock-stepped — so an empty mode is read as `in-editor`, which is the mode the editor
/// has always meant when it did not say. A NON-EMPTY word this build does not know is a different
/// thing and is refused by name; see `answer_play`.
[[nodiscard]] Expected<gameplay::PlayMode, Error> requested_mode(
    const runtime::EditorRequest& request) noexcept {
    if (request.mode.empty()) {
        return gameplay::PlayMode::InEditor;
    }
    const std::string_view named(reinterpret_cast<const char*>(request.mode.data()),
                                 request.mode.size());
    return gameplay::play_mode_of(named);
}

/// Enter, pause or leave play. M8.a tasks 5.1 and 5.2; the mode is M11.b task 3.1.
///
/// THE ANSWER IS ALWAYS THE STATE NOW IN FORCE, never a silence. A runtime that ignored a play it
/// could not honour would leave the editor showing "PLAYING" over a world that is not moving, which
/// is worse than a refusal: it is a refusal a person cannot see.
/// Play's gameplay step: the Swift behaviours, then the gameplay graphs, each fixed tick.
Status tick_gameplay(void* user, gameplay::PlaySession& play, f32 dt) noexcept {
    Host& host = *static_cast<Host*>(user);
    if (Status scripted = host.scripts->tick(play, dt); !scripted) {
        return scripted;
    }
#if defined(CY_EDITOR_HAS_ANIMATION)
    // The tick's animation, after the behaviours asked for it, then the frame that reads its
    // events. See play_animation.h.
    if (Status animated = host.play_animation->tick(dt); !animated) {
        return animated;
    }
    if (Status framed = host.play_animation->begin_frame(); !framed) {
        return framed;
    }
#endif
    host.scripts->frame(dt);
    return host.graphs->tick(dt);
}

/// Load the project's baked rigs for the Play just entered and hand the behaviours their backend.
[[nodiscard]] Status start_play_animation(Host& host) noexcept {
#if defined(CY_EDITOR_HAS_ANIMATION)
    if (Status started = host.play_animation->start(*host.play); !started) {
        return started;
    }
    for (const game_backend::RigProblem& problem : host.play_animation->problems()) {
        std::fprintf(stderr, "%s: animation rig '%s' skipped: %s\n", kTag, problem.rig.c_str(),
                     problem.reason.c_str());
    }
    host.scripts->bind_animation(host.play_animation->backend());
#else
    (void)host;
#endif
    return ok();
}

void stop_play_animation(Host& host) noexcept {
    host.scripts->bind_animation(nullptr);
#if defined(CY_EDITOR_HAS_ANIMATION)
    host.play_animation->stop();
#endif
}

[[nodiscard]] u32 play_rigs(const Host& host) noexcept {
#if defined(CY_EDITOR_HAS_ANIMATION)
    return static_cast<u32>(host.play_animation->rigs().size());
#else
    (void)host;
    return 0;
#endif
}

void answer_reload(Host& host, const runtime::EditorRequest& request) noexcept {
    if (request.module.empty() || request.library.empty()) {
        (void)host.bridge->send_rejected(request.request, "missing script module or library",
                                         "build the project script module first");
        return;
    }
    const std::string module(reinterpret_cast<const char*>(request.module.data()),
                             request.module.size());
    const std::string library(reinterpret_cast<const char*>(request.library.data()),
                              request.library.size());
    if (module != "game" || library.empty()) {
        (void)host.bridge->send_rejected(request.request, "invalid script module or library",
                                         "build the project script module first");
        return;
    }
    const Expected<abi::ReloadReport, Error> result = host.scripts->reload(library.c_str());
    if (!result) {
        (void)host.bridge->send_rejected(request.request, result.error().message,
                                         "keep the previous module or restart Play");
        return;
    }
    if (result->failure != abi::ReloadFailure::None) {
        (void)host.bridge->send_rejected(request.request, abi::reload_failure_name(result->failure),
                                         result->detail);
        return;
    }
    (void)host.bridge->send_reloaded(request.request, module.c_str(), request.generation);
}

/// Bind ABI 1.9 for Play over the GI the viewport is lit by (`AuthoredIllumination::bind_play`).
void bind_play_illumination(Host& host, const AuthoredGi& gi) noexcept {
    host.gi_play = host.gi_source->bind_play(*host.play);
    host.scripts->bind_illumination(host.gi_play.get());
    host.gi_play_generation = gi.generation;
    host.gi_play_roster = gi.roster;
}

/// Play's GI binding, kept over the system the viewport is lit by: made at Play's start, made again
/// when an edit rebuilt the GI under a running game, and stamped with the system's frame.
void keep_play_illumination(Host& host, const AuthoredGi* gi) noexcept {
    const bool playing = host.play != nullptr && host.play->state() != gameplay::PlayState::Editing;
    if (!playing || host.gi_source == nullptr || gi == nullptr) {
        return;
    }
    if (host.gi_play == nullptr) {
        bind_play_illumination(host, *gi);
    } else if (host.gi_play_generation != gi->generation) {
        // AN EDIT REBUILT THE GI UNDER THE RUNNING GAME: the same adapter, bound again over the
        // new system, so the volumes and emission rules the game placed are placed again.
        if (Status rebound = host.gi_source->rebind_play(*host.gi_play, *host.play); !rebound) {
            report("gi", rebound.error());
        }
        host.gi_play_generation = gi->generation;
        host.gi_play_roster = gi->roster;
    } else if (host.gi_play_roster != gi->roster) {
        if (Status named = host.gi_source->name_play(*host.gi_play, *host.play); !named) {
            report("gi", named.error());
        }
        host.gi_play_roster = gi->roster;
    }
    if (host.gi_play != nullptr) {
        host.gi_play->begin_frame(gi->frame);
    }
}

/// Play stopped: the game's GI changes end with it, and the document's settings, volumes, classes
/// and emitter rules are applied again on the next frame.
void end_play_illumination(Host& host) noexcept {
    host.scripts->bind_illumination(nullptr);
    host.gi_play.reset();
    if (host.gi_source != nullptr) {
        host.gi_source->end_play();
        host.gi_source->world_changed();
    }
}

/// Play did not start: said to the editor, and to the engine's own log for whoever reads that.
void refuse_play(Host& host, const runtime::EditorRequest& request, const char* why) noexcept {
    std::fprintf(stderr, "%s: Play was refused: %s\n", kTag, why);
    (void)host.bridge->send_playing(request.request, "editing",
                                    gameplay::play_mode_name(host.play_mode), why);
}

/// What a refused start says: the part's own account of it, or the error's.
[[nodiscard]] std::string why_not(const std::string& problem, const Error& error) {
    return problem.empty() ? std::string(error.message) : problem;
}

/// Everything that plays, stopped, and the world as it was authored. Whatever of it was not
/// running takes that well, so a start that failed half way ends here too.
Status stop_play(Host& host) noexcept {
    host.graphs->stop();
    host.audio->stop_play();
    host.scripts->stop();
    end_play_illumination(host);
    stop_play_animation(host);
    return host.play->stop();
}

/// The session and what plays on it, in the order in which one needs another. `why` is empty when
/// all of them run.
void start_play_parts(Host& host, std::string& why) {
    gameplay::PlayConfiguration configuration;
    configuration.physics = host.physics;
    // The trees as painted now, as the ground below is the ground as sculpted now.
    const editor::FoliagePreview* foliage =
        editor::MaterialService::foliage_preview(host.material_session);
    const game_backend::TrunkStand trunks =
        foliage != nullptr ? ::sample::plants::trunks_of(foliage->painted(), foliage->keys())
                           : game_backend::TrunkStand{};
    // Until the editor has asked for them, no plant has a key.
    const bool grown = foliage != nullptr && !foliage->keys().empty();
    configuration.body_capacity =
        game_backend::play_body_capacity(host.view_world->world(), trunks);
    // The mode the editor asked for, carried into the session so that `enter` refuses one this
    // build cannot run rather than this function having to remember to.
    configuration.mode = host.play_mode;
    configuration.gameplay_tick = &tick_gameplay;
    configuration.gameplay_user = &host;
    if (Status entered = host.play->enter(configuration); !entered) {
        why = entered.error().message;
        return;
    }
    if (Status animated = start_play_animation(host); !animated) {
        why = animated.error().message;
        return;
    }
    // ABI 1.9 before the scripts, so a behaviour's `onCreate` can place a GI volume.
    if (host.gi_source != nullptr) {
        AuthoredGi gi;
        if (host.gi_source->current(gi)) {
            bind_play_illumination(host, gi);
        }
    }
    // Before the scripts, so that a behaviour's `onCreate` finds the project's cues and buses, and
    // the tree a sound follows an entity in.
    host.audio->prepare_play(host.play->tree());
    // The ground as sculpted now: the triangles the viewport draws are what bodies land on.
    const editor::TerrainPreview* terrain =
        editor::MaterialService::terrain_preview(host.material_session);
    // The game may ask for its world to start over. That Play ends, its author says.
    host.scripts->game().requests().allow(true, false);
    if (Status started = host.scripts->start(*host.play, host.view_world->world(),
                                             terrain != nullptr ? terrain->snapshot() : nullptr,
                                             grown ? &trunks : nullptr);
        !started) {
        why = why_not(host.scripts->problem(), started.error());
        return;
    }
    // AUDIO DURING PLAY (#14's open task). A source that cannot play ends Play with the reason
    // rather than playing a silent world.
    if (Status sounding = host.audio->start_play(host.view_world->world()); !sounding) {
        why = why_not(host.audio->problem(), sounding.error());
        return;
    }
    // GAMEPLAY GRAPHS (#29). After the audio, so a graph's `cue.` events bind to the project's
    // cues; a graph that does not compile ends Play naming its node.
    if (Status graphed = host.graphs->start(*host.play, host.view_world->world(),
                                            &host.audio->authoring()->adapter());
        !graphed) {
        why = why_not(host.graphs->problem(), graphed.error());
    }
}

/// Everything or nothing. False with the reason in `why`.
[[nodiscard]] bool start_play(Host& host, std::string& why) {
    why.clear();
    start_play_parts(host, why);
    if (!why.empty()) {
        (void)stop_play(host);
        return false;
    }
    host.play_sessions += 1;
    host.play_bodies = host.play->report().bodies;
    host.play_trunks = host.scripts->game().trunk_bodies();
    return true;
}

/// Where a tick would begin: the game asked for its world to start over (`play_request`). Play goes
/// on, so the editor is told only when it could not.
void start_play_over(Host& host) {
    if (host.play->state() != gameplay::PlayState::Playing ||
        !host.scripts->game().requests().asked(CY_PLAY_REQUEST_RESTART)) {
        return;
    }
    const Status stopped = stop_play(host);
    host.play_restored_exactly =
        host.play_restored_exactly && stopped && host.play->report().restored_exactly;
    std::string why;
    if (start_play(host, why)) {
        std::fprintf(stderr, "%s: Play started over\n", kTag);
        return;
    }
    std::fprintf(stderr, "%s: Play could not start over: %s\n", kTag, why.c_str());
    (void)host.bridge->send_playing(
        0, "editing", gameplay::play_mode_name(host.play_mode),
        ("unavailable: the world could not start over: " + why).c_str());
}

void answer_play(Host& host, const runtime::EditorRequest& request) noexcept {
    const std::string_view asked(reinterpret_cast<const char*>(request.payload.data()),
                                 request.payload.size());
    const Expected<gameplay::PlayState, Error> wanted = gameplay::play_state_of(asked);
    if (!wanted) {
        (void)host.bridge->send_playing(
            request.request,
            host.play == nullptr ? "editing" : gameplay::play_state_name(host.play->state()),
            gameplay::play_mode_name(host.play_mode), wanted.error().message);
        return;
    }

    // THE MODE, AND IT IS REFUSED BY NAME RATHER THAN REPLACED. `live-editing`: *"Selecting a mode
    // that is not available SHALL refuse, naming the mode and the reason. It SHALL NOT fall back to
    // another mode."* Two refusals live here — a word this build does not know, and a mode this
    // build cannot run — and neither of them starts anything.
    const Expected<gameplay::PlayMode, Error> mode = requested_mode(request);
    if (!mode) {
        (void)host.bridge->send_playing(
            request.request,
            host.play == nullptr ? "editing" : gameplay::play_state_name(host.play->state()),
            gameplay::play_mode_name(host.play_mode), mode.error().message);
        return;
    }
    const gameplay::PlayModeAvailability availability =
        gameplay::availability_of(*mode, gameplay::play_mode_support());
    if (!availability.available) {
        (void)host.bridge->send_playing(
            request.request,
            host.play == nullptr ? "editing" : gameplay::play_state_name(host.play->state()),
            gameplay::play_mode_name(host.play_mode), availability.reason);
        return;
    }

    if (host.play == nullptr) {
        // No world, so nothing to simulate. `--world` is what makes a play session possible at all,
        // and saying so is more useful than reporting a state that would be a lie.
        (void)host.bridge->send_playing(
            request.request, "editing", gameplay::play_mode_name(*mode),
            "this runtime has no world open; start it with --project and --world");
        return;
    }
    host.play_mode = *mode;

    char detail[256] = {};
    switch (*wanted) {
        case gameplay::PlayState::Playing: {
            if (host.graphs->held()) {
                // A GRAPH BREAKPOINT HOLDS THE SIMULATION MID-TICK. Resuming the session under it
                // would start the next tick with this one unfinished, so resuming Play continues
                // the graph instead; the session resumes once the held tick is done.
                if (Status continued = host.graphs->debug(editor::ScriptDebugAction::Continue);
                    !continued) {
                    (void)std::snprintf(detail, sizeof(detail), "%s", continued.error().message);
                } else {
                    (void)std::snprintf(detail, sizeof(detail), "%s",
                                        host.graphs->held()
                                            ? "continued to the next graph breakpoint"
                                            : "continued past the graph breakpoint");
                }
                break;
            }
            if (host.play->state() == gameplay::PlayState::Paused) {
                if (Status resumed = host.play->resume(); !resumed) {
                    (void)host.bridge->send_playing(
                        request.request, gameplay::play_state_name(host.play->state()),
                        gameplay::play_mode_name(host.play_mode), resumed.error().message);
                    return;
                }
                host.audio->pause_play(false);
                (void)std::snprintf(detail, sizeof(detail), "resumed");
                break;
            }
            if (host.play->state() == gameplay::PlayState::Playing) {
                (void)std::snprintf(detail, sizeof(detail), "already playing");
                break;
            }
            std::string why;
            if (!start_play(host, why)) {
                refuse_play(host, request, why.c_str());
                return;
            }
            (void)std::snprintf(detail, sizeof(detail),
                                "%u entities, %u bodies, %u colliders; "
                                "%u Swift behaviour(s); %u graph instance(s); "
                                "%u animation rig(s); audio: %u source(s) on %s",
                                host.play->report().entities, host.play->report().bodies,
                                host.play->report().colliders, host.scripts->count(),
                                host.graphs->count(), play_rigs(host), host.audio->play_voices(),
                                host.audio->backend());
            host.play_shown = false;
            std::fprintf(stderr, "%s: Play started\n", kTag);
            break;
        }
        case gameplay::PlayState::Paused:
            if (Status paused = host.play->pause(); !paused) {
                (void)std::snprintf(detail, sizeof(detail), "%s", paused.error().message);
            } else {
                host.audio->pause_play(true);
                host.scripts->release_input();
                (void)std::snprintf(detail, sizeof(detail), "paused at tick %llu",
                                    static_cast<unsigned long long>(host.play->report().ticks));
            }
            break;
        case gameplay::PlayState::Editing: {
            const bool was_playing = host.play->state() != gameplay::PlayState::Editing;
            if (Status stopped = stop_play(host); !stopped) {
                (void)std::snprintf(detail, sizeof(detail), "%s", stopped.error().message);
                break;
            }
            if (was_playing) {
                // TASK 5.2, REPORTED RATHER THAN ASSUMED. The session compared the world's bytes
                // before and after; if they differ it has already put the whole snapshot back, and
                // the editor is told so in the same sentence a designer reads.
                const gameplay::PlayReport& report = host.play->report();
                host.play_restored_exactly = host.play_restored_exactly && report.restored_exactly;
                (void)std::snprintf(
                    detail, sizeof(detail), "%llu ticks, %u placements restored, document %s",
                    static_cast<unsigned long long>(report.ticks), report.restored,
                    report.restored_exactly ? "identical" : "REBUILT FROM THE SNAPSHOT");
            } else {
                (void)std::snprintf(detail, sizeof(detail), "nothing was playing");
            }
            break;
        }
    }
    (void)host.bridge->send_playing(request.request, gameplay::play_state_name(host.play->state()),
                                    gameplay::play_mode_name(host.play_mode), detail);
}

/// What a person pressed in the editor's Game view. Refused by name, so that an editor holding the
/// keyboard for a game that is not taking it gives it back.
void answer_play_input(Host& host, const runtime::EditorRequest& request) noexcept {
    const bool letting_go = !request.payload.empty() && request.payload[0] == 0;
    const bool playing = host.play != nullptr && host.play->state() == gameplay::PlayState::Playing;
    if (!playing) {
        // A graph breakpoint pauses without the editor asking: what was held then is let go here.
        host.scripts->release_input();
        if (!letting_go) {
            (void)host.bridge->send_rejected(request.request, "the game is not playing",
                                             "press Play, then click the Game view");
        }
        return;
    }
    if (Status accepted = host.scripts->receive_input(request.schema_version, request.payload);
        !accepted) {
        const std::string& why = host.scripts->input_problem();
        (void)host.bridge->send_rejected(request.request,
                                         why.empty() ? accepted.error().message : why.c_str(),
                                         "run an editor and a runtime of the same version");
    } else if (letting_go) {
        std::fprintf(stderr, "%s: the game let go of its input\n", kTag);
    }
}

CyResult submit_service(void* user, const CyServiceRequest& request) noexcept {
    auto& host = *static_cast<Host*>(user);
    return host.editor_service->submit(host.service_session, request);
}

void answer_service(Host& host, const runtime::EditorRequest& request) noexcept {
    if (host.editor_service == nullptr || host.service_session == nullptr) {
        (void)host.bridge->send_service_event(request.request, runtime::ServiceEventKind::Failed, 1,
                                              {});
        return;
    }
    if (request.kind == runtime::EditorMessage::ServiceCancel) {
        if (host.service_queue.cancel(request.request)) {
            (void)host.bridge->send_service_event(request.request,
                                                  runtime::ServiceEventKind::Cancelled, 1, {});
        } else {
            (void)host.editor_service->cancel(host.service_session, request.request);
        }
    } else {
        char operation[64] = {};
        if (request.operation.size() >= sizeof(operation)) {
            (void)host.bridge->send_service_event(request.request,
                                                  runtime::ServiceEventKind::Failed, 1, {});
            return;
        }
        std::memcpy(operation, request.operation.data(), request.operation.size());
        if (host.nav_driver != nullptr) {
            host.nav_driver->editor_request(request.request,
                                            std::string_view(operation, request.operation.size()),
                                            request.payload);
        }
        // A request the service is too busy to take waits its turn rather than being dropped; one
        // it refuses outright is answered, so the editor is never left waiting.
        if (host.service_queue.offer(request.request, request.schema_version,
                                     std::string_view(operation, request.operation.size()),
                                     request.payload, &submit_service, &host) != CY_RESULT_OK) {
            (void)host.bridge->send_service_event(request.request,
                                                  runtime::ServiceEventKind::Failed, 1, {});
        }
    }
    // No poll here: `drain_service` answers every frame, so a request that takes several polls (a
    // bake emits one PROGRESS per tile) keeps reporting after the message that started it.
}

void forward_service_event(void* user, const CyServiceEvent& event) {
    auto& host = *static_cast<Host*>(user);
    (void)host.bridge->send_service_event(
        event.request_id, static_cast<runtime::ServiceEventKind>(event.kind), event.schema_version,
        {event.payload, static_cast<usize>(event.payload_size)});
}

/// THE PER-FRAME DRAIN. Issue #28, task 3.2: until then the runtime polled once per request, which
/// is enough for a service that answers in one poll and loses every PROGRESS event of one that does
/// not. Each frame now lets the runtime's own navigation requests go out and forwards up to
/// `kServiceEventsPerFrame` events, PROGRESS and terminal alike; a long bake is spread over frames
/// rather than stalling one.
constexpr u32 kServiceEventsPerFrame = 32;

void drain_service(Host& host) noexcept {
    if (host.editor_service == nullptr || host.service_session == nullptr ||
        host.nav_driver == nullptr) {
        return;
    }
    (void)drain_service_events(*host.editor_service, host.service_session, *host.nav_driver,
                               kServiceEventsPerFrame, &forward_service_event, &host);
    // The service answered what it held: what waited for it goes in now.
    std::vector<u64> failed;
    host.service_queue.retry(&submit_service, &host, failed);
    for (const u64 request : failed) {
        (void)host.bridge->send_service_event(request, runtime::ServiceEventKind::Failed, 1, {});
    }
}

void serve_editor(Host& host) noexcept {
    const u64 before = host.bridge->connections();
    host.bridge->service();
    if (!host.bridge->connected() || host.bridge->connections() != before) {
        // Whoever held the keyboard has gone, and nobody is left to say the keys came up.
        host.scripts->release_input();
    }
    if (host.bridge->connections() != before) {
        std::fprintf(stdout, "%s: an editor attached to the control socket\n", kTag);
        (void)std::fflush(stdout);
    }
    runtime::EditorRequest request;
    while (host.bridge->poll(request)) {
        if (request.kind == runtime::EditorMessage::Unknown) {
            host.unknown_messages += 1;
        } else {
            host.received[static_cast<usize>(request.kind)] += 1;
        }
        switch (request.kind) {
            case runtime::EditorMessage::Hello: {
                (void)host.bridge->send_welcome(request.abi_major, request.abi_minor,
                                                "cy_editor_window_runtime");
                // AND WHERE THE CONTENT IS, once. See `EditorBridge::send_view_suggestion`: a
                // viewport opens at the origin looking down −Z, and this runtime is the only side
                // that knows where its world is. Sent on the handshake rather than on every frame,
                // because a runtime that re-aimed the camera continuously would own it.
                const first_light::Camera framed =
                    host.authored_frame != nullptr
                        ? host.authored_frame->framing(host.scene->camera_at(kFramingPhase))
                        : host.scene->camera_at(kFramingPhase);
                const f32 position[3] = {static_cast<f32>(framed.position[0]),
                                         static_cast<f32>(framed.position[1]),
                                         static_cast<f32>(framed.position[2])};
                const Quat rotation = rotation_of(framed);
                const f32 lanes[4] = {rotation.x, rotation.y, rotation.z, rotation.w};
                (void)host.bridge->send_view_suggestion(position, lanes, framed.fov_y_radians,
                                                        framed.near_plane);
                break;
            }
            case runtime::EditorMessage::Ping:
                (void)host.bridge->send_pong(request.frame);
                break;
            case runtime::EditorMessage::GizmoIntent:
                answer_gizmo(host, request);
                break;
            case runtime::EditorMessage::Apply:
                apply_transaction(host, request);
                break;
            case runtime::EditorMessage::SyncWorld:
                sync_world(host, request);
                break;
            case runtime::EditorMessage::Pick:
                answer_pick(host, request);
                break;
            case runtime::EditorMessage::Play:
                answer_play(host, request);
                break;
            case runtime::EditorMessage::PlayInput:
                answer_play_input(host, request);
                break;
            case runtime::EditorMessage::Reload:
                answer_reload(host, request);
                break;
            case runtime::EditorMessage::ServiceRequest:
            case runtime::EditorMessage::ServiceCancel:
                answer_service(host, request);
                break;
            default:
                break;
        }
    }
}

/// Open the world the editor opened, with the engine's own component types registered.
///
/// REFUSED RATHER THAN FALLEN BACK TO M3's RING. A runtime that silently rendered a different world
/// from the one the editor opened is the defect this milestone exists to end, and it would present
/// to a user as "my objects are not there" with nothing to look at.
///
/// Without `--world` this does nothing and answers `ok()`: that is the headless run and
/// `cy-viewport-transport-probe`'s, and it is still M3's ring.
[[nodiscard]] Status open_world(const Options& options, reflect::TypeRegistry& registry,
                                WorldView& out) noexcept {
    if (options.world[0] == '\0') {
        return ok();
    }
    // The engine's own scene components, which is what makes the file's `Transform` this build's
    // `cy::scene::LocalTransform` rather than a name that happens to match.
    if (Status registered = reflect::register_scene_types(registry); !registered) {
        return registered;
    }
    if (Status opened = out.open(options.project, options.world, registry); !opened) {
        return opened;
    }
    std::fprintf(stdout, "%s: world    %s  %llu node(s), %llu type(s), document %016llx%016llx\n",
                 kTag, options.world, static_cast<unsigned long long>(out.world().nodes().size()),
                 static_cast<unsigned long long>(out.world().types().size()),
                 static_cast<unsigned long long>(out.world().document().high),
                 static_cast<unsigned long long>(out.world().document().low));
    return ok();
}

/// The solver a play session simulates in.
///
/// **Jolt by default where this build has it**, because the reference backend integrates motion and
/// declares that it does not resolve contacts (`Capabilities::contact_resolution` is false) — a
/// sphere dropped on a box would fall straight through it and the artefact would photograph that
/// happening. `--physics reference` asks for the other one deliberately, which is what a run
/// checking that the bridge does not depend on a backend wants.
[[nodiscard]] physics::PhysicsServer* create_physics(Allocator& allocator, const char* wanted,
                                                     const char*& chosen) noexcept {
    const bool ask_reference = std::strcmp(wanted, "reference") == 0;
#if defined(CY_PHYSICS)
    if (!ask_reference) {
        const Expected<physics::PhysicsServer*, Error> made =
            physics::jolt::create_server(allocator, nullptr);
        if (made && (*made)->initialize()) {
            chosen = "jolt";
            return *made;
        }
        if (made) {
            physics::jolt::destroy_server(*made, allocator);
        }
    }
#else
    (void)ask_reference;
#endif
    const Expected<physics::PhysicsServer*, Error> made =
        physics::reference::create_server(allocator);
    if (!made) {
        return nullptr;
    }
    if (!(*made)->initialize()) {
        physics::reference::destroy_server(*made, allocator);
        return nullptr;
    }
    chosen = "reference";
    return *made;
}

void destroy_physics(Allocator& allocator, physics::PhysicsServer* server,
                     const char* chosen) noexcept {
    if (server == nullptr) {
        return;
    }
    server->shutdown();
#if defined(CY_PHYSICS)
    if (std::strcmp(chosen, "jolt") == 0) {
        physics::jolt::destroy_server(server, allocator);
        return;
    }
#else
    (void)chosen;
#endif
    physics::reference::destroy_server(server, allocator);
}

void draw_actor_direction(const Host& host, const Canvas& canvas, Vec3 position, Vec3 forward,
                          Vec2 origin, bool camera) noexcept {
    Vec2 tip;
    if (marker_pixel(host, position + (forward * 0.85F), tip)) {
        draw_direction_marker(canvas, origin.x, origin.y, tip.x, tip.y, camera);
    }
}

/// The navmesh of every world whose overlay is on, under the markers and the gizmo. Editor frames
/// only: a game camera's frame carries no editor overlay.
void draw_navigation(Host& host, const Canvas& canvas) noexcept {
    if (host.nav_driver == nullptr || host.game_camera != ~u64{0}) {
        return;
    }
    draw_editor_navigation(*host.nav_driver, host.navigation_session,
                           NavOverlayView{host.view, eye_of(host.camera)}, canvas,
                           host.nav_overlays);
}

/// The physics debug layers during play, and the selected node's authored joint while editing.
///
/// Both come from the engine: the layers from the session's own physics world through
/// `PhysicsServer::debug_draw`, the joint from the authored world through the function the solver
/// draws a simulated constraint with. While a world plays, the `Constraints` layer is the joint's
/// view, so the authored gizmo is not drawn over it.
void draw_physics(Host& host, const Canvas& canvas) noexcept {
    FrameDebugSink sink(canvas, host.view, eye_of(host.camera));
    const bool simulating =
        host.play != nullptr && host.play->state() != gameplay::PlayState::Editing;
    if (simulating && host.physics_overlays != 0U && host.play->physics_server() != nullptr) {
        if (Status drawn = draw_physics_overlays(sink, *host.play->physics_server(),
                                                 host.play->physics_world(), host.physics_overlays);
            !drawn) {
            report("physics overlay", drawn.error());
        }
    }
    if (!simulating && host.game_camera == ~u64{0} && host.anchored_identity != 0 &&
        host.view_world != nullptr && host.view_world->loaded() &&
        draw_authored_joint(sink, host.view_world->world(), host.anchored_identity)) {
        host.joint_gizmos += 1;
    }
    host.physics_segments += sink.drawn();
}

/// #29's spatial audio preview: every authored source, with its attenuation radii.
void draw_audio_sources(Host& host, const Canvas& canvas) noexcept {
    for (const editor::EmitterMarker& source : host.audio->markers(host.view_world->world())) {
        Vec2 marker;
        if (!source.enabled || !marker_pixel(host, source.position, marker)) {
            continue;
        }
        const Vec3 eye{static_cast<f32>(host.camera.position[0]),
                       static_cast<f32>(host.camera.position[1]),
                       static_cast<f32>(host.camera.position[2])};
        const Vec3 right = cross(host.camera.forward, host.camera.up);
        draw_audio_source_marker(
            canvas, marker.x, marker.y,
            projected_radius(host.view, source.position - eye, right, source.min_distance),
            projected_radius(host.view, source.position - eye, right, source.max_distance));
    }
}

/// Lines in the world, two ends to each.
void draw_world_lines(const Host& host, const Canvas& canvas, const std::vector<Vec3>& ends,
                      u32 colour) noexcept {
    const Vec3 eye = eye_of(host.camera);
    for (usize end = 0; end + 1 < ends.size(); end += 2) {
        Vec2 from;
        Vec2 to;
        // A line with an end behind the camera is left out rather than drawn wrapped.
        if (render::project_to_pixel(host.view, ends[end] - eye, from) &&
            render::project_to_pixel(host.view, ends[end + 1] - eye, to)) {
            draw_thin_line(canvas, from.x, from.y, to.x, to.y, colour);
        }
    }
}

/// Each local fog volume's outline, in the grey of what it holds.
void draw_fog_volumes(const Host& host, const Canvas& canvas) noexcept {
    constexpr u32 kFogColour = 0xC8D2DC;
    std::vector<Vec3> ends;
    for (const AuthoredFogVolume& fog : host.authored_frame->fog().settings().volumes) {
        outline_fog_volume(fog.volume, ends);
    }
    draw_world_lines(host, canvas, ends, kFogColour);
}

/// Each decal's mark, and the box of the selected one: what a wall is painted with is seen on it.
void draw_decals(const Host& host, const Canvas& canvas) noexcept {
    constexpr u32 kDecalColour = 0xE8A23C;
    std::vector<Vec3> ends;
    for (const effects::AuthoredDecal& decal : host.authored_frame->effects().decals().authored()) {
        Vec2 marker;
        if (marker_pixel(host, decal.placed.center, marker)) {
            draw_decal_marker(canvas, marker.x, marker.y);
        }
        if (decal.identity == host.anchored_identity) {
            effects::outline_decal(decal, ends);
        }
    }
    draw_world_lines(host, canvas, ends, kDecalColour);
}

/// Each lake's outline, which the ground hides the most of, and the line through a river's points.
void draw_waters(const Host& host, const Canvas& canvas) noexcept {
    const WaterBodies* waters = host.authored_frame->waters();
    if (waters == nullptr) {
        return;
    }
    std::vector<Vec3> ends;
    for (const AuthoredLake& lake : waters->lakes()) {
        std::vector<Vec3> corners;
        lake_outline(lake, corners);
        for (usize corner = 0; corner < corners.size(); ++corner) {
            ends.push_back(corners[corner]);
            ends.push_back(corners[(corner + 1) % corners.size()]);
        }
    }
    for (const AuthoredRiver& river : waters->rivers()) {
        for (usize point = 1; point < river.points.size(); ++point) {
            ends.push_back(river.points[point - 1].at);
            ends.push_back(river.points[point].at);
        }
    }
    draw_world_lines(host, canvas, ends, 0x5AA0DC);
}

void draw_frame_overlays(Host& host, const Canvas& canvas) noexcept {
    draw_navigation(host, canvas);
    draw_physics(host, canvas);
    if (host.game_camera == ~u64{0} && host.gi_source != nullptr) {
        std::vector<GiVolumeBox> volumes;
        if (host.gi_source->volumes(volumes) && !volumes.empty()) {
            draw_gi_volumes(canvas, host.view, eye_of(host.camera),
                            {volumes.data(), volumes.size()});
        }
    }
    if (host.game_camera == ~u64{0} && host.authored_frame != nullptr) {
        draw_fog_volumes(host, canvas);
        draw_decals(host, canvas);
        draw_waters(host, canvas);
        for (const LightMarker& light : host.authored_frame->light_markers()) {
            Vec2 marker;
            if (marker_pixel(host, light.position, marker)) {
                draw_light_marker(canvas, marker.x, marker.y, light.kind);
                if (light.kind != render::LightKind::Point) {
                    draw_actor_direction(host, canvas, light.position, light.forward, marker,
                                         false);
                }
            }
        }
        for (const CameraMarker& camera : host.authored_frame->camera_markers()) {
            Vec2 marker;
            if (marker_pixel(host, camera.position, marker)) {
                draw_camera_marker(canvas, marker.x, marker.y);
                draw_actor_direction(host, canvas, camera.position, camera.forward, marker, true);
            }
        }
        draw_audio_sources(host, canvas);
    }
    if (host.game_camera != ~u64{0} || host.anchored_identity == 0 || host.layout.empty()) {
        return;
    }
    const render::GizmoAnchor anchor = anchor_of(host);
    Vec2 marker{0.0F, 0.0F};
    if (project_to_pixel(host.view, anchor.pivot, marker)) {
        draw_selection_marker(canvas, marker.x, marker.y, 26.0F);
    }
    // Rebuild for this frame's camera before drawing and publishing the same handles.
    host.layout =
        render::build_gizmo_layout(host.view, anchor, host.intent.mode, host.layout.frame_id);
    draw_gizmo(canvas, host.layout, render::GizmoHandle::Count);
}

#if defined(CY_EDITOR_HAS_ANIMATION)
/// Advance a playing animation preview by the time this frame covers, and hand the frame the pose
/// the engine evaluated — or nothing, once the panel stops previewing.
[[nodiscard]] bool pose_animation_preview(Host& host, f32 time_seconds) noexcept {
    editor::AnimationPreview* preview = host.animation;
    if (preview == nullptr) {
        return true;
    }
    const f32 seconds = host.animation_time < 0.0F ? 0.0F : time_seconds - host.animation_time;
    host.animation_time = time_seconds;
    if (Status ticked = preview->tick(seconds); !ticked) {
        report("animation preview", ticked.error());
        return false;
    }
    if (!preview->state().active || !host.authored_frame->skinned_preview_supported()) {
        return static_cast<bool>(host.authored_frame->set_skinned_preview(nullptr));
    }
    const editor::AnimationPreviewMesh& mesh = preview->mesh();
    SkinnedPreview drawn;
    drawn.mesh_identity = preview->mesh_generation();
    drawn.positions = mesh.positions.span();
    drawn.normals = mesh.normals.span();
    drawn.joints = mesh.joints.span();
    drawn.weights = mesh.weights.span();
    drawn.indices = mesh.indices.span();
    drawn.matrices = preview->skinning_matrices();
    if (Status posed = host.authored_frame->set_skinned_preview(&drawn); !posed) {
        report("animation preview", posed.error());
        return false;
    }
    return true;
}
#endif

/// Say which objects are drawn magenta, and why, when that changes.
void report_material_problems(Host& host) {
    const Span<const MaterialProblem> problems = host.authored_frame->material_problems();
    if (std::ranges::equal(problems, host.material_problems)) {
        return;
    }
    host.material_problems.assign(problems.begin(), problems.end());
    for (const MaterialProblem& problem : problems) {
        std::fprintf(stderr, "%s: material: '%s' cannot be drawn with %s: %s\n", kTag,
                     problem.object.c_str(), problem.material.c_str(), problem.reason);
    }
    if (problems.empty()) {
        std::fprintf(stderr, "%s: material: every object draws with its own again\n", kTag);
    }
}

/// Name each light that goes without a shadow map, the first time it does.
void report_unshadowed_spots(Host& host) {
    const Span<const UnshadowedSpot> spots = host.authored_frame->unshadowed_spots();
    for (; host.unshadowed_spots_named < spots.size(); ++host.unshadowed_spots_named) {
        std::fprintf(stderr, "%s: light: '%s' casts no shadow: %s\n", kTag,
                     spots[host.unshadowed_spots_named].object.c_str(),
                     unshadowed_reason(spots[host.unshadowed_spots_named]));
    }
}

[[nodiscard]] bool render_frame_texels(Host& host, f32 time_seconds,
                                       Span<const u32>& texels) noexcept {
    if (host.authored_frame != nullptr) {
#if defined(CY_EDITOR_HAS_ANIMATION)
        if (!pose_animation_preview(host, time_seconds)) {
            return false;
        }
#endif
#if defined(CY_EDITOR_WINDOW_HAS_VFX)
        if (host.scene_vfx != nullptr) {
            const f32 seconds =
                host.options.rate > 0.0 ? 1.0F / static_cast<f32>(host.options.rate) : 1.0F / 60.0F;
            if (Status stepped = host.scene_vfx->step(host.view_world->world(), seconds);
                !stepped) {
                report("scene VFX", stepped.error());
                return false;
            }
        }
#endif
#if defined(CY_EDITOR_HAS_ANIMATION)
        const game_backend::PoseViewer viewer{
            Vec3{static_cast<f32>(host.camera.position[0]),
                 static_cast<f32>(host.camera.position[1]),
                 static_cast<f32>(host.camera.position[2])},
            terrain::pixels_per_radian(host.authored_frame->height(), host.camera.fov_y_radians)};
        host.authored_frame->set_animated_nodes(
            host.play_animation != nullptr
                ? host.play_animation->posed_for(host.view_world->world(), viewer,
                                                 host.authored_frame->hidden_nodes())
                : Span<const AnimatedNode>());
#endif
        host.authored_frame->set_playing(host.play != nullptr &&
                                         host.play->state() != gameplay::PlayState::Editing);
        const editor::TerrainPreview* terrain =
            editor::MaterialService::terrain_preview(host.material_session);
        if (Status drawn = host.authored_frame->set_terrain(
                terrain != nullptr ? terrain->snapshot() : nullptr,
                terrain != nullptr ? terrain->region().extent : 0.0F,
                terrain != nullptr ? terrain->generation() : 0);
            !drawn) {
            report("editor terrain", drawn.error());
            return false;
        }
        const editor::FoliagePreview* foliage =
            editor::MaterialService::foliage_preview(host.material_session);
        if (Status drawn = host.authored_frame->set_foliage(
                foliage != nullptr ? &foliage->painted() : nullptr,
                foliage != nullptr ? foliage->keys() : Span<const std::string>());
            !drawn) {
            report("editor foliage", drawn.error());
            return false;
        }
        if (Status taken = host.authored_frame->take_up_imports(); !taken) {
            report("imported assets", taken.error());
        }
        if (Status frame = host.authored_frame->render(
                host.view_world->world(), host.camera, host.game_camera == ~u64{0},
                host.material_service->vfx_preview_world(host.material_session), time_seconds
#if defined(CY_EDITOR_WINDOW_HAS_VFX)
                ,
                host.scene_vfx != nullptr ? host.scene_vfx->world() : nullptr
#endif
            );
            !frame) {
            report("authored frame", frame.error());
            return false;
        }
        report_material_problems(host);
        report_unshadowed_spots(host);
        texels = host.authored_frame->pixels();
    } else {
#if defined(CY_EDITOR_MATERIAL_RUNTIME) && CY_EDITOR_MATERIAL_RUNTIME
        if (Status prepared = host.material_runtime->prepare_frame(host.camera); !prepared) {
            report("material wind field", prepared.error());
            return false;
        }
#endif
        host.renderer->set_time_seconds(time_seconds);
        const Expected<first_light::FrameReport, Error> frame =
            host.renderer->render(*host.scene, host.camera);
        if (!frame) {
            report("frame", frame.error());
            return false;
        }
        texels = host.renderer->color_texels();
    }
    return true;
}

/// What `navigation.point.pick` and `illumination.report` resolve a pixel of frame `frame`
/// against.
void remember_navigation_frame(Host& host, u64 frame) {
    if (host.nav_source != nullptr) {
        host.nav_source->record_frame(frame, host.view, eye_of(host.camera));
    }
    if (host.gi_source != nullptr) {
        host.gi_source->record_frame(frame, host.view, eye_of(host.camera));
    }
}

/// THE GI, ON THE DEVICE (#35, the live half). A world whose "Global Illumination" node admits the
/// dynamic GI has its frame lit by the engine's `GpuGiFrame` over the preview's system, which
/// advances one frame from this camera first; the view the viewport asked for is drawn by the
/// device in the same frame. A device that cannot run the GI, or a view it cannot draw for this
/// system, falls back to the processor's view at a quarter of the frame's resolution — the path
/// that was the only one before.
void prepare_gi(Host& host) noexcept {
    if (host.authored_frame == nullptr) {
        return;
    }
    constexpr u32 kGiViewDivisor = 4;
    const bool gi_view =
        host.gi_source != nullptr && host.game_camera == ~u64{0} &&
        rendering::gi::gi_debug_view_from_name(render::debug_view_mode_name(host.debug_view)) !=
            rendering::gi::GiDebugView::Count;
    const bool lit = host.gi_source != nullptr && host.gi_source->lights_frame();
    if (host.gi_source != nullptr) {
        // The GI's sky is the frame's own ambient — the Editor view's studio fill included — so
        // the GI that replaces it lights an open surface as it did.
        host.gi_source->set_sky_radiance(
            host.authored_frame->ambient_radiance(host.game_camera == ~u64{0}));
    }
    if (host.gi_source != nullptr && host.play != nullptr &&
        host.play->state() != gameplay::PlayState::Editing) {
        // What is drawn of the world that plays is what lights it, in the same frame.
        (void)host.gi_source->follow(host.authored_frame->hidden_nodes());
        // And what the game has said of it holds before it is lit.
        if (AuthoredGi now; host.gi_play != nullptr && host.gi_source->current(now)) {
            keep_play_illumination(host, &now);
        }
    }
    AuthoredGi gi;
    bool device = (gi_view || lit) && host.authored_frame->global_illumination_supported() &&
                  host.gi_source->advance(eye_of(host.camera), gi);
    if (device) {
        gi.composite = lit;
        if (Status bound = host.authored_frame->set_global_illumination(&gi); !bound) {
            report("gi", bound.error());
            device = false;
        }
    }
    if (!device) {
        (void)host.authored_frame->set_global_illumination(nullptr);
    }
    keep_play_illumination(host, device ? &gi : nullptr);
    if (!gi_view) {
        (void)host.authored_frame->set_device_gi_view(render::DebugViewMode::Off);
        (void)host.authored_frame->set_gi_overlay(render::DebugViewMode::Off, {}, 0, 0);
        return;
    }
    if (device && host.authored_frame->set_device_gi_view(host.debug_view).has_value()) {
        (void)host.authored_frame->set_gi_overlay(render::DebugViewMode::Off, {}, 0, 0);
        return;
    }
    if (Status drawn = host.gi_source->render_view(host.debug_view, host.view, eye_of(host.camera),
                                                   host.options.width, host.options.height,
                                                   kGiViewDivisor, host.gi_texels);
        !drawn) {
        report("gi view", drawn.error());
    } else if (Status set = host.authored_frame->set_gi_overlay(
                   host.debug_view, host.gi_texels.span(), host.options.width, host.options.height);
               !set) {
        report("gi view", set.error());
    }
}

/// While the viewport looks through the game and a behaviour drives the camera, the picture is the
/// behaviour's: the camera a player of the packaged world has.
void follow_play_camera(Host& host) noexcept {
    const camera::EvaluatedCamera* driven = host.game_camera != ~u64{0} && host.scripts != nullptr
                                                ? host.scripts->game().camera()
                                                : nullptr;
    if (driven == nullptr) {
        return;
    }
    host.camera.position[0] = static_cast<f64>(driven->pose.translation.x);
    host.camera.position[1] = static_cast<f64>(driven->pose.translation.y);
    host.camera.position[2] = static_cast<f64>(driven->pose.translation.z);
    host.camera.forward = driven->pose.forward();
    host.camera.up = driven->pose.up();
    host.camera.fov_y_radians = driven->lens.vertical_fov_radians();
    host.camera.near_plane = driven->lens.gameplay.near_plane;
    host.view = view_of(host.camera, host.options.width, host.options.height);
    if (host.authored_frame != nullptr) {
        host.authored_frame->look_through(driven_camera(*driven));
    }
    if (!host.play_shown) {
        host.play_shown = true;
        std::fprintf(stderr, "%s: the Game view shows the game's camera\n", kTag);
    }
}

/// What a behaviour marked, and the game's interface where the picture is the game's.
void show_game(Host& host) noexcept {
    if (host.scripts == nullptr || host.overlays == nullptr) {
        return;
    }
    if (Status shown = host.overlays->show(host.scripts->game(), host.game_camera != ~u64{0});
        !shown) {
        report("selection marks", shown.error());
    }
}

/// Render one frame, composite the gizmo into it, and publish it.
[[nodiscard]] bool publish_frame(Host& host, f32 phase, f32 time_seconds) noexcept {
    host.camera = host.editor_camera ? host.asked_camera : host.scene->camera_at(phase);
    if (host.authored_frame != nullptr) {
        host.authored_frame->look_through(host.game_camera);
        const bool game = host.game_camera != ~u64{0};
        host.authored_frame->see_as(game ? std::optional<u64>(host.game_camera) : std::nullopt);
    }
    if (host.game_camera != ~u64{0} && host.authored_frame != nullptr) {
        (void)AuthoredFrame::scene_camera(host.view_world->world(), host.game_camera, host.camera);
    }
    host.view = view_of(host.camera, host.options.width, host.options.height);

    // THE WORLD BECOMES THE FRAME, here, once, every frame. Everything the editor committed since
    // the last frame is already in the world — `serve_editor` ran first in this same iteration —
    // so a change and the frame that shows it are one pass of this loop apart, which is what task
    // 1.3 measures rather than assumes.
    // ONE FIXED STEP OF THE PLAY SESSION, BEFORE THE WORLD BECOMES THE FRAME. The session writes
    // the simulated placements back into the authored world, so the presentation below draws the
    // simulation without knowing a session exists — and when nothing is playing, `tick()` succeeds
    // and does nothing, which is why there is no state check here.
    if (host.play != nullptr) {
        start_play_over(host);
        if (Status stepped = host.play->tick(); !stepped) {
            report("play", stepped.error());
        } else if (host.play->state() == gameplay::PlayState::Playing) {
            host.play_ticks += 1;
        }
    }
    follow_play_camera(host);
    show_game(host);

    if (host.view_world->loaded()) {
        if (host.authored_frame != nullptr) {
            (void)host.view_world->present_authored();
        } else {
            (void)host.view_world->present(*host.scene);
        }
    }
    // The mix follows the frame: what it covered, heard from the camera it was rendered from.
    const f32 audio_seconds = host.audio_time < 0.0F ? 0.0F : time_seconds - host.audio_time;
    host.audio_time = time_seconds;
    host.audio->frame(std::clamp(audio_seconds, 0.0F, 0.25F), host.camera);

    prepare_gi(host);
    Span<const u32> texels;
    if (!render_frame_texels(host, time_seconds, texels)) {
        return false;
    }
    if (texels.empty()) {
        report("readback", Error{ErrorCode::Unavailable, "the renderer read back no pixels"});
        return false;
    }
    if (host.authored_frame != nullptr) {
        if (Status published =
                host.authored_frame->publish(host.camera, host.instances, host.draws);
            !published) {
            report("pick records", published.error());
        }
    }

    viewport::FrameStaging staging = host.publisher->begin_frame();
    if (!staging.valid()) {
        return true;  // the ring is full; the frame is this runtime's to drop
    }
    const usize bytes = static_cast<usize>(staging.width) * staging.height * 4U;
    std::memcpy(staging.pixels, texels.data(), bytes);

    // The gizmo, drawn from the layout that was published for the frame the editor is showing. It
    // is the SAME layout, not a second computation: what a person aims at and what the editor
    // hit-tests came out of one call to `build_gizmo_layout`.
    const Canvas canvas{staging.pixels, staging.width, staging.height};
    draw_frame_overlays(host, canvas);

    const Expected<u64, Error> published = host.publisher->publish();
    if (!published) {
        report("publish", published.error());
        return false;
    }
    // AND THE CONTROL HALF, with the frame the pixel half just announced. The two carry the same
    // identity on purpose: `editor-viewport-and-gizmos` requires the transport to carry "the
    // frame's view state and identifiers … so that picking, gizmo interaction, and overlay
    // alignment are correct for the frame actually presented", and a control record whose number
    // did not match the image's would be a second answer to which frame is on screen.
    const u64 produced_micros = monotonic_nanos() / 1000ULL;
    if (Expected<render::ViewportFrameId, Error> recorded =
            host.transport.publish(host.view, produced_micros, render::TextureHandle{});
        !recorded) {
        report("transport", recorded.error());
    }
    host.layout.frame_id = *published;
    host.published_frame = *published;
    remember_navigation_frame(host, *published);
    PickFrame pick_frame;
    pick_frame.identity = *published;
    pick_frame.view = host.view;
    pick_frame.camera = host.camera;
    pick_frame.editor_view = host.game_camera == ~u64{0} && host.authored_frame != nullptr;
    pick_frame.instances.assign(host.instances.span().begin(), host.instances.span().end());
    pick_frame.draws.assign(host.draws.span().begin(), host.draws.span().end());
    if (host.authored_frame != nullptr) {
        const auto lights = host.authored_frame->light_markers();
        const auto cameras = host.authored_frame->camera_markers();
        pick_frame.lights.assign(lights.begin(), lights.end());
        pick_frame.cameras.assign(cameras.begin(), cameras.end());
        const auto decals = host.authored_frame->effects().decals().authored();
        pick_frame.decals.assign(decals.begin(), decals.end());
        pick_frame.emitters = host.audio->markers(host.view_world->world());
    }
    host.pick_frames.push_back(std::move(pick_frame));
    if (host.pick_frames.size() > 64) {
        host.pick_frames.pop_front();
    }
    host.frames_published += 1;
    // TASK 1.3'S NUMBER, taken here because this is where the change actually reached a viewer.
    if (host.change_pending) {
        const u64 frames = host.frames_published - 1 - host.change_at_frame;
        const u64 micros = (monotonic_nanos() / 1000ULL) - host.change_at_micros;
        host.worst_frames_to_visible = math::max(host.worst_frames_to_visible, frames);
        host.worst_micros_to_visible = math::max(host.worst_micros_to_visible, micros);
        host.changes_measured += 1;
        host.change_pending = false;
    }
    return true;
}

}  // namespace

/// Everything the run measured, printed once at the end.
///
/// PRINTED RATHER THAN LOGGED PER EVENT, because the numbers a reader needs are differences: "0
/// gizmos answered" needs to be readable beside "1243 gizmo intents received" to say whether the
/// editor asked and the runtime refused, or whether nothing arrived at all. That distinction is two
/// very different places to look, and it cost M7 an afternoon.
void print_report(const Host& host, const WorldView& view_world,
                  const runtime::EditorBridge& bridge, u64 started) noexcept {
    const render::ViewportPacing& pacing = host.transport.pacing();
    std::fprintf(stdout,
                 "%s: pacing    %llu published, %llu late, mean interval %u us, worst %u us\n",
                 kTag, static_cast<unsigned long long>(pacing.published),
                 static_cast<unsigned long long>(pacing.late), pacing.mean_interval_micros,
                 pacing.worst_interval_micros);

    const viewport::PublisherStatistics& statistics = host.publisher->statistics();
    const f64 seconds = static_cast<f64>(monotonic_nanos() - started) / 1'000'000'000.0;
    std::fprintf(stdout,
                 "%s: published %llu frames in %.2f s = %.1f fps, dropped %llu on a full ring, "
                 "%llu vetoed; %llu gizmo(s) answered, %llu move(s) applied; %llu us of host "
                 "copy\n",
                 kTag, static_cast<unsigned long long>(statistics.published), seconds,
                 seconds > 0.0 ? static_cast<double>(statistics.published) / seconds : 0.0,
                 static_cast<unsigned long long>(statistics.dropped_full_ring),
                 static_cast<unsigned long long>(statistics.vetoed),
                 static_cast<unsigned long long>(host.gizmos_answered),
                 static_cast<unsigned long long>(host.moves_applied),
                 static_cast<unsigned long long>(statistics.upload_micros));
    // TASK 1.1, 1.3 AND 1.4, AS THREE NUMBERS A READER CAN CHECK. "0 frames" is the claim
    // that a change is visible in the frame the transaction commits; "n created" is the claim
    // that an entity the editor made exists here; "n candidate(s)" is the claim that a pick
    // resolved against what was drawn rather than being refused by name.
    if (view_world.loaded()) {
        std::fprintf(stdout,
                     "%s: world     %llu node(s) presented, %llu overflowed; "
                     "%llu transaction(s), %llu field(s) applied, %llu created, %llu deleted\n",
                     kTag, static_cast<unsigned long long>(view_world.presented()),
                     static_cast<unsigned long long>(view_world.overflowed()),
                     static_cast<unsigned long long>(host.transactions_applied),
                     static_cast<unsigned long long>(host.moves_applied),
                     static_cast<unsigned long long>(host.nodes_created),
                     static_cast<unsigned long long>(host.nodes_deleted));
        std::fprintf(stdout,
                     "%s: same-frame %llu change(s) measured, worst %llu frame(s) and %llu us "
                     "from commit to the frame that carried it\n",
                     kTag, static_cast<unsigned long long>(host.changes_measured),
                     static_cast<unsigned long long>(host.worst_frames_to_visible),
                     static_cast<unsigned long long>(host.worst_micros_to_visible));
        std::fprintf(stdout, "%s: picking   %llu answered, %llu candidate(s) reported\n", kTag,
                     static_cast<unsigned long long>(host.picks_answered),
                     static_cast<unsigned long long>(host.pick_candidates));
        // TASKS 5.1 AND 5.2, AS THREE NUMBERS AND A WORD. "n session(s)" is the claim that pressing
        // play reached this runtime at all; "n tick(s)" is the claim that it simulated rather than
        // sat in a mode; and "document identical" is the claim that stopping put the authored world
        // back byte for byte — which is the one a play session that left residue would fail.
        std::fprintf(stdout,
                     "%s: play      %llu session(s), %llu tick(s), %llu bodies, document %s\n",
                     kTag, static_cast<unsigned long long>(host.play_sessions),
                     static_cast<unsigned long long>(host.play_ticks),
                     static_cast<unsigned long long>(host.play_bodies),
                     host.play_restored_exactly ? "identical after every stop"
                                                : "REBUILT FROM THE SNAPSHOT — see task 5.2");
        std::fprintf(stdout, "%s: trunks    %u bodies of painted trees\n", kTag, host.play_trunks);
        std::fprintf(stdout,
                     "%s: physics   overlays 0x%02x, %llu segment(s) drawn, %llu joint gizmo "
                     "frame(s)\n",
                     kTag, host.physics_overlays,
                     static_cast<unsigned long long>(host.physics_segments),
                     static_cast<unsigned long long>(host.joint_gizmos));
    }
    std::fprintf(stdout,
                 "%s: editor    %llu connection(s); hello %llu, ping %llu, gizmo-intent %llu, "
                 "apply %llu, pick %llu, play %llu, play-input %llu, unknown %llu\n",
                 kTag, static_cast<unsigned long long>(bridge.connections()),
                 static_cast<unsigned long long>(
                     host.received[static_cast<usize>(runtime::EditorMessage::Hello)]),
                 static_cast<unsigned long long>(
                     host.received[static_cast<usize>(runtime::EditorMessage::Ping)]),
                 static_cast<unsigned long long>(
                     host.received[static_cast<usize>(runtime::EditorMessage::GizmoIntent)]),
                 static_cast<unsigned long long>(
                     host.received[static_cast<usize>(runtime::EditorMessage::Apply)]),
                 static_cast<unsigned long long>(
                     host.received[static_cast<usize>(runtime::EditorMessage::Pick)]),
                 static_cast<unsigned long long>(
                     host.received[static_cast<usize>(runtime::EditorMessage::Play)]),
                 static_cast<unsigned long long>(
                     host.received[static_cast<usize>(runtime::EditorMessage::PlayInput)]),
                 static_cast<unsigned long long>(host.unknown_messages));
    if (host.asked_width > 0 && host.asked_height > 0) {
        std::fprintf(stdout, "%s: viewport  latest requested extent %ux%u\n", kTag,
                     host.asked_width, host.asked_height);
    }
}

int run_host_loop(Host& host, const Options& options, u64 started) {
    const u64 interval_nanos =
        (options.rate > 0.0) ? static_cast<u64>(1'000'000'000.0 / options.rate) : 0;
    u64 next_due = started;
    while (g_stop == 0) {
        const u64 now = monotonic_nanos();
        const f64 elapsed = static_cast<f64>(now - started) / 1'000'000'000.0;
        if (options.seconds > 0.0 && elapsed > options.seconds) {
            break;
        }
        if (options.frames > 0 && host.frames_published >= options.frames) {
            break;
        }
        if (interval_nanos > 0 && now < next_due) {
            const u64 remaining = next_due - now;
            timespec sleep{static_cast<time_t>(remaining / 1'000'000'000ULL),
                           static_cast<long>(remaining % 1'000'000'000ULL)};
            (void)::nanosleep(&sleep, nullptr);
        }
        // A run that fell behind starts its next interval from now, not a stale deadline.
        const u64 base = (next_due > now) ? next_due : now;
        next_due = ((interval_nanos > 0) ? base : now) + interval_nanos;

        host.publisher->service();
        serve_editor(host);
        drain_service(host);
        const f32 phase = static_cast<f32>(elapsed * options.orbit);
        if (!publish_frame(host, phase - std::floor(phase), static_cast<f32>(elapsed))) {
            return 1;
        }
    }
    return 0;
}

/// The composite's routes: MaterialService keeps every prefix it served alone, and navigation
/// joins.
[[nodiscard]] Status route_services(editor::CompositeEditorService& composite,
                                    editor::MaterialService& material,
                                    editor::NavigationService& navigation,
                                    editor::IlluminationService& illumination,
                                    abi::EditorServiceBackend* ui) noexcept {
    for (const std::string_view prefix : editor::kMaterialServicePrefixes) {
        if (Status routed = composite.route(prefix, material); !routed) {
            return routed;
        }
    }
    if (Status routed = composite.route("navigation.", navigation); !routed) {
        return routed;
    }
    if (Status routed = composite.route("illumination.", illumination); !routed) {
        return routed;
    }
    // The UI layout editor's canvas (#29): `ui.*`, drawn by the engine without a device.
    return ui == nullptr ? ok() : composite.route("ui.", *ui);
}

/// The one session every editor request is served in, or null after saying why there is none.
[[nodiscard]] CyServiceSession open_services(editor::CompositeEditorService& composite,
                                             editor::MaterialService& material,
                                             editor::NavigationService& navigation,
                                             editor::IlluminationService& illumination,
                                             abi::EditorServiceBackend* ui) noexcept {
    if (Status routed = route_services(composite, material, navigation, illumination, ui);
        !routed) {
        report("editor service", routed.error());
        return nullptr;
    }
    CyServiceSession session = nullptr;
    if (composite.open(&session) != CY_RESULT_OK) {
        report("editor service",
               Error{ErrorCode::OutOfMemory, "the editor service session could not be created"});
        return nullptr;
    }
    return session;
}

/// Hands the host its navigation seam and driver once there is a session to drive them through. A
/// world opened with a recorded bake shows it from the first frame: the driver asks the service to
/// reload that sidecar.
void attach_navigation(Host& host, AuthoredNavigationSource& source,
                       NavigationDriver& driver) noexcept {
    if (host.service_session == nullptr) {
        return;
    }
    host.nav_source = &source;
    host.nav_driver = &driver;
    note_navigation_change(host);
}

struct PlaySetup {
    const char* backend = "none";
    physics::PhysicsServer* server = nullptr;
    UniquePtr<gameplay::PlaySession> session;
};

void start_play_session(Allocator& allocator, const Options& options, WorldView& world,
                        PlaySetup& play) {
    if (!world.loaded()) {
        return;
    }
    play.server = create_physics(allocator, options.physics, play.backend);
    if (play.server == nullptr) {
        report("physics", Error{ErrorCode::Unavailable,
                                "no physics backend could be created; play is unavailable"});
    } else {
        Expected<UniquePtr<gameplay::PlaySession>, Error> made =
            make_unique<gameplay::PlaySession>(allocator, allocator, world.world());
        if (!made) {
            report("play", made.error());
        } else {
            play.session = std::move(*made);
        }
    }
    std::fprintf(stdout, "%s: play     backend=%s, session=%s\n", kTag, play.backend,
                 play.session ? "ready" : "unavailable");
}

int main(int argc, char** argv) {
    (void)std::signal(SIGPIPE, SIG_IGN);
    (void)std::signal(SIGTERM, on_signal);
    (void)std::signal(SIGINT, on_signal);

    const Options options = parse(argc, argv);
    Allocator& allocator = system_allocator(MemoryDomain::Gpu);

    (void)rhi::null::register_null_backend();
#if defined(__APPLE__)
    (void)rhi::metal::register_metal_backend();
    constexpr const char* kViewportBackend = "metal";
#else
    (void)rhi::vulkan::register_vulkan_backend();
    constexpr const char* kViewportBackend = "vulkan";
#endif

    rhi::DeviceDescription description;
    description.application_name = "cy_editor_window_runtime";
    description.enable_validation = options.validation;
    description.enable_synchronisation_validation = options.validation;
    rhi::BackendSelection selection;
    // The native backend BY NAME, not the default. A fall-back to null here would produce a
    // process that starts, publishes nothing and reports success — which is the shape of failure
    // this milestone exists to stop, so it is refused instead.
    const Expected<rhi::Device*, Error> device =
        rhi::create_device(allocator, kViewportBackend, description, selection);
    if (!device) {
        report("device", device.error());
        return 1;
    }
    DeviceOwner device_owner{allocator, device.value()};
    const std::string pipelines = pipeline_store_path();
    if (Status loaded = cy::play::load_pipelines(**device, pipelines); !loaded) {
        report("kept pipelines", loaded.error());
    }
    std::fprintf(stdout, "%s: device   backend=%s\n", kTag,
                 selection.selected != nullptr ? selection.selected : "(none)");

    // The first-light scene remains the no-world fixture and supplies a fallback camera.
    // Authored worlds use FrameAssembly and do not borrow its fixed box slots.
    first_light::SceneDescription scene_description;
    scene_description.box_count = 6;
    scene_description.sun_shadows = true;
    first_light::Scene scene(allocator);
    if (Status built = scene.build(scene_description); !built) {
        report("scene", built.error());
        return 1;
    }

    reflect::TypeRegistry registry;
    WorldView view_world(allocator);
    if (Status opened = open_world(options, registry, view_world); !opened) {
        report("world", opened.error());
        return 1;
    }

    first_light::RendererOptions renderer_options;
    renderer_options.width = options.width;
    renderer_options.height = options.height;
    renderer_options.readback = true;

    int exit_code = 0;
    {
        first_light::Renderer renderer(allocator, *device.value());
        if (!view_world.loaded()) {
            if (Status prepared = renderer.prepare(scene, renderer_options); !prepared) {
                report("renderer", prepared.error());
                return 1;
            }
        }
        AuthoredFrame authored_frame(allocator, *device.value());
        GameOverlays overlays(allocator);
#if defined(CY_EDITOR_WINDOW_HAS_VFX)
        SceneVfxRuntime scene_vfx(allocator, options.project, &compile_effect_system);
#endif
        if (view_world.loaded()) {
            if (Status prepared =
                    authored_frame.initialize(options.width, options.height, options.project);
                !prepared) {
                report("authored frame", prepared.error());
                return 1;
            }
            if (Status added = overlays.add_to(authored_frame); !added) {
                report("the game's overlays", added.error());
                return 1;
            }
            if (Status prepared = authored_frame.prepare_world(view_world.world()); !prepared) {
                report("authored scene", prepared.error());
                return 1;
            }
#if defined(__linux__)
            // From here on there is a picture to keep moving. Elsewhere a thread's stack is too
            // small for the shader compiler, and an edit waits for it.
            authored_frame.compile_materials_in_background(true);
#endif
#if defined(CY_EDITOR_WINDOW_HAS_VFX)
            if (Status initialized = scene_vfx.initialize(); !initialized) {
                report("scene VFX", initialized.error());
                return 1;
            }
            if (Status loaded = scene_vfx.load(view_world.world()); !loaded) {
                report("scene VFX", loaded.error());
                return 1;
            }
#endif
        }

        viewport::PublisherOptions publisher_options;
        publisher_options.socket_path = options.socket;
        publisher_options.width = options.width;
        publisher_options.height = options.height;
        publisher_options.buffers = options.buffers;
        publisher_options.adapter = options.adapter;
        publisher_options.validation = options.validation;
        Expected<UniquePtr<viewport::Publisher>, Error> publisher =
            viewport::Publisher::create(publisher_options);
        if (!publisher) {
            report("publisher", publisher.error());
            return 1;
        }
        if (const char* advisory = viewport::ring_advisory(options.buffers); advisory != nullptr) {
            std::fprintf(stderr, "%s: warning: %s\n", kTag, advisory);
        }
        std::fprintf(stdout, "%s: publisher %s  %ux%u  %u image(s)  modifier 0x%llx  on %s\n", kTag,
                     options.socket, options.width, options.height, options.buffers,
                     static_cast<unsigned long long>(publisher->get()->modifier()),
                     publisher->get()->adapter_name());

        runtime::EditorBridge bridge;
        if (options.host[0] != '\0') {
            if (Status listening = bridge.listen(options.host); !listening) {
                report("bridge", listening.error());
                return 1;
            }
            std::fprintf(stdout, "%s: bridge   %s\n", kTag, options.host);
        }

        // THE PLAY SESSION AND ITS SOLVER, created only when there is a world to play. Both are
        // owned here, outside the loop, and destroyed after it in the order task 4.4 is about: the
        // session lets its bodies and its physics world go, and only then does the server go.
        PlaySetup play;
        start_play_session(allocator, options, view_world, play);

        // Before the scripts that borrow its Swift adapter, so it is destroyed after them.
        SceneAudio audio(allocator, options.project, options.audio);
        if (Status sounding = audio.initialize(); !sounding) {
            report("audio", sounding.error());
            return 1;
        }
        std::fprintf(stdout, "%s: audio    backend=%s\n", kTag, audio.backend());

        Host host;
        ScriptRuntime scripts(allocator, options.project);
        GraphRuntime graphs(allocator, options.project);
        scripts.bind_audio(&audio.authoring()->adapter());
#if defined(CY_EDITOR_WINDOW_HAS_VFX)
        scripts.bind_scene_vfx(view_world.loaded() ? &scene_vfx : nullptr);
#endif
#if defined(CY_EDITOR_MATERIAL_RUNTIME) && CY_EDITOR_MATERIAL_RUNTIME
        MetalMaterialRuntime material_runtime(allocator, renderer, view_world);
        HostedMaterialPreview authored_preview(view_world.loaded() ? &authored_frame : nullptr,
                                               view_world.loaded() ? nullptr : &material_runtime);
        // AuthoredFrame owns the scene pipeline; the first-light renderer owns the no-world mesh.
        editor::MaterialService editor_service(
            allocator, view_world.loaded() ? nullptr : &material_runtime, &authored_preview);
#else
        HostedMaterialPreview authored_preview(view_world.loaded() ? &authored_frame : nullptr,
                                               nullptr);
        editor::MaterialService editor_service(allocator, nullptr,
                                               view_world.loaded() ? &authored_preview : nullptr);
#endif
        // Issue #28: navigation authoring beside the material and VFX editors, behind one binding.
        AuthoredNavigationSource nav_source(allocator, options.project);
        nav_source.bind(view_world.loaded() ? &view_world.world() : nullptr);
        editor::NavigationService navigation_service(allocator, &nav_source);
        // Issue #35: the world's GI, for the viewport's GI views and the lighting panel's report.
        AuthoredIllumination gi_source(allocator, options.project);
        gi_source.bind(view_world.loaded() ? &view_world.world() : nullptr);
        editor::IlluminationService illumination_service(allocator, &gi_source);
        editor_service.set_audio(audio.authoring());
        editor_service.set_scripts(&graphs);
        // A Swift behaviour's exports for the inspector, from the project's built module (1.22).
        editor_service.set_behaviours(&scripts);
#if defined(CY_EDITOR_HAS_ANIMATION)
        // The animation panel's character (#29). Previewed only where a world is drawn, and only on
        // a frame with skinned pipelines; elsewhere `animation.preview.set` is refused by name.
        // A project's own characters are read from its cooked assets, which the bake reads too:
        // a graph is baked into the rigs Play loads whether or not a preview can be drawn.
        ProjectAnimationAssets animation_assets(allocator, options.project);
        editor::AnimationPreview animation(allocator);
        if (Status built = animation.initialize(); !built) {
            report("animation preview", built.error());
            return 1;
        }
        animation.set_source(&animation_assets);
        const bool previewable = view_world.loaded() && authored_frame.skinned_preview_supported();
        editor_service.set_animation(previewable ? &animation : nullptr);
        host.animation = previewable ? &animation : nullptr;
        editor::AnimationRigBaker animation_baker(allocator, animation_assets);
        editor_service.set_animation_baker(&animation_baker);
        PlayAnimation play_animation(allocator, options.project);
        host.play_animation = &play_animation;
#endif
        editor::CompositeEditorService composite_service(allocator);
#if defined(CY_EDITOR_HAS_UI_LAYOUT)
        editor::UiLayoutService ui_layout_service(allocator);
        abi::EditorServiceBackend* ui_service = &ui_layout_service;
#else
        abi::EditorServiceBackend* ui_service = nullptr;
#endif
        CyServiceSession service_session =
            open_services(composite_service, editor_service, navigation_service,
                          illumination_service, ui_service);
        NavigationDriver nav_driver(composite_service, service_session);
        host.options = options;
        host.authored_frame = view_world.loaded() ? &authored_frame : nullptr;
#if defined(CY_EDITOR_WINDOW_HAS_VFX)
        host.scene_vfx = view_world.loaded() ? &scene_vfx : nullptr;
#endif
        host.scene = &scene;
        host.view_world = &view_world;
        host.play = play.session.get();
        scripts.set_picture(options.width, options.height);
        if (view_world.loaded()) {
            overlays.lend(scripts);
        }
        host.scripts = &scripts;
        host.overlays = &overlays;
        host.graphs = &graphs;
        host.audio = &audio;
        // A graph breakpoint pauses the whole simulation, and Play's audio is part of it.
        graphs.set_hold_listener(
            [](void* user, bool held) noexcept {
                static_cast<Host*>(user)->audio->pause_play(held);
            },
            &host);
        host.physics = play.server;
        host.renderer = &renderer;
#if defined(CY_EDITOR_MATERIAL_RUNTIME) && CY_EDITOR_MATERIAL_RUNTIME
        host.material_runtime = &material_runtime;
#endif
        host.publisher = publisher->get();
        host.bridge = &bridge;
        host.editor_service = &composite_service;
        host.service_session = service_session;
        host.material_service = &editor_service;
        host.material_session = composite_service.child_session(service_session, editor_service);
        nav_source.bind_terrain(host.material_session);
        host.navigation_session =
            composite_service.child_session(service_session, navigation_service);
        host.gi_source = view_world.loaded() ? &gi_source : nullptr;
        attach_navigation(host, nav_source, nav_driver);
        const u64 started = monotonic_nanos();
        exit_code = run_host_loop(host, options, started);
        if (Status kept = cy::play::save_pipelines(**device, pipelines); !kept) {
            report("kept pipelines", kept.error());
        }

        print_report(host, view_world, bridge, started);
        composite_service.close(service_session);
        // The device GI mirrors into the preview's system, which goes before the frame does.
        host.gi_play.reset();
        (void)authored_frame.set_global_illumination(nullptr);

        // THE SESSION BEFORE THE SERVER. A session destroyed after the server it holds a world in
        // would call `destroy_body` on freed memory, which is exactly the shape M5.5's gate found
        // one layer down. `PlaySession::~PlaySession` tears the bridge and the physics world down;
        // it deliberately does NOT stop play, because a destructor that wrote into the authored
        // world would put a restore on a path nobody asked for.
        if (play.session && play.session->state() != gameplay::PlayState::Editing) {
            graphs.stop();
            scripts.stop();
            (void)play.session->stop();
        }
        play.session.reset();
        destroy_physics(allocator, play.server, play.backend);
    }

    return exit_code;
}
