// The hazard rules and the coalescer. Task 2.2.2.
//
// These are the cases that would catch an edit to compile.cpp turning a correct barrier into a
// plausible one. Each asserts on the derived plan rather than on whether a frame rendered, because
// M3's spike established that a validation layer does not catch every wrong barrier — it does not
// catch a missing ownership transfer and it does not catch a missing alias barrier, both of which
// produced zero errors and correct pixels on the device.

#include <cy/test/test.h>

#include "fixtures.h"

using cy::rendering::CompiledGraph;
using cy::rendering::RenderGraph;
using cy::rendering::ResourceId;
using cy::rhi::Access;
using cy::rhi::AccessFlags;
using cy::rhi::ImageUse;
using cy::rhi::Stage;
using namespace cy::rendering::test;

CY_TEST_CASE("read-after-write carries the writer's stage and access into the reader") {
    RenderGraph graph(cy::system_allocator(cy::MemoryDomain::Renderer));
    const ResourceId target =
        graph.import_texture(colour_target("swapchain"), cy::rhi::TextureHandle::from_slot(0, 1),
                             cy::rhi::ImageUse::Undefined);
    const ResourceId image = graph.create_texture(storage_image("scratch"));

    graph.add_pass("compute", cy::rhi::QueueKind::Graphics)
        .write(image, Access::ComputeStorageWrite);
    graph.add_pass("sample", cy::rhi::QueueKind::Graphics)
        .read(image, Access::FragmentSampledRead)
        .write(target, Access::ColorAttachmentWrite);

    cy::Expected<CompiledGraph, cy::Error> plan = graph.compile(single_queue_options());
    CY_REQUIRE(plan.has_value());
    CY_REQUIRE_EQ(plan->submits.size(), 1U);

    // The sampling pass's barrier for `image`: GENERAL -> SHADER_READ_ONLY, compute -> fragment.
    const cy::rhi::BarrierBatch& sample_pre = plan->submits[0].passes[1].pre;
    const cy::rhi::ImageBarrier* found = nullptr;
    for (const cy::rhi::ImageBarrier& barrier : sample_pre.images) {
        if (barrier.resource == image) {
            found = &barrier;
        }
    }
    CY_REQUIRE(found != nullptr);
    CY_CHECK_EQ(found->old_use, ImageUse::Storage);
    CY_CHECK_EQ(found->new_use, ImageUse::SampledRead);
    CY_CHECK_EQ(found->src_stage, Stage::ComputeShader);
    CY_CHECK_EQ(found->src_access, AccessFlags::ShaderStorageWrite);
    CY_CHECK_EQ(found->dst_stage, Stage::FragmentShader);
    CY_CHECK_EQ(found->dst_access, AccessFlags::ShaderSampledRead);
}

CY_TEST_CASE("write-after-read takes the reader's stage and none of its access bits") {
    // THE RULE THAT IS EASIEST TO GET WRONG. A write-after-read needs an execution dependency, not
    // a memory one: nothing was written, so there is nothing to flush. Naming the read's access
    // bits in srcAccessMask asks the implementation to make a write visible that never happened.
    RenderGraph graph(cy::system_allocator(cy::MemoryDomain::Renderer));
    const ResourceId image = graph.import_texture(
        storage_image("shared"), cy::rhi::TextureHandle::from_slot(1, 1), ImageUse::Storage);

    graph.add_pass("read it", cy::rhi::QueueKind::Graphics).read(image, Access::ComputeStorageRead);
    graph.add_pass("overwrite it", cy::rhi::QueueKind::Graphics)
        .write(image, Access::ComputeStorageWrite);

    cy::Expected<CompiledGraph, cy::Error> plan = graph.compile(single_queue_options());
    CY_REQUIRE(plan.has_value());
    const cy::rhi::BarrierBatch& write_pre = plan->submits[0].passes[1].pre;
    CY_REQUIRE_EQ(write_pre.images.size(), 1U);
    const cy::rhi::ImageBarrier& barrier = write_pre.images[0];
    CY_CHECK_EQ(barrier.src_stage, Stage::ComputeShader);
    CY_CHECK_EQ(barrier.src_access, AccessFlags::None);
    CY_CHECK_EQ(barrier.dst_stage, Stage::ComputeShader);
    CY_CHECK_EQ(barrier.dst_access, AccessFlags::ShaderStorageWrite);
    // The layout does not change: both intents are storage accesses, so both want GENERAL.
    CY_CHECK_EQ(barrier.old_use, ImageUse::Storage);
    CY_CHECK_EQ(barrier.new_use, ImageUse::Storage);
}

