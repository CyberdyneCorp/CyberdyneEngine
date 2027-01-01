// SPDX-License-Identifier: MIT
// `HostWrites`: what the host writes into the GI's buffers while the device still reads them.
//
// With the host waiting for each frame the writes land in the mapped buffer. With it running ahead
// they land in a shadow and reach the buffer through a copy in the frame that reads them, so the
// frame on the device keeps what it was submitted with. The null device records the copies and
// maps every buffer, which is all these cases need.

#include <cy/test/test.h>

#include <cy/backends/rhi/null/null_device.h>
#include <cy/core/memory/system_allocator.h>
#include <cy/rendering/gi_gpu/gpu_scene.h>
#include <cy/rendering/gi_gpu/host_writes.h>
#include <cy/rendering/graph/executor.h>
#include <cy/rendering/graph/frame_timestamps.h>

#include <cstring>

namespace {

using namespace cy;  // NOLINT(google-build-using-namespace)
using rendering::gi_gpu::HostWrites;

class Fixture {
public:
    Fixture() noexcept
        : allocator_(system_allocator(MemoryDomain::Gpu)),
          device_(rhi::null::create_null_device(allocator_, rhi::DeviceDescription{})) {}
    ~Fixture() {
        if (device_.has_value()) {
            rhi::null::destroy_null_device(allocator_, device_.value());
        }
    }
    Fixture(const Fixture&) = delete;
    Fixture& operator=(const Fixture&) = delete;

    [[nodiscard]] bool ok() const noexcept { return device_.has_value(); }
    [[nodiscard]] rhi::Device& device() const noexcept { return *device_.value(); }

    [[nodiscard]] rhi::BufferHandle buffer(u64 bytes) const noexcept {
        rhi::BufferDescription description;
        description.name = "host written";
        description.size = bytes;
        description.usage = rhi::BufferUsage::Storage | rhi::BufferUsage::TransferDestination;
        description.memory = rhi::MemoryUse::HostVisibleDeviceLocal;
        Expected<rhi::BufferHandle, Error> made = device().create_buffer(description);
        return made ? *made : rhi::BufferHandle{};
    }

private:
    Allocator& allocator_;
    decltype(rhi::null::create_null_device(allocator_, rhi::DeviceDescription{})) device_;
};

}  // namespace

CY_TEST_CASE("a running world has room for twice its cards, and never for more than there may be") {
    // REGRESSION. Above some million cards the room asked for was more than a card's number holds,
    // and the scene was refused.
    CY_CHECK_EQ(rendering::gi_gpu::card_room(0), 1024U);
    CY_CHECK_EQ(rendering::gi_gpu::card_room(1000), 3024U);
    for (const usize cards : {usize{1048063}, usize{1048064}, usize{1048065}, usize{4000000}}) {
        CY_CHECK_LE(rendering::gi_gpu::card_room(cards), rendering::gi_gpu::kMaxCards);
        CY_CHECK_GE(rendering::gi_gpu::card_room(cards), 2097150U);
    }
}

CY_TEST_CASE("host writes: in place they are in the buffer at once, and declare nothing") {
    Fixture fixture;
    CY_REQUIRE(fixture.ok());
    const rhi::BufferHandle buffer = fixture.buffer(64);
    HostWrites writes;
    writes.create(fixture.device(), false);
    CY_REQUIRE(writes.add(3, "host written", buffer, 64, 0xFF).has_value());
    CY_CHECK(writes.data(3) == fixture.device().buffer_mapped_pointer(buffer));
    CY_CHECK(writes.data(2) == nullptr);
    writes.wrote(3, 0, 16);
    rendering::RenderGraph graph(system_allocator(MemoryDomain::Renderer));
    CY_REQUIRE(writes.declare(graph).has_value());
    CY_CHECK_EQ(graph.pass_count(), 0U);
}

