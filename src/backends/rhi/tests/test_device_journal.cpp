// SPDX-License-Identifier: MIT
// What a lost device's report says, from marker states a test chose.
//
// `diagnostics-profiling-and-crash` — "Graphics device diagnostics": the artefact identifies the
// last executing pass and its pipeline, "not merely that the device was removed". Every state a
// device can leave its markers in is written here by hand, and the section is read as text.

#include <cy/test/test.h>

#include <cstring>
#include <string>
#include <vector>

#include <cy/backends/rhi/device.h>
#include <cy/backends/rhi/null/null_device.h>
#include <cy/core/memory/system_allocator.h>

namespace {

using cy::u32;
using cy::u64;
using cy::rhi::DeviceJournal;
using cy::rhi::kJournalPassCapacity;
using cy::rhi::MarkerLevel;
using cy::rhi::MarkerWord;
using cy::rhi::PassProgress;
using cy::rhi::PassSerial;
using cy::rhi::QueueKind;

/// A journal with nothing behind it: the test is the device.
class Journal {
public:
    Journal() noexcept : journal_(cy::system_allocator(cy::MemoryDomain::Gpu)) {
        made_ = journal_.create().has_value();
        journal_.attach(nullptr, MarkerLevel::DrawGroups);
    }
    [[nodiscard]] bool ok() const noexcept { return made_; }
    [[nodiscard]] DeviceJournal* operator->() noexcept { return &journal_; }
    [[nodiscard]] DeviceJournal& operator*() noexcept { return journal_; }

    PassSerial submit(QueueKind queue, u64 frame, u64 timeline,
                      const std::vector<const char*>& names) noexcept {
        const auto count = static_cast<u32>(names.size());
        const PassSerial first = journal_.reserve(queue, frame, count);
        for (u32 index = 0; index < count; ++index) {
            journal_.name_pass(first + index, names[index]);
        }
        journal_.note_submitted(first, count, timeline);
        return first;
    }
    u32 bind(PassSerial pass, const char* pipeline, u64 code) noexcept {
        cy::rhi::PipelineIdentity identity;
        identity.name.assign(pipeline);
        identity.shaders[0].assign("some.shader");
        identity.code_hash = code;
        return journal_.note_pipeline(pass, journal_.register_pipeline(identity));
    }
    void begin(PassSerial pass) noexcept { journal_.write_word(pass, MarkerWord::Begun, pass); }
    void end(PassSerial pass) noexcept { journal_.write_word(pass, MarkerWord::Ended, pass); }
    void run(PassSerial pass) noexcept {
        begin(pass);
        end(pass);
    }
    void groups(PassSerial pass, u32 begun, u32 ended) noexcept {
        journal_.write_groups(pass, begun, ended);
    }
    [[nodiscard]] PassProgress progress(PassSerial pass) noexcept {
        return cy::rhi::read_progress(*journal_.record(pass), journal_.markers(pass));
    }

private:
    DeviceJournal journal_;
    bool made_ = false;
};

/// The null device every section is rendered over: it lends its name and its memory. One for the
/// process, because making a device costs more than any case here does.
cy::rhi::Device* any_device() {
    static cy::rhi::Device* const kDevice = [] {
        cy::Expected<cy::rhi::Device*, cy::Error> made = cy::rhi::null::create_null_device(
            cy::system_allocator(cy::MemoryDomain::Gpu), cy::rhi::DeviceDescription{});
        return made ? made.value() : nullptr;
    }();
    return kDevice;
}

/// The section for `journal`.
std::string section(DeviceJournal& journal, const cy::rhi::DeviceFault& fault,
                    cy::usize capacity = 16384) {
    cy::rhi::Device* const device = any_device();
    if (device == nullptr) {
        return {};
    }
    std::string text(capacity, '\0');
    text.resize(cy::rhi::render_loss_section(*device, journal, fault, text.data(), text.size()));
    return text;
}

bool has(const std::string& text, const char* wanted) {
    return text.find(wanted) != std::string::npos;
}

/// Whether every phrase is there, each after the one before it.
bool in_order(const std::string& text, const std::vector<const char*>& phrases) {
    cy::usize from = 0;
    for (const char* phrase : phrases) {
        const cy::usize at = text.find(phrase, from);
        if (at == std::string::npos) {
            return false;
        }
        from = at + std::strlen(phrase);
    }
    return true;
}

}  // namespace