CY_TEST_CASE("write-after-write names the previous write on both halves") {
    RenderGraph graph(cy::system_allocator(cy::MemoryDomain::Renderer));
    const ResourceId image = graph.import_texture(
        storage_image("shared"), cy::rhi::TextureHandle::from_slot(1, 1), ImageUse::Storage);
    graph.add_pass("first", cy::rhi::QueueKind::Graphics).write(image, Access::ComputeStorageWrite);
    graph.add_pass("second", cy::rhi::QueueKind::Graphics)
        .write(image, Access::ComputeStorageWrite);

    cy::Expected<CompiledGraph, cy::Error> plan = graph.compile(single_queue_options());
    CY_REQUIRE(plan.has_value());
    const cy::rhi::BarrierBatch& second = plan->submits[0].passes[1].pre;
    CY_REQUIRE_EQ(second.images.size(), 1U);
    CY_CHECK_EQ(second.images[0].src_access, AccessFlags::ShaderStorageWrite);
    CY_CHECK_EQ(second.images[0].src_stage, Stage::ComputeShader);
}

CY_TEST_CASE("read-after-read emits nothing when the layout already agrees") {
    RenderGraph graph(cy::system_allocator(cy::MemoryDomain::Renderer));
    const ResourceId target = graph.import_texture(
        colour_target("swapchain"), cy::rhi::TextureHandle::from_slot(0, 1), ImageUse::Undefined);
    const ResourceId image = graph.import_texture(
        storage_image("shared"), cy::rhi::TextureHandle::from_slot(1, 1), ImageUse::SampledRead);

    graph.add_pass("sample once", cy::rhi::QueueKind::Graphics)
        .read(image, Access::FragmentSampledRead)
        .write(target, Access::ColorAttachmentWrite);
    graph.add_pass("sample again", cy::rhi::QueueKind::Graphics)
        .read(image, Access::FragmentSampledRead)
        .write(target, Access::ColorAttachmentWrite);

    cy::Expected<CompiledGraph, cy::Error> plan = graph.compile(single_queue_options());
    CY_REQUIRE(plan.has_value());
    // The second sampling pass needs nothing for `image`: no hazard, no layout change. Two sampling
    // passes therefore overlap, which is the whole point of not emitting a barrier for a read pair.
    for (const cy::rhi::ImageBarrier& barrier : plan->submits[0].passes[1].pre.images) {
        CY_CHECK_NE(barrier.resource, image);
    }
}

CY_TEST_CASE("a read that changes the layout waits for the reads before it") {
    // THE LAYOUT TRANSITION IS A WRITE. A depth buffer sampled by a compute pass and then bound as
    // a read-only attachment is two reads, and the barrier between them changes the layout; its
    // first scope must name the compute stage or the transition races the sampling. This is what
    // synchronisation validation reported as SYNC-HAZARD-WRITE-AFTER-READ the first time a frame
    // recorded a screen-space pass between the prepass and the opaque pass.
    RenderGraph graph(cy::system_allocator(cy::MemoryDomain::Renderer));
    const ResourceId target = graph.import_texture(
        colour_target("swapchain"), cy::rhi::TextureHandle::from_slot(0, 1), ImageUse::Undefined);
    const ResourceId image = graph.import_texture(
        storage_image("shared"), cy::rhi::TextureHandle::from_slot(1, 1), ImageUse::SampledRead);

    // A side effect, so a pass whose only access is a read is not culled.
    graph.add_pass("sample it in compute", cy::rhi::QueueKind::Graphics)
        .read(image, Access::ComputeSampledRead)
        .side_effect();
    graph.add_pass("copy it out", cy::rhi::QueueKind::Graphics)
        .read(image, Access::TransferRead)
        .write(target, Access::ColorAttachmentWrite);

    cy::Expected<CompiledGraph, cy::Error> plan = graph.compile(single_queue_options());
    CY_REQUIRE(plan.has_value());
    const cy::rhi::ImageBarrier* found = nullptr;
    for (const cy::rhi::ImageBarrier& barrier : plan->submits[0].passes[1].pre.images) {
        if (barrier.resource == image) {
            found = &barrier;
        }
    }
    CY_REQUIRE(found != nullptr);
    CY_CHECK_EQ(found->old_use, ImageUse::SampledRead);
    CY_CHECK_EQ(found->new_use, ImageUse::TransferSource);
    // The earlier read's stage, and none of its access bits: an execution dependency.
    CY_CHECK_EQ(found->src_stage, Stage::ComputeShader);
    CY_CHECK_EQ(found->src_access, AccessFlags::None);
}