CY_TEST_CASE("host writes: staged, the buffer keeps its bytes until a frame copies them") {
    Fixture fixture;
    CY_REQUIRE(fixture.ok());
    const rhi::BufferHandle buffer = fixture.buffer(64);
    HostWrites writes;
    writes.create(fixture.device(), true);
    CY_REQUIRE(writes.add(0, "host written", buffer, 64, 0xFF).has_value());
    const auto* resident = static_cast<const u8*>(fixture.device().buffer_mapped_pointer(buffer));
    CY_REQUIRE(resident != nullptr);
    CY_CHECK_EQ(resident[0], 0xFFU);

    std::memset(writes.data(0), 7, 32);
    // Two runs that touch, one that repeats the first, and one apart: two regions of 24 and 8.
    writes.wrote(0, 0, 8);
    writes.wrote(0, 8, 16);
    writes.wrote(0, 0, 8);
    writes.wrote(0, 48, 8);
    CY_CHECK_EQ(resident[0], 0xFFU);

    CY_REQUIRE(fixture.device().begin_frame().has_value());
    rendering::RenderGraph graph(system_allocator(MemoryDomain::Renderer));
    CY_REQUIRE(writes.declare(graph).has_value());
    CY_CHECK_EQ(graph.pass_count(), 1U);
    CY_CHECK_EQ(writes.last_bytes(), 32U);
    // Declared once: a second reader in the same frame finds nothing left to apply.
    CY_REQUIRE(writes.declare(graph).has_value());
    CY_CHECK_EQ(graph.pass_count(), 1U);
    rendering::GraphExecutor executor(system_allocator(MemoryDomain::Renderer), fixture.device());
    CY_REQUIRE(executor.execute(graph, rendering::CompileOptions{}, rendering::ExecuteOptions{})
                   .has_value());
    executor.release();
    CY_REQUIRE(fixture.device().end_frame().has_value());
}

CY_TEST_CASE("a graph told to waits on the device for every submission before it") {
    Fixture fixture;
    CY_REQUIRE(fixture.ok());
    const rhi::BufferHandle buffer = fixture.buffer(64);
    const auto submit = [&](bool ordered) {
        CY_REQUIRE(fixture.device().begin_frame().has_value());
        rendering::RenderGraph graph(system_allocator(MemoryDomain::Renderer));
        rendering::BufferRequest request;
        request.name = "host written";
        request.size = 64;
        graph.add_pass("write", rhi::QueueKind::Graphics)
            .write(graph.import_buffer(request, buffer), rhi::Access::ComputeStorageWrite);
        rendering::GraphExecutor executor(system_allocator(MemoryDomain::Renderer),
                                          fixture.device());
        rendering::ExecuteOptions options;
        options.wait_previous_submissions = ordered;
        const u64 before = fixture.device().statistics().semaphore_waits;
        CY_REQUIRE(executor.execute(graph, rendering::CompileOptions{}, options).has_value());
        const u64 waited = fixture.device().statistics().semaphore_waits - before;
        executor.release();
        CY_REQUIRE(fixture.device().end_frame().has_value());
        return waited;
    };
    CY_CHECK_EQ(submit(true), 0U);  // nothing came before
    CY_CHECK_EQ(submit(false), 0U);
    CY_CHECK_EQ(submit(true), 1U);
}

CY_TEST_CASE("frame timestamps: the read is of the newest frame the device completed") {
    Fixture fixture;
    CY_REQUIRE(fixture.ok());
    rendering::FrameTimestamps waited;
    waited.create(fixture.device(), "waited", 2, 0);
    rendering::FrameTimestamps ahead;
    ahead.create(fixture.device(), "ahead", 2, 1);
    if (!waited.created()) {
        return;  // a device without timestamp queries
    }
    u64 stamps[2] = {};
    const auto frame = [&](rendering::FrameTimestamps& timestamps) {
        timestamps.advance();
        timestamps.complete();
    };
    // Waiting for each frame reads the one just run.
    frame(waited);
    CY_CHECK_EQ(waited.readable_slot(), waited.slot());
    CY_CHECK(waited.read(Span<u64>(stamps, 2)));
    // A frame ahead, the first frame may still be running: nothing to read until the second.
    frame(ahead);
    CY_CHECK_NE(ahead.readable_slot(), ahead.slot());
    CY_CHECK_FALSE(ahead.read(Span<u64>(stamps, 2)));
    frame(ahead);
    CY_CHECK(ahead.read(Span<u64>(stamps, 2)));
    // A frame that stamped nothing reads as one, when its turn comes.
    ahead.advance();
    CY_CHECK(ahead.read(Span<u64>(stamps, 2)));
    frame(ahead);
    CY_CHECK_FALSE(ahead.read(Span<u64>(stamps, 2)));
    waited.destroy();
    ahead.destroy();
}