CY_TEST_CASE("a pass is not submitted, not begun, running, then completed, as its words say") {
    Journal journal;
    CY_REQUIRE(journal.ok());
    const PassSerial pass = journal->reserve(QueueKind::Graphics, 7, 1);
    CY_REQUIRE(pass != 0);
    CY_CHECK_EQ(journal.progress(pass), PassProgress::NotSubmitted);
    journal->note_submitted(pass, 1, 3);
    CY_CHECK_EQ(journal.progress(pass), PassProgress::NotBegun);
    journal.begin(pass);
    CY_CHECK_EQ(journal.progress(pass), PassProgress::Running);
    journal.end(pass);
    CY_CHECK_EQ(journal.progress(pass), PassProgress::Completed);
}

CY_TEST_CASE("the words an earlier pass left in the slot do not speak for the one there now") {
    Journal journal;
    CY_REQUIRE(journal.ok());
    const PassSerial old = journal.submit(QueueKind::Graphics, 1, 1, {"old"});
    journal.bind(old, "old pipeline", 1);
    journal.run(old);
    journal.groups(old, 1, 1);
    // Exactly one turn of the ring later the slot is this pass's.
    const PassSerial between = journal->reserve(QueueKind::Graphics, 2, kJournalPassCapacity - 1);
    for (u32 index = 0; index + 1 < kJournalPassCapacity; ++index) {
        journal.run(between + index);
    }
    const PassSerial now = journal.submit(QueueKind::Graphics, 3, 3, {"now"});
    CY_REQUIRE_EQ(now, old + kJournalPassCapacity);
    CY_CHECK(journal->record(old) == nullptr);
    CY_CHECK_EQ(journal.progress(now), PassProgress::NotBegun);
    journal.bind(now, "new pipeline", 2);
    CY_CHECK_EQ(journal->running_group(*journal->record(now)), 0U);
    journal.begin(now);
    CY_CHECK_EQ(journal.progress(now), PassProgress::Running);
}

CY_TEST_CASE("a torn word is unreadable, never taken for a state") {
    Journal journal;
    CY_REQUIRE(journal.ok());
    const PassSerial pass = journal.submit(QueueKind::Graphics, 1, 1, {"torn"});
    journal->write_word(pass, MarkerWord::Begun, pass ^ 0x5A5A0001U);
    CY_CHECK_EQ(journal.progress(pass), PassProgress::Unreadable);
    journal.begin(pass);
    journal->write_word(pass, MarkerWord::Ended, pass ^ 0x00FF0003U);
    CY_CHECK_EQ(journal.progress(pass), PassProgress::Unreadable);

    const std::string text = section(*journal, cy::rhi::DeviceFault{});
    CY_CHECK(has(text, "gpu_likely_pass: \"torn\" on graphics, frame 1, unreadable\n"));
    CY_CHECK(has(text, "half written"));
    CY_CHECK(has(text, " begun=0x00000001 ended=0x"));
}

CY_TEST_CASE("the report names the running pass and the pipeline of the draw group it was in") {
    Journal journal;
    CY_REQUIRE(journal.ok());
    const PassSerial first =
        journal.submit(QueueKind::Graphics, 796, 1591, {"depth", "shadows", "resolve"});
    const PassSerial shadows = first + 1;
    CY_CHECK_EQ(journal.bind(shadows, "shadow opaque", 10), 1U);
    CY_CHECK_EQ(journal.bind(shadows, "shadow opaque", 10), 0U);  // the one already bound
    CY_CHECK_EQ(journal.bind(shadows, "shadow foliage", 11), 2U);
    CY_CHECK_EQ(journal.bind(shadows, "shadow skinned", 12), 3U);
    journal.run(first);
    journal.begin(shadows);
    // The device has read as far as the third group; the second is still drawing.
    journal.groups(shadows, 3, 1);

    const std::string text = section(*journal, cy::rhi::DeviceFault{});
    CY_CHECK(in_order(text, {"gpu_loss: ",
                             "gpu_reason: ",
                             "gpu_likely_pass: \"shadows\" on graphics, frame 796, running\n",
                             "gpu_likely_because: ",
                             "gpu_likely_pipeline: \"shadow foliage\" code=0x",
                             "shader=\"some.shader\"",
                             "gpu_likely_draw_group: 2 of 3\n",
                             "gpu_fault: ",
                             "gpu_device: null device\n",
                             "gpu_driver: ",
                             "gpu_frame: ",
                             "gpu_memory: used=",
                             "gpu_passes: ",
                             "completed     frame=796 graphics submission=1591 \"depth\"",
                             "running       frame=796 graphics submission=1591 \"shadows\"",
                             "not-begun     frame=796 graphics submission=1591 \"resolve\"",
                             "gpu_graph: ",
                             "\"shadows\" frame=796",
                             "draw group 1 pipeline \"shadow opaque\"",
                             "draw group 3 pipeline \"shadow skinned\""}));
}