CY_TEST_CASE("a read in another stage after a read that changed the layout waits for that change") {
    // THE TRANSITION IS A WRITE, AND A LATER READER MUST BE ORDERED AFTER IT TOO. A depth target
    // written as an attachment, sampled by a compute pass — whose barrier transitions it and names
    // the compute stage alone — and then sampled by a fragment shader in the same layout: the
    // fragment reader's barrier named only the attachment write, so the layout transition was not
    // ordered before it, and synchronisation validation reported SYNC-HAZARD-READ-AFTER-WRITE
    // against it when the temporal upscaler's reconstruction and its depth resample both read the
    // prepass depth.
    RenderGraph graph(cy::system_allocator(cy::MemoryDomain::Renderer));
    const ResourceId target = graph.import_texture(
        colour_target("swapchain"), cy::rhi::TextureHandle::from_slot(0, 1), ImageUse::Undefined);
    const ResourceId image = graph.create_texture(colour_target("drawn"));

    graph.add_pass("draw it", cy::rhi::QueueKind::Graphics)
        .write(image, Access::ColorAttachmentWrite);
    graph.add_pass("sample it in compute", cy::rhi::QueueKind::Graphics)
        .read(image, Access::ComputeSampledRead)
        .side_effect();
    graph.add_pass("sample it in a fragment shader", cy::rhi::QueueKind::Graphics)
        .read(image, Access::FragmentSampledRead)
        .write(target, Access::ColorAttachmentWrite);

    cy::Expected<CompiledGraph, cy::Error> plan = graph.compile(single_queue_options());
    CY_REQUIRE(plan.has_value());
    CY_REQUIRE_EQ(plan->submits.size(), 1U);
    CY_REQUIRE_EQ(plan->submits[0].passes.size(), 3U);
    const cy::rhi::ImageBarrier* found = nullptr;
    for (const cy::rhi::ImageBarrier& barrier : plan->submits[0].passes[2].pre.images) {
        if (barrier.resource == image) {
            found = &barrier;
        }
    }
    CY_REQUIRE(found != nullptr);
    CY_CHECK_EQ(found->old_use, ImageUse::SampledRead);
    CY_CHECK_EQ(found->new_use, ImageUse::SampledRead);
    // The transition's stage — the compute reader's — is in the first scope beside the write's.
    CY_CHECK(cy::rhi::any(found->src_stage & Stage::ComputeShader));
    CY_CHECK(cy::rhi::any(found->src_stage & Stage::ColorAttachmentOutput));
    CY_CHECK_EQ(found->dst_stage, Stage::FragmentShader);
}

CY_TEST_CASE("a transient's first use transitions from UNDEFINED, which is what discards it") {
    RenderGraph graph(cy::system_allocator(cy::MemoryDomain::Renderer));
    const ResourceId target = graph.import_texture(
        colour_target("swapchain"), cy::rhi::TextureHandle::from_slot(0, 1), ImageUse::Undefined);
    const ResourceId image = graph.create_texture(storage_image("scratch"));
    graph.add_pass("fill", cy::rhi::QueueKind::Graphics).write(image, Access::ComputeStorageWrite);
    graph.add_pass("sample", cy::rhi::QueueKind::Graphics)
        .read(image, Access::FragmentSampledRead)
        .write(target, Access::ColorAttachmentWrite);

    cy::Expected<CompiledGraph, cy::Error> plan = graph.compile(single_queue_options());
    CY_REQUIRE(plan.has_value());
    const cy::rhi::ImageBarrier* first = find_image_barrier(*plan, image);
    CY_REQUIRE(first != nullptr);
    CY_CHECK_EQ(first->old_use, ImageUse::Undefined);
    CY_CHECK_EQ(first->new_use, ImageUse::Storage);
    // Discarding the contents is exactly what makes memory reuse legal, so this is not cosmetic.
}

