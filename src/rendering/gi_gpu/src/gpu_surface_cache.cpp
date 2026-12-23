// SPDX-License-Identifier: MIT
#include <cy/rendering/gi_gpu/gpu_surface_cache.h>

#include <algorithm>
#include <cstring>

namespace cy::rendering::gi_gpu {
namespace {

using rhi::Access;
using rhi::QueueKind;

constexpr u64 kResultFloats = 12;

}  // namespace

void GpuSurfaceShading::bind(GpuGiScene& scene, const gi::DistanceField& field,
                             f32 lookup_radius) noexcept {
    scene_ = &scene;
    field_ = &field;
    lookup_radius_ = lookup_radius;
}

void GpuSurfaceShading::set_gather(const gi::CardGatherSettings& gather) noexcept {
    if (scene_ != nullptr) {
        scene_->set_gather(gather);
    }
}

u32 GpuSurfaceShading::submit(Span<const gi::SurfacePage> pages, Span<const u32> selected,
                              const gi::SurfaceUpdateContext& context) noexcept {
    submission_ = GpuSurfaceSubmission{};
    submission_.frame = context.frame;
    InFlight& entry = in_flight_[current_];
    entry.handles.clear();
    entry.revisions.clear();
    entry.frame = context.frame;
    entry.declared = false;
    error_ = Error{};
    if (scene_ == nullptr || field_ == nullptr || scene_->device_ == nullptr) {
        error_ = Error{ErrorCode::InvalidArgument, "the device surface shading is not bound"};
        return 0;
    }
    if (scene_->gather_rays() > kMaxCardGatherRays) {
        error_ = Error{ErrorCode::OutOfRange,
                       "the device card shading gathers at most 64 rays a card (gi_cards.slang)"};
        return 0;
    }

    // Stage 1 first: the scene representation the dispatch reads, brought up to date by what
    // moved. A frame in which nothing moved writes nothing here.
    Expected<FieldUploadReport, Error> field = scene_->upload_field(*field_);
    if (!field.has_value()) {
        error_ = field.error();
        return 0;
    }
    submission_.field = *field;
    Expected<CardUploadReport, Error> cards = scene_->upload_cards(pages, lookup_radius_);
    if (!cards.has_value()) {
        error_ = cards.error();
        return 0;
    }
    submission_.cards = *cards;
    if (Status lights = scene_->upload_lights(context.lights); !lights) {
        error_ = lights.error();
        return 0;
    }
    if (Status shadow = scene_->upload_shadow_map(shadow_map_); !shadow) {
        error_ = shadow.error();
        return 0;
    }

    // A PREFIX when the device was sized for fewer pages than the budget: the selection is in
    // priority order, so what is dropped is the least urgent work, exactly as a smaller budget
    // would have dropped it.
    const u32 accepted =
        static_cast<u32>(std::min<usize>(selected.size(), scene_->desc_.max_selection));
    auto* list = static_cast<u32*>(scene_->mapped(GpuGiScene::kSelection));
    for (u32 index = 0; index < accepted; ++index) {
        const u32 handle = selected[index];
        list[index] = handle;
        if (!entry.handles.push_back(handle) ||
            !entry.revisions.push_back(pages[handle].revision)) {
            error_ = Error{ErrorCode::OutOfMemory, "the submission list could not grow"};
            entry.handles.clear();
            entry.revisions.clear();
            return 0;
        }
    }
    scene_->writes_.wrote(GpuGiScene::kSelection, 0, static_cast<u64>(accepted) * sizeof(u32));
    submission_.pages = accepted;
    return accepted;
}

Status GpuSurfaceShading::declare(RenderGraph& graph) noexcept {
    if (scene_ == nullptr || scene_->device_ == nullptr) {
        return fail(ErrorCode::InvalidArgument, "the device surface shading is not bound");
    }
    if (submission_.pages == 0) {
        return fail(ErrorCode::InvalidArgument,
                    "nothing was submitted; a shade over an empty selection would report success "
                    "and write nothing");
    }
    GpuGiScene& scene = *scene_;
    using B = GpuGiScene;
    if (Status written = scene.declare_writes(graph); !written) {
        return written;
    }
    const ResourceId constants = scene.import(graph, B::kConstants);
    const ResourceId table = scene.import(graph, B::kPageTable);
    const ResourceId bricks = scene.import(graph, B::kBricks);
    const ResourceId cards = scene.import(graph, B::kCards);
    const ResourceId state = scene.import(graph, B::kCardState);
    const ResourceId ranges = scene.import(graph, B::kGridRanges);
    const ResourceId items = scene.import(graph, B::kGridItems);
    const ResourceId lights = scene.import(graph, B::kLights);
    const ResourceId shadow = scene.import(graph, B::kShadowDepths);
    const ResourceId selection = scene.import(graph, B::kSelection);
    const ResourceId results = scene.import(graph, B::kResults);
    const ResourceId host = scene.import(graph, B::kResultsReadback);

    const u32 frame = static_cast<u32>(submission_.frame & 0xFFFFFFFFULL);
    shade_ = B::Recording{&scene, B::kShade, B::Dispatch{submission_.pages, frame, {0, 0}}};
    commit_ = B::Recording{&scene, B::kCommit, B::Dispatch{submission_.pages, frame, {0, 0}}};

    // THE SHADE READS LAST FRAME'S STATE AND WRITES ONLY RESULTS; THE COMMIT WRITES THE STATE. The
    // graph's barrier between the two is what makes every gather in the shade see one frame.
    graph.add_pass("gi shade cards", QueueKind::Graphics)
        .read(constants, Access::ComputeStorageRead)
        .read(table, Access::ComputeStorageRead)
        .read(bricks, Access::ComputeStorageRead)
        .read(cards, Access::ComputeStorageRead)
        .read(state, Access::ComputeStorageRead)
        .read(ranges, Access::ComputeStorageRead)
        .read(items, Access::ComputeStorageRead)
        .read(lights, Access::ComputeStorageRead)
        .read(shadow, Access::ComputeStorageRead)
        .read(selection, Access::ComputeStorageRead)
        .write(results, Access::ComputeStorageWrite)
        .record(&GpuGiScene::record_dispatch, &shade_);
    graph.add_pass("gi commit cards", QueueKind::Graphics)
        .read(results, Access::ComputeStorageRead)
        .write(state, Access::ComputeStorageWrite)
        .record(&GpuGiScene::record_dispatch, &commit_);

    results_copy_ = B::Copy{&scene, B::kResults, B::kResultsReadback,
                            static_cast<u64>(submission_.pages) * kResultFloats * sizeof(f32),
                            results_offset()};
    graph.add_pass("gi results readback", QueueKind::Graphics)
        .read(results, Access::TransferRead)
        .write(host, Access::TransferWrite)
        .record(&GpuGiScene::record_copy, &results_copy_);
    graph.add_pass("gi results host", QueueKind::Graphics)
        .read(host, Access::HostRead)
        .side_effect();
    if (Status status = graph.status(); !status) {
        return status;
    }
    in_flight_[current_].declared = true;
    return ok();
}

u32 GpuSurfaceShading::frames_ahead() const noexcept {
    return scene_ == nullptr ? 0U : scene_->desc_.frames_ahead;
}

u64 GpuSurfaceShading::results_offset() const noexcept {
    return static_cast<u64>(current_) * scene_->desc_.max_selection * kResultFloats * sizeof(f32);
}

u32 GpuSurfaceShading::retire(Span<gi::SurfacePage> pages) noexcept {
    if (scene_ == nullptr) {
        return 0;
    }
    current_ = (current_ + 1U) % (scene_->desc_.frames_ahead + 1U);
    InFlight& entry = in_flight_[current_];
    if (entry.handles.empty()) {
        return 0;
    }
    if (!entry.declared) {
        // Submitted and never declared: nothing ran, so there is nothing to fold back.
        entry.handles.clear();
        entry.revisions.clear();
        return 0;
    }
    const auto* results = static_cast<const f32*>(scene_->mapped(GpuGiScene::kResultsReadback));
    if (results == nullptr) {
        return 0;
    }
    constexpr u64 kFloatBytes = sizeof(f32);
    results += results_offset() / kFloatBytes;
    u32 written = 0;
    for (usize index = 0; index < entry.handles.size(); ++index) {
        const u32 handle = entry.handles[index];
        if (handle >= pages.size()) {
            continue;
        }
        gi::SurfacePage& page = pages[handle];
        if (!page.live || page.revision != entry.revisions[index]) {
            continue;
        }
        const f32* record = results + (index * kResultFloats);
        page.direct = Vec3{record[0], record[1], record[2]};
        page.error = record[3];
        page.accumulated = Vec3{record[4], record[5], record[6]};
        page.valid = true;
        page.last_update_frame = entry.frame;
        written += 1;
    }
    entry.handles.clear();
    entry.revisions.clear();
    entry.declared = false;
    return written;
}

}  // namespace cy::rendering::gi_gpu