CY_TEST_CASE(
    "the draw group is the first not completed, and past the marked ones it is not known") {
    Journal journal;
    CY_REQUIRE(journal.ok());
    const PassSerial pass = journal.submit(QueueKind::Graphics, 1, 1, {"opaque"});
    const auto group = [&journal, pass] { return journal->running_group(*journal->record(pass)); };
    for (u32 index = 0; index < cy::rhi::kJournalGroupsPerPass; ++index) {
        journal.bind(pass, index % 2 == 0 ? "even" : "odd", index % 2);
    }
    CY_CHECK_EQ(group(), 0U);
    journal.groups(pass, 5, 2);
    CY_CHECK_EQ(group(), 3U);  // reached the fifth, and the third is still drawing
    journal.groups(pass, 5, 5);
    CY_CHECK_EQ(group(), 5U);  // finished the fifth and has not reached the sixth
    journal.groups(pass, cy::rhi::kJournalGroupsPerPass, cy::rhi::kJournalGroupsPerPass);
    CY_CHECK_EQ(group(), cy::rhi::kJournalGroupsPerPass);
    journal.bind(pass, "one more", 2);
    CY_CHECK_EQ(group(), 0U);
}

CY_TEST_CASE("without draw groups a pass's only pipeline is still named") {
    Journal journal;
    CY_REQUIRE(journal.ok());
    journal->attach(nullptr, MarkerLevel::Passes);
    const PassSerial pass = journal.submit(QueueKind::Graphics, 1, 1, {"opaque"});
    journal.bind(pass, "only", 1);
    journal.begin(pass);
    CY_CHECK(has(section(*journal, cy::rhi::DeviceFault{}), "gpu_likely_pipeline: \"only\""));
}

CY_TEST_CASE("without draw groups the report says how many pipelines it could be") {
    Journal journal;
    CY_REQUIRE(journal.ok());
    journal->attach(nullptr, MarkerLevel::Passes);
    const PassSerial pass = journal.submit(QueueKind::Graphics, 1, 1, {"opaque"});
    journal.bind(pass, "one", 1);
    journal.bind(pass, "another", 2);
    journal.begin(pass);
    CY_CHECK(has(section(*journal, cy::rhi::DeviceFault{}),
                 "gpu_likely_pipeline: <one of the pass's 2, listed below>\n"));
}

CY_TEST_CASE("each queue has its own state, and the oldest running pass is the one named") {
    Journal journal;
    CY_REQUIRE(journal.ok());
    const PassSerial old = journal.submit(QueueKind::Graphics, 4, 8, {"frame 4 tail"});
    const PassSerial light = journal.submit(QueueKind::AsyncCompute, 5, 3, {"lights", "cluster"});
    const PassSerial draw = journal.submit(QueueKind::Graphics, 5, 9, {"depth", "opaque"});
    journal.run(old);
    journal.run(light);
    journal.begin(light + 1);
    journal.run(draw);
    journal.begin(draw + 1);

    cy::rhi::DeviceFault fault;
    fault.queues[0] = cy::rhi::QueueProgress{true, 9, 8, true};
    fault.queues[1] = cy::rhi::QueueProgress{true, 3, 0, false};
    const std::string text = section(*journal, fault);
    CY_CHECK(has(text, "gpu_likely_pass: \"cluster\" on async-compute, frame 5, running\n"));
    // Frame 4 had completed, so the listing starts at frame 5 and its pass is not counted.
    CY_CHECK(
        in_order(text, {"  graphics submitted=9 completed=8 not-submitted=0 not-begun=0 running=1 "
                        "completed=1",
                        "last submitted pass: \"opaque\" frame=5 submission=9\n",
                        "last completed pass: \"depth\" frame=5 submission=9\n",
                        "  async-compute submitted=3 completed=unknown not-submitted=0 not-begun=0 "
                        "running=1 completed=1",
                        "last submitted pass: \"cluster\"", "last completed pass: \"lights\""}));
    CY_CHECK(!has(text, "\"frame 4 tail\" frame=4\n    draw"));
    CY_CHECK(!has(text, "completed     frame=4"));
    CY_CHECK(!has(text, "transfer submitted"));  // a queue the device has not
}