CY_TEST_CASE("a whole-image transition is one barrier, a mip range is one, a single cell is one") {
    // M3's spike measured this as case "coalesce", on a 4-mip 4-layer image and with no device.
    // Coalescing is not an optimisation to defer: the two-layer ownership release in the hard case
    // must be ONE barrier, and this merge is what makes it one.
    RenderGraph graph(cy::system_allocator(cy::MemoryDomain::Renderer));
    const ResourceId image =
        graph.import_texture(storage_image("4x4", 64, 4, 4),
                             cy::rhi::TextureHandle::from_slot(1, 1), ImageUse::Undefined);

    graph.add_pass("whole image", cy::rhi::QueueKind::Graphics)
        .write(image, Access::ComputeStorageWrite);
    // Both readers are marked side-effecting: they write nothing, and a pass whose output nothing
    // consumes is culled — which is correct, and is not what this case is about.
    graph.add_pass("mips 1 and 2", cy::rhi::QueueKind::Graphics)
        .read(image, Access::FragmentSampledRead, cy::rhi::SubresourceRange{1, 2, 0, 0})
        .side_effect();
    graph.add_pass("one cell", cy::rhi::QueueKind::Graphics)
        .read(image, Access::ComputeSampledRead, cy::rhi::SubresourceRange{0, 1, 2, 1})
        .side_effect();

    cy::Expected<CompiledGraph, cy::Error> plan = graph.compile(single_queue_options());
    CY_REQUIRE(plan.has_value());
    CY_REQUIRE_EQ(plan->submits.size(), 1U);
    CY_REQUIRE_EQ(plan->submits[0].passes.size(), 3U);

    // Sixteen cells, one barrier.
    const cy::rhi::BarrierBatch& whole = plan->submits[0].passes[0].pre;
    CY_REQUIRE_EQ(whole.images.size(), 1U);
    CY_CHECK_EQ(whole.images[0].range.base_mip, 0);
    CY_CHECK_EQ(whole.images[0].range.mip_count, 4);
    CY_CHECK_EQ(whole.images[0].range.layer_count, 4);

    // Eight cells over two mips and four layers, one barrier with levelCount 2 and layerCount 4.
    const cy::rhi::BarrierBatch& mips = plan->submits[0].passes[1].pre;
    CY_REQUIRE_EQ(mips.images.size(), 1U);
    CY_CHECK_EQ(mips.images[0].range.base_mip, 1);
    CY_CHECK_EQ(mips.images[0].range.mip_count, 2);
    CY_CHECK_EQ(mips.images[0].range.base_layer, 0);
    CY_CHECK_EQ(mips.images[0].range.layer_count, 4);

    // Exactly one (mip, layer), and the barrier says exactly that.
    const cy::rhi::BarrierBatch& cell = plan->submits[0].passes[2].pre;
    CY_REQUIRE_EQ(cell.images.size(), 1U);
    CY_CHECK_EQ(cell.images[0].range.base_mip, 0);
    CY_CHECK_EQ(cell.images[0].range.mip_count, 1);
    CY_CHECK_EQ(cell.images[0].range.base_layer, 2);
    CY_CHECK_EQ(cell.images[0].range.layer_count, 1);
}

CY_TEST_CASE("two adjacent layer ranges reaching the same state coalesce into one barrier") {
    RenderGraph graph(cy::system_allocator(cy::MemoryDomain::Renderer));
    const ResourceId target = graph.import_texture(
        colour_target("swapchain"), cy::rhi::TextureHandle::from_slot(0, 1), ImageUse::Undefined);
    const ResourceId layered = graph.create_texture(storage_image("two layers", 16, 2));

    graph.add_pass("layer 0", cy::rhi::QueueKind::Graphics)
        .write(layered, Access::ComputeStorageWrite, cy::rhi::SubresourceRange::layer(0));
    graph.add_pass("layer 1", cy::rhi::QueueKind::Graphics)
        .write(layered, Access::ComputeStorageWrite, cy::rhi::SubresourceRange::layer(1));
    graph.add_pass("sample both", cy::rhi::QueueKind::Graphics)
        .read(layered, Access::FragmentSampledRead)
        .write(target, Access::ColorAttachmentWrite);

    cy::Expected<CompiledGraph, cy::Error> plan = graph.compile(single_queue_options());
    CY_REQUIRE(plan.has_value());
    const cy::rhi::BarrierBatch& sample = plan->submits[0].passes[2].pre;
    cy::u32 for_layered = 0;
    for (const cy::rhi::ImageBarrier& barrier : sample.images) {
        if (barrier.resource != layered) {
            continue;
        }
        ++for_layered;
        CY_CHECK_EQ(barrier.range.base_layer, 0);
        CY_CHECK_EQ(barrier.range.layer_count, 2);
    }
    CY_CHECK_EQ(for_layered, 1U);
}

