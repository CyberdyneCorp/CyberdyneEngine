#pragma once
// SPDX-License-Identifier: MIT
// The engine's load driver: a save loaded into a streaming world, in the order the specification
// gives, without instantiating the world.
//
// `save-and-persistence` — "The load pipeline":
//
//     read the manifest, validate compatibility, load profile and session scopes, construct the
//     session, load the persistent world index, begin world streaming, apply persistent deltas as
//     cells activate, restore participant and control state, and resume simulation.
//
// and "the entire world SHALL NOT be instantiated before the player sees anything; loading SHALL
// use the same streaming path as normal play". Until M11.e that sequence was assembled by
// samples/06-open-world out of engine pieces; `SaveLoader` is the sequence itself, so a game calls
// one driver and supplies three hooks for the parts only it knows.
//
// WHAT EACH STAGE DOES, AND WHO DOES IT.
//
//   stage                 driver                                       game hook
//   --------------------  -------------------------------------------  ---------------------------
//   ReadManifest          the active generation's manifest; no chunk
//   ValidateCompatibility format, build, content, plugins — named
//   LoadScopes            profile, game-instance, campaign, session
//                         and participant chunks; the world's are not
//                         read
//   ConstructSession                                                   construct_session(scopes)
//   LoadWorldIndex        the world chunks and their journal, into
//                         the world's persistence overlay by
//                         `from_save_overlay` — deltas, not entities
//   BeginStreaming        the overlay handed to `WorldStreaming`       begin_streaming(streaming):
//                                                                      add the player's source
//   StreamInitialCells    `WorldStreaming::tick()` until the cells the
//                         sources need are activated; each cell's
//                         deltas are applied DURING its activation by
//                         `CellActivation` — the normal play path
//   RestoreParticipants                                                restore_participants(saved)
//   Resumed               done; `saved()` is the base the next save
//                         records into
//
// NOTHING HERE PUBLISHES A CELL ITSELF. Every entity that reaches the ECS world gets there through
// `WorldStreaming` and the sources the game added, exactly as in play; the driver only waits for
// streaming to settle. A cell no source needs is never activated, whatever the save holds for it,
// and its deltas wait in the world overlay until a source walks into it.
//
// THE SAVED OVERLAY IS KEPT. `saved()` is the save as loaded, including records the world cannot
// apply — a disabled optional plugin's state among them. A game records its next save into it
// (`to_save_overlay` with `dirty_cells_only`) rather than into an empty overlay, so what this build
// could not read is still in the next save.

#include <cy/core/base/expected.h>
#include <cy/core/base/types.h>
#include <cy/core/memory/allocator.h>
#include <cy/core/memory/array.h>
#include <cy/save/archive.h>
#include <cy/save/container.h>
#include <cy/save/overlay.h>
#include <cy/world/overlay.h>
#include <cy/world/persistence/save_translation.h>
#include <cy/world/streaming.h>

namespace cy::world {

/// The stages, in the order they run. Persistent only in diagnostics; never written to a file.
enum class LoadStage : u8 {
    Idle = 0,
    ReadManifest,
    ValidateCompatibility,
    LoadScopes,
    ConstructSession,
    LoadWorldIndex,
    BeginStreaming,
    StreamInitialCells,
    RestoreParticipants,
    Resumed,
    /// A stage failed; `SaveLoader::report()` names why.
    Failed,
};

[[nodiscard]] const char* load_stage_name(LoadStage stage) noexcept;

/// The parts of a load only the game knows. Every hook may be null, which skips it.
struct LoadHooks {
    void* user = nullptr;
    /// Build the session from the profile, game-instance, campaign, session and participant
    /// fragments. The world scope is not loaded yet.
    Status (*construct_session)(void* user, const save::Overlay& scopes) noexcept = nullptr;
    /// Add the streaming sources the player needs — usually one at the saved position. The world
    /// overlay is already attached to `streaming`.
    Status (*begin_streaming)(void* user, WorldStreaming& streaming) noexcept = nullptr;
    /// Restore participants and control state, with the cells around them already activated.
    Status (*restore_participants)(void* user, const save::Overlay& saved) noexcept = nullptr;
};

/// What a load reads and where it puts it. Every pointer is borrowed and must outlive the loader.
struct LoadRequest {
    save::SaveArchive* archive = nullptr;
    save::LoadPolicy policy;
    SaveTranslation translation;
    WorldStreaming* streaming = nullptr;
    /// The world's persistence overlay. Cleared, filled from the save, and attached to `streaming`.
    PersistenceOverlay* overlay = nullptr;
    StreamingBudget budget;
    /// Ticks `tick()` may spend streaming the initial cells before the load fails as a timeout.
    u32 max_streaming_ticks = 600;
};

/// What the load did, stage by stage.
struct LoadSummary {
    /// The stages in the order they ran. A stage that failed is the last one listed.
    LoadStage stages[static_cast<usize>(LoadStage::Failed) + 1] = {};
    u32 stage_count = 0;

    /// The last stage that ran (the one that failed, on a failed load); `Idle` before any ran.
    [[nodiscard]] LoadStage last_stage() const noexcept {
        constexpr u32 capacity = static_cast<u32>(sizeof(stages) / sizeof(LoadStage));
        if (stage_count == 0 || stage_count > capacity) {
            return LoadStage::Idle;
        }
        return stages[stage_count - 1];
    }
    /// The save's own report: generation, failure, chunks, migrations.
    save::LoadReport save;
    TranslationReport translated;
    /// Streaming ticks spent on the initial cells.
    u32 streaming_ticks = 0;
    /// Cells activated and entities published when play resumed.
    u32 cells_activated = 0;
    u32 entities_published = 0;
};

class SaveLoader {
public:
    explicit SaveLoader(Allocator& allocator) noexcept;

    SaveLoader(const SaveLoader&) = delete;
    SaveLoader& operator=(const SaveLoader&) = delete;

    /// Run every stage up to and including `BeginStreaming`. Fails, naming the stage, when any of
    /// them does; a failed load has applied nothing to the world overlay.
    [[nodiscard]] Status begin(const LoadRequest& request, const LoadHooks& hooks) noexcept;

    /// One streaming tick while the initial cells come in; once they have, restore participants and
    /// resume. Returns the stage reached. Call it once per frame, as the game loop would.
    [[nodiscard]] Expected<LoadStage, Error> tick() noexcept;

    /// `begin()`, then `tick()` until the load resumes or fails. For a loading screen that has
    /// nothing else to draw.
    [[nodiscard]] Status run(const LoadRequest& request, const LoadHooks& hooks) noexcept;

    [[nodiscard]] LoadStage stage() const noexcept { return stage_; }
    [[nodiscard]] const LoadSummary& summary() const noexcept { return summary_; }
    /// The save as loaded. Record the next save into this one.
    [[nodiscard]] save::Overlay& saved() noexcept { return saved_; }
    [[nodiscard]] const save::Overlay& saved() const noexcept { return saved_; }

private:
    void enter(LoadStage stage) noexcept;
    [[nodiscard]] Status failed(Status status) noexcept;
    [[nodiscard]] Status read_manifest() noexcept;
    [[nodiscard]] Status load_scopes() noexcept;
    [[nodiscard]] Status load_world_index() noexcept;
    [[nodiscard]] Status begin_streaming() noexcept;
    [[nodiscard]] Status resume() noexcept;

    LoadRequest request_;
    LoadHooks hooks_;
    LoadStage stage_ = LoadStage::Idle;
    LoadSummary summary_;
    save::Manifest manifest_;
    save::Overlay saved_;
};

}  // namespace cy::world