CY_TEST_CASE("a loss between passes and one after them all are told apart from one inside a pass") {
    Journal journal;
    CY_REQUIRE(journal.ok());
    CY_CHECK(has(section(*journal, cy::rhi::DeviceFault{}),
                 "gpu_likely_pass: <none: the device was marking no pass>\n"));
    const PassSerial first = journal.submit(QueueKind::Graphics, 1, 1, {"one", "two"});
    journal.run(first);
    const std::string between = section(*journal, cy::rhi::DeviceFault{});
    CY_CHECK(has(between, "gpu_likely_pass: \"two\" on graphics, frame 1, not-begun\n"));
    CY_CHECK(has(between, "no pass was running"));
    journal.run(first + 1);
    const std::string after = section(*journal, cy::rhi::DeviceFault{});
    CY_CHECK(has(after, "gpu_likely_pass: \"two\" on graphics, frame 1, completed\n"));
    CY_CHECK(has(after, "outside the render graph"));
}

CY_TEST_CASE("resources, their states and the barriers before the pass are in the report") {
    Journal journal;
    CY_REQUIRE(journal.ok());
    const PassSerial pass = journal.submit(QueueKind::Graphics, 1, 1, {"shade"});
    cy::rhi::JournalUse use;
    use.resource.assign("gbuffer normals");
    use.access = "FragmentSampledRead";
    use.format = "Rgba8Unorm";
    use.width = 1920;
    use.height = 1080;
    journal->note_use(pass, use);
    use = cy::rhi::JournalUse{};
    use.resource.assign("lights");
    use.access = "ComputeStorageWrite";
    use.bytes = 4096;
    use.write = true;
    journal->note_use(pass, use);
    journal->note_barrier(pass, "gbuffer normals", "ColorAttachment", "ShaderReadOnly", false);
    for (u32 index = 1; index < cy::rhi::kJournalBarriersPerPass + 3; ++index) {
        journal->note_barrier(pass, "lights", "written", "read", true);
    }
    CY_CHECK(
        in_order(section(*journal, cy::rhi::DeviceFault{}),
                 {"reads \"gbuffer normals\" as FragmentSampledRead 1920x1080 Rgba8Unorm\n",
                  "writes \"lights\" as ComputeStorageWrite 4096 bytes\n",
                  "barrier before it: \"gbuffer normals\" ColorAttachment -> ShaderReadOnly\n",
                  "\"lights\" written -> read, between two queues\n", "and 3 more barriers\n"}));
}

CY_TEST_CASE("the driver's account of the fault is in the report, and its absence is said") {
    Journal journal;
    CY_REQUIRE(journal.ok());
    CY_CHECK(has(section(*journal, cy::rhi::DeviceFault{}),
                 "gpu_fault: <the driver has no fault report>\n"));
    cy::rhi::DeviceFault fault;
    fault.reason = "VK_ERROR_DEVICE_LOST";
    fault.code = -4;
    fault.where = "vkWaitSemaphores (frame pacing)";
    fault.fault_source = "VK_EXT_device_fault";
    fault.description.assign("MMU fault");
    fault.address_count = 1;
    fault.addresses[0] = cy::rhi::FaultAddress{"invalid read", 0xDEAD0000ULL, 4096};
    fault.vendor_count = 1;
    fault.vendors[0].description.assign("ctx switch timeout");
    fault.vendors[0].code = 109;
    CY_CHECK(
        in_order(section(*journal, fault),
                 {"gpu_loss: the graphics driver reported the device lost\n",
                  "gpu_reason: VK_ERROR_DEVICE_LOST (-4) from vkWaitSemaphores (frame pacing)\n",
                  "gpu_fault: MMU fault, by VK_EXT_device_fault\n",
                  "address 0x00000000dead0000 invalid read, known to 4096 bytes\n",
                  "vendor code=0x6d data=0x0 \"ctx switch timeout\"\n"}));
}