CY_TEST_CASE("the host boundary is a dependency like any other") {
    // A recordless side-effecting pass declaring HostRead makes the graph emit the transfer-to-host
    // barrier. Relying on coherent memory and a fence instead is how a read-back becomes
    // intermittently wrong on one driver. (M3 spike, gotcha 6f.)
    RenderGraph graph(cy::system_allocator(cy::MemoryDomain::Renderer));
    const ResourceId staging = graph.import_buffer(storage_buffer("readback", 4096),
                                                   cy::rhi::BufferHandle::from_slot(0, 1));
    graph.add_pass("copy out", cy::rhi::QueueKind::Graphics).write(staging, Access::TransferWrite);
    graph.add_pass("host reads it", cy::rhi::QueueKind::Graphics)
        .read(staging, Access::HostRead)
        .side_effect();

    cy::Expected<CompiledGraph, cy::Error> plan = graph.compile(single_queue_options());
    CY_REQUIRE(plan.has_value());
    const cy::rhi::BarrierBatch& host = plan->submits[0].passes[1].pre;
    CY_REQUIRE_EQ(host.memory.size(), 1U);
    CY_CHECK_EQ(host.memory[0].src_stage, Stage::Copy);
    CY_CHECK_EQ(host.memory[0].src_access, AccessFlags::TransferWrite);
    CY_CHECK_EQ(host.memory[0].dst_stage, Stage::Host);
    CY_CHECK_EQ(host.memory[0].dst_access, AccessFlags::HostRead);
}

CY_TEST_CASE("a depth attachment transitions once and keeps reversed-Z's comparison out of it") {
    RenderGraph graph(cy::system_allocator(cy::MemoryDomain::Renderer));
    cy::rendering::TextureRequest depth_request = colour_target("depth", 128);
    depth_request.format = cy::rhi::Format::D32Sfloat;
    const ResourceId depth = graph.create_texture(depth_request);
    const ResourceId target =
        graph.import_texture(colour_target("swapchain", 128),
                             cy::rhi::TextureHandle::from_slot(0, 1), ImageUse::Undefined);

    graph.add_pass("depth prepass", cy::rhi::QueueKind::Graphics)
        .write(depth, Access::DepthStencilAttachmentWrite);
    graph.add_pass("shade", cy::rhi::QueueKind::Graphics)
        .read(depth, Access::DepthStencilAttachmentRead)
        .write(target, Access::ColorAttachmentWrite);

    cy::Expected<CompiledGraph, cy::Error> plan = graph.compile(single_queue_options());
    CY_REQUIRE(plan.has_value());
    const cy::rhi::ImageBarrier* first = find_image_barrier(*plan, depth);
    CY_REQUIRE(first != nullptr);
    CY_CHECK_EQ(first->new_use, ImageUse::DepthStencilAttachment);
    // The aspect comes from the format, not from a flag a pass had to remember to set.
    CY_CHECK_EQ(first->aspect, cy::rhi::ImageAspect::Depth);
    // Both stages, because depth is tested before the fragment shader and written after it.
    CY_CHECK_EQ(first->dst_stage, Stage::EarlyFragmentTests | Stage::LateFragmentTests);
}

