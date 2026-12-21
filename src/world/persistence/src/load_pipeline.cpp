// SPDX-License-Identifier: MIT
// The load driver. See load_pipeline.h for the stage table this file walks.

#include <cy/world/persistence/load_pipeline.h>

#include <cy/save/confidentiality.h>

namespace cy::world {
namespace {

/// Every scope but the world: what `LoadScopes` reads before the session exists.
constexpr u32 kSessionScopes =
    save::scope_bit(save::Scope::Profile) | save::scope_bit(save::Scope::GameInstance) |
    save::scope_bit(save::Scope::Campaign) | save::scope_bit(save::Scope::Session) |
    save::scope_bit(save::Scope::Participant);

/// Every cell a source requires is resident with the channels it needs, and every one it wants
/// active is published: the tick had nothing left to do.
bool settled(const TickReport& report) noexcept {
    return report.cells_requested != 0 && report.cells_made_resident == 0 &&
           report.cells_activated == 0 && report.channel_deltas == 0 && report.deferred == 0;
}

}  // namespace

const char* load_stage_name(LoadStage stage) noexcept {
    switch (stage) {
        case LoadStage::Idle:
            return "idle";
        case LoadStage::ReadManifest:
            return "read-manifest";
        case LoadStage::ValidateCompatibility:
            return "validate-compatibility";
        case LoadStage::LoadScopes:
            return "load-scopes";
        case LoadStage::ConstructSession:
            return "construct-session";
        case LoadStage::LoadWorldIndex:
            return "load-world-index";
        case LoadStage::BeginStreaming:
            return "begin-streaming";
        case LoadStage::StreamInitialCells:
            return "stream-initial-cells";
        case LoadStage::RestoreParticipants:
            return "restore-participants";
        case LoadStage::Resumed:
            return "resumed";
        case LoadStage::Failed:
            return "failed";
    }
    return "unknown";
}

SaveLoader::SaveLoader(Allocator& allocator) noexcept : manifest_(allocator), saved_(allocator) {}

void SaveLoader::enter(LoadStage stage) noexcept {
    stage_ = stage;
    if (summary_.stage_count < static_cast<u32>(sizeof(summary_.stages) / sizeof(LoadStage))) {
        summary_.stages[summary_.stage_count++] = stage;
    }
}

Status SaveLoader::failed(Status status) noexcept {
    if (!status) {
        stage_ = LoadStage::Failed;
    }
    return status;
}

Status SaveLoader::read_manifest() noexcept {
    enter(LoadStage::ReadManifest);
    const Expected<u32, Error> active = request_.archive->active_generation();
    if (!active) {
        return make_unexpected(active.error());
    }
    if (*active == 0) {
        return fail(ErrorCode::NotFound, "the save store holds no committed generation");
    }
    if (Status read = request_.archive->read_manifest(*active, manifest_, summary_.save); !read) {
        return read;
    }
    // Checked here, before a single chunk is read, so an incompatible save is refused by name at
    // the stage the specification puts the check at rather than halfway through a decode.
    enter(LoadStage::ValidateCompatibility);
    return save::check_compatibility(manifest_, request_.policy, summary_.save);
}

Status SaveLoader::load_scopes() noexcept {
    enter(LoadStage::LoadScopes);
    save::LoadPolicy scopes = request_.policy;
    scopes.scopes = kSessionScopes;
    // `load` rather than `load_generation`: a newest generation that fails verification falls back
    // to an older one here, and the world index below is read from whichever generation this was.
    return request_.archive->load(scopes, saved_, summary_.save);
}

Status SaveLoader::load_world_index() noexcept {
    enter(LoadStage::LoadWorldIndex);
    save::LoadPolicy world = request_.policy;
    world.scopes = save::scope_bit(save::Scope::World);
    save::LoadReport report;
    report.generations_skipped = summary_.save.generations_skipped;
    // Layered over the scopes already in `saved_`: `load_generation` decodes into the overlay it is
    // given and clears nothing.
    if (Status loaded =
            request_.archive->load_generation(summary_.save.generation, world, saved_, report);
        !loaded) {
        summary_.save = report;
        return loaded;
    }
    summary_.save.chunks_read += report.chunks_read;
    summary_.save.records_read += report.records_read;
    summary_.save.records_migrated += report.records_migrated;
    summary_.save.records_unknown += report.records_unknown;
    summary_.save.fields_preserved += report.fields_preserved;
    summary_.save.entries_applied += report.entries_applied;
    summary_.save.records_attributed += report.records_attributed;

    // Deltas, not entities: the world overlay is what `CellActivation` applies as each cell comes
    // in. Nothing is published by this call.
    request_.overlay->clear();
    return from_save_overlay(saved_, request_.translation, *request_.overlay, &summary_.translated);
}

Status SaveLoader::begin_streaming() noexcept {
    enter(LoadStage::BeginStreaming);
    request_.streaming->set_overlay(request_.overlay);
    if (hooks_.begin_streaming != nullptr) {
        if (Status began = hooks_.begin_streaming(hooks_.user, *request_.streaming); !began) {
            return began;
        }
    }
    enter(LoadStage::StreamInitialCells);
    return ok();
}

Status SaveLoader::begin(const LoadRequest& request, const LoadHooks& hooks) noexcept {
    if (request.archive == nullptr || request.streaming == nullptr || request.overlay == nullptr ||
        request.translation.components == nullptr) {
        return fail(ErrorCode::InvalidArgument,
                    "a load needs an archive, a streaming world, its overlay and a component "
                    "registry");
    }
    if (stage_ != LoadStage::Idle) {
        return fail(ErrorCode::AlreadyExists, "this loader has already run");
    }
    request_ = request;
    hooks_ = hooks;
    summary_ = LoadSummary{};
    saved_.clear();

    if (Status read = read_manifest(); !read) {
        return failed(read);
    }
    if (Status scopes = load_scopes(); !scopes) {
        return failed(scopes);
    }
    enter(LoadStage::ConstructSession);
    if (hooks_.construct_session != nullptr) {
        if (Status built = hooks_.construct_session(hooks_.user, saved_); !built) {
            return failed(built);
        }
    }
    if (Status index = load_world_index(); !index) {
        // Nothing half-applied: the world overlay is either the save's or empty.
        request_.overlay->clear();
        return failed(index);
    }
    return failed(begin_streaming());
}

Status SaveLoader::resume() noexcept {
    enter(LoadStage::RestoreParticipants);
    if (hooks_.restore_participants != nullptr) {
        if (Status restored = hooks_.restore_participants(hooks_.user, saved_); !restored) {
            return restored;
        }
    }
    const StreamingStats stats = request_.streaming->stats();
    summary_.cells_activated = stats.by_state[static_cast<usize>(CellState::Activated)];
    summary_.entities_published = stats.published_entities;
    enter(LoadStage::Resumed);
    return ok();
}

Expected<LoadStage, Error> SaveLoader::tick() noexcept {
    if (stage_ != LoadStage::StreamInitialCells) {
        if (stage_ == LoadStage::Resumed || stage_ == LoadStage::Failed) {
            return stage_;
        }
        return fail(ErrorCode::InvalidArgument, "tick() before begin()");
    }
    const Expected<TickReport, Error> report = request_.streaming->tick(request_.budget);
    if (!report) {
        stage_ = LoadStage::Failed;
        return make_unexpected(report.error());
    }
    ++summary_.streaming_ticks;
    if (!settled(*report)) {
        if (summary_.streaming_ticks >= request_.max_streaming_ticks) {
            stage_ = LoadStage::Failed;
            return fail(ErrorCode::Timeout, "the initial cells did not stream in within the limit");
        }
        return stage_;
    }
    if (Status resumed = resume(); !resumed) {
        stage_ = LoadStage::Failed;
        return make_unexpected(resumed.error());
    }
    return stage_;
}

Status SaveLoader::run(const LoadRequest& request, const LoadHooks& hooks) noexcept {
    if (Status began = begin(request, hooks); !began) {
        return began;
    }
    for (;;) {
        const Expected<LoadStage, Error> stage = tick();
        if (!stage) {
            return make_unexpected(stage.error());
        }
        if (*stage == LoadStage::Resumed) {
            return ok();
        }
    }
}

}  // namespace cy::world