CY_TEST_CASE("only the first call that sees the loss is told to report it") {
    Journal journal;
    CY_REQUIRE(journal.ok());
    CY_CHECK_FALSE(journal->lost());
    CY_CHECK(journal->mark_lost());
    CY_CHECK(journal->lost());
    CY_CHECK_FALSE(journal->mark_lost());
}

CY_TEST_CASE("an injected loss says it is simulated, and a hang does not claim the driver's word") {
    Journal journal;
    CY_REQUIRE(journal.ok());
    cy::rhi::DeviceFault fault;
    fault.kind = cy::rhi::LossKind::Injected;
    CY_CHECK(has(section(*journal, fault), "gpu_loss: SIMULATED: "));
    fault.kind = cy::rhi::LossKind::Hang;
    CY_CHECK(
        has(section(*journal, fault), "gpu_loss: the graphics device stopped making progress\n"));
}

CY_TEST_CASE("a section that does not fit is cut at a line and keeps the diagnosis") {
    Journal journal;
    CY_REQUIRE(journal.ok());
    const PassSerial first =
        journal.submit(QueueKind::Graphics, 1, 1, std::vector<const char*>(100, "a pass"));
    journal.begin(first);
    const std::string text = section(*journal, cy::rhi::DeviceFault{}, 2048);
    CY_CHECK_LT(text.size(), 2048U);
    CY_CHECK(has(text, "gpu_likely_pass: \"a pass\""));
    CY_CHECK(text.ends_with("\ngpu_truncated: the rest did not fit\n"));
}

CY_TEST_CASE("marking switched off journals nothing") {
    Journal journal;
    CY_REQUIRE(journal.ok());
    journal->attach(nullptr, MarkerLevel::Off);
    CY_CHECK_EQ(journal->reserve(QueueKind::Graphics, 1, 4), 0U);
    CY_CHECK(journal->in_order().empty());
}

CY_TEST_CASE("what the environment asks of a device is read whole or not at all") {
    cy::rhi::InjectedLoss loss;
    CY_CHECK(cy::rhi::parse_injected_loss("12", loss));
    CY_CHECK_EQ(loss.at_submission, 12U);
    CY_CHECK_EQ(loss.running_group, 1U);
    CY_CHECK(cy::rhi::parse_injected_loss("7:3:2:torn", loss));
    CY_CHECK_EQ(loss.at_submission, 7U);
    CY_CHECK_EQ(loss.completed_passes, 3U);
    CY_CHECK_EQ(loss.running_group, 2U);
    CY_CHECK(loss.torn);
    for (const char* text : {"", "0", "-1", "x", "7:", "7:3:2:tor", "7:3:2:1"}) {
        CY_CHECK(!cy::rhi::parse_injected_loss(text, loss));
    }
    CY_CHECK(!cy::rhi::parse_injected_loss(nullptr, loss));
    CY_CHECK_EQ(loss.at_submission, 7U);

    MarkerLevel level = MarkerLevel::DrawGroups;
    CY_CHECK(!cy::rhi::parse_marker_level("some", level));
    CY_CHECK(!cy::rhi::parse_marker_level(nullptr, level));
    CY_CHECK_EQ(level, MarkerLevel::DrawGroups);
    CY_CHECK(cy::rhi::parse_marker_level("off", level));
    CY_CHECK_EQ(level, MarkerLevel::Off);
}

CY_TEST_CASE("a wait is a hang only when nothing moves for the whole limit") {
    cy::rhi::HangWatch watch(3 * cy::rhi::HangWatch::kSliceNs);
    CY_CHECK(!watch.slice_expired(10));  // the first look is what the next are compared with
    CY_CHECK(!watch.slice_expired(10));
    CY_CHECK(!watch.slice_expired(10));
    CY_CHECK(!watch.slice_expired(11));  // it moved: counted again from here
    CY_CHECK(!watch.slice_expired(11));
    CY_CHECK(!watch.slice_expired(11));
    CY_CHECK(watch.slice_expired(11));
    CY_CHECK_GT(cy::rhi::default_hang_limit_ns(true), cy::rhi::default_hang_limit_ns(false));
}