CY_TEST_CASE("a swapchain image's two boundary transitions chain to presentation's semaphores") {
    // THE FRAME samples/11-ship PRESENTS, and the two hazards it tripped on every frame on both
    // platform legs (M11.d). A copy writes the acquired image and a pass hands it back.
    //
    // Acquire side: the first transition is a write, and the presentation engine may still be
    // reading the image until the acquire semaphore's wait. The barrier chains to that wait only
    // when its source stage includes the wait stage; NONE is SYNC-HAZARD-WRITE-AFTER-READ against
    // PRESENT_ACQUIRE_READ. Present side: the transition to the presentable state must be ordered
    // before the submit's signal, whose first scope is every stage; a destination stage of NONE
    // is SYNC-HAZARD-PRESENT-AFTER-WRITE.
    RenderGraph graph(cy::system_allocator(cy::MemoryDomain::Renderer));
    const ResourceId target = graph.import_swapchain_texture(
        colour_target("swapchain"), cy::rhi::TextureHandle::from_slot(0, 1));
    const ResourceId staging =
        graph.import_buffer(storage_buffer("card"), cy::rhi::BufferHandle::from_slot(1, 1));

    graph.add_pass("card", cy::rhi::QueueKind::Graphics)
        .read(staging, Access::TransferRead)
        .write(target, Access::TransferWrite);
    graph.add_pass("present", cy::rhi::QueueKind::Graphics)
        .read(target, Access::Present)
        .side_effect();

    cy::Expected<CompiledGraph, cy::Error> plan = graph.compile(single_queue_options());
    CY_REQUIRE(plan.has_value());
    CY_REQUIRE_EQ(plan->submits.size(), 1U);
    CY_REQUIRE_EQ(plan->submits[0].passes.size(), 2U);

    const cy::rhi::BarrierBatch& copy_pre = plan->submits[0].passes[0].pre;
    CY_REQUIRE_EQ(copy_pre.images.size(), 1U);
    const cy::rhi::ImageBarrier& acquire = copy_pre.images[0];
    CY_CHECK_EQ(acquire.resource, target);
    CY_CHECK_EQ(acquire.old_use, ImageUse::Undefined);
    CY_CHECK_EQ(acquire.new_use, ImageUse::TransferDestination);
    CY_CHECK_EQ(acquire.src_stage, cy::rhi::kPresentAcquireStage);
    CY_CHECK_EQ(acquire.src_access, AccessFlags::None);
    CY_CHECK_EQ(acquire.dst_stage, Stage::Copy);
    CY_CHECK_EQ(acquire.dst_access, AccessFlags::TransferWrite);

    const cy::rhi::BarrierBatch& present_pre = plan->submits[0].passes[1].pre;
    CY_REQUIRE_EQ(present_pre.images.size(), 1U);
    const cy::rhi::ImageBarrier& present = present_pre.images[0];
    CY_CHECK_EQ(present.resource, target);
    CY_CHECK_EQ(present.old_use, ImageUse::TransferDestination);
    CY_CHECK_EQ(present.new_use, ImageUse::Presentable);
    CY_CHECK_EQ(present.src_stage, Stage::Copy);
    CY_CHECK_EQ(present.src_access, AccessFlags::TransferWrite);
    CY_CHECK_EQ(present.dst_stage, Stage::AllCommands);
    CY_CHECK_EQ(present.dst_access, AccessFlags::None);
}

CY_TEST_CASE("an ordinary Undefined import still has no outside reader to wait for") {
    // The swapchain import is the only one that seeds a read: an offscreen target imported as
    // Undefined is ordered by the fence the caller already waited, and a source stage on its first
    // transition would stall the submit's earlier work for nothing.
    RenderGraph graph(cy::system_allocator(cy::MemoryDomain::Renderer));
    const ResourceId target = graph.import_texture(
        colour_target("offscreen"), cy::rhi::TextureHandle::from_slot(0, 1), ImageUse::Undefined);
    graph.add_pass("draw", cy::rhi::QueueKind::Graphics)
        .write(target, Access::ColorAttachmentWrite);

    cy::Expected<CompiledGraph, cy::Error> plan = graph.compile(single_queue_options());
    CY_REQUIRE(plan.has_value());
    const cy::rhi::BarrierBatch& draw_pre = plan->submits[0].passes[0].pre;
    CY_REQUIRE_EQ(draw_pre.images.size(), 1U);
    CY_CHECK_EQ(draw_pre.images[0].src_stage, Stage::None);
    CY_CHECK_EQ(draw_pre.images[0].old_use, ImageUse::Undefined);
}

CY_TEST_CASE("one buffer imported once orders a structure's build before the trace that reads it") {
    // Issue #35 stage 3. Two modules share a buffer — the acceleration structures one builds and
    // the GI tracer that queries them, the surface cache one shades and the probe gather that reads
    // it — and the graph derives a barrier between a write and a read only when both name ONE
    // resource. Two `import_buffer` calls of the same handle are two resources and NO barrier; that
    // is the hazard `import_buffer_once` closes.
    const cy::rhi::BufferHandle storage = cy::rhi::BufferHandle::from_slot(3, 1);
    cy::rendering::BufferRequest request;
    request.name = "top level";
    request.size = 4096;

    RenderGraph shared(cy::system_allocator(cy::MemoryDomain::Renderer));
    const ResourceId built = shared.import_buffer_once(request, storage);
    CY_CHECK_EQ(shared.imported(storage), built);
    shared.add_pass("build", cy::rhi::QueueKind::Graphics)
        .write(built, Access::AccelerationStructureBuildWrite);
    const ResourceId traced = shared.import_buffer_once(request, storage);
    CY_CHECK_EQ(traced, built);
    shared.add_pass("trace", cy::rhi::QueueKind::Graphics)
        .read(traced, Access::ComputeAccelerationStructureRead)
        .side_effect();
    cy::Expected<CompiledGraph, cy::Error> plan = shared.compile(single_queue_options());
    CY_REQUIRE(plan.has_value());
    // A whole-buffer hazard is a global barrier (barrier.h), which is also what covers the build's
    // scratch: a second buffer no pass names.
    const cy::rhi::BarrierBatch& trace_pre = plan->submits[0].passes[1].pre;
    CY_REQUIRE_EQ(trace_pre.memory.size(), 1U);
    const cy::rhi::MemoryBarrier& barrier = trace_pre.memory[0];
    CY_CHECK_EQ(barrier.src_stage, Stage::AccelerationStructureBuild);
    CY_CHECK(cy::rhi::any(barrier.src_access & AccessFlags::AccelerationStructureWrite));
    CY_CHECK_EQ(barrier.dst_stage, Stage::ComputeShader);
    CY_CHECK_EQ(barrier.dst_access, AccessFlags::AccelerationStructureRead);

    // The control: the same two passes over two imports of the same handle derive nothing at all.
    RenderGraph twice(cy::system_allocator(cy::MemoryDomain::Renderer));
    const ResourceId first = twice.import_buffer(request, storage);
    twice.add_pass("build", cy::rhi::QueueKind::Graphics)
        .write(first, Access::AccelerationStructureBuildWrite);
    const ResourceId second = twice.import_buffer(request, storage);
    CY_CHECK_NE(first, second);
    twice.add_pass("trace", cy::rhi::QueueKind::Graphics)
        .read(second, Access::ComputeAccelerationStructureRead)
        .side_effect();
    cy::Expected<CompiledGraph, cy::Error> unordered = twice.compile(single_queue_options());
    CY_REQUIRE(unordered.has_value());
    CY_CHECK(unordered->submits[0].passes[1].pre.empty());
}

CY_TEST_CASE("a graph that follows unfinished submissions chains every first use to its wait") {
    // FRAMES IN FLIGHT. The previous frame may still be writing an imported history, and the
    // transients share its heap. The submit waits for that frame at every stage; a first barrier
    // whose source stage is NONE does not chain to the wait, so its layout transition — a write —
    // may run before the wait is over.
    const auto first_barrier = [](bool follows, bool transient) {
        RenderGraph graph(cy::system_allocator(cy::MemoryDomain::Renderer));
        const ResourceId out = graph.import_texture(
            storage_image("out"), cy::rhi::TextureHandle::from_slot(0, 1), ImageUse::Undefined);
        const ResourceId scratch = graph.create_texture(storage_image("scratch"));
        graph.add_pass("fill", cy::rhi::QueueKind::Graphics)
            .write(scratch, Access::ComputeStorageWrite);
        graph.add_pass("resolve", cy::rhi::QueueKind::Graphics)
            .read(scratch, Access::ComputeStorageRead)
            .write(out, Access::ComputeStorageWrite);
        cy::rendering::CompileOptions options = single_queue_options();
        options.follows_previous_submissions = follows;
        cy::Expected<CompiledGraph, cy::Error> plan = graph.compile(options);
        CY_REQUIRE(plan.has_value());
        const cy::rhi::ImageBarrier* barrier =
            cy::rendering::test::find_image_barrier(*plan, transient ? scratch : out);
        CY_REQUIRE(barrier != nullptr);
        return *barrier;
    };
    for (const bool transient : {false, true}) {
        const cy::rhi::ImageBarrier alone = first_barrier(false, transient);
        CY_CHECK_EQ(alone.src_stage, Stage::None);
        const cy::rhi::ImageBarrier follows = first_barrier(true, transient);
        CY_CHECK_EQ(follows.src_stage, Stage::AllCommands);
        // An execution dependency: the wait already made the previous frame's writes visible.
        CY_CHECK_EQ(follows.src_access, AccessFlags::None);
        CY_CHECK_EQ(follows.old_use, ImageUse::Undefined);
        CY_CHECK_EQ(follows.dst_stage, alone.dst_stage);
    }
}
