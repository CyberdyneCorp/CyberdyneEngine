// SPDX-License-Identifier: MIT
// The device's markers, the waits that cannot outlive it, and what is gathered when it is removed.
//
// `diagnostics-profiling-and-crash` — "Graphics device diagnostics". The marker layout and the
// report are the RHI's (device_journal.h, device_loss.h); this file is the Direct3D 12 half.
//
// WHY NOT DRED'S OWN BREADCRUMBS. They know an operation's kind and its place in a command list,
// and neither the pass nor the pipeline. The RHI's markers know both. DRED is asked for the one
// thing they cannot give: the page fault, and which allocations its address belonged to.

#include "d3d12_internal.h"

#include <algorithm>
#include <cstdio>

namespace cy::rhi::d3d12 {
namespace {

/// A heap opened over the process's own memory has to be a whole number of 64 KiB.
constexpr u64 kMarkerHeapBytes = 512ULL * 1024ULL;
static_assert(kMarkerWordCount * sizeof(u32) <= kMarkerHeapBytes);

[[nodiscard]] const char* removal_name(HRESULT reason) noexcept {
    switch (reason) {
        case DXGI_ERROR_DEVICE_HUNG:
            return "DXGI_ERROR_DEVICE_HUNG";
        case DXGI_ERROR_DEVICE_REMOVED:
            return "DXGI_ERROR_DEVICE_REMOVED";
        case DXGI_ERROR_DEVICE_RESET:
            return "DXGI_ERROR_DEVICE_RESET";
        case DXGI_ERROR_DRIVER_INTERNAL_ERROR:
            return "DXGI_ERROR_DRIVER_INTERNAL_ERROR";
        case DXGI_ERROR_INVALID_CALL:
            return "DXGI_ERROR_INVALID_CALL";
        default:
            break;
    }
    return "an unnamed reason";
}

/// The allocations DRED ties to the faulting address, as the vendor's entries of the report.
void note_allocations(DeviceFault& fault, const D3D12_DRED_ALLOCATION_NODE* node,
                      const char* what) noexcept {
    for (; node != nullptr && fault.vendor_count < kMaxVendorFaults; node = node->pNext) {
        VendorFault& entry = fault.vendors[fault.vendor_count++];
        char text[96] = {};
        std::snprintf(text, sizeof(text), "%s \"%s\"", what,
                      node->ObjectNameA != nullptr ? node->ObjectNameA : "unnamed");
        entry.description.assign(text);
        entry.code = static_cast<u64>(node->AllocationType);
    }
}

}  // namespace

// --- Markers
// --------------------------------------------------------------------------------------

void D3D12Device::ask_for_page_faults() const noexcept {
    ComPtr<ID3D12DeviceRemovedExtendedDataSettings> settings;
    if (description_.markers != MarkerLevel::Off &&
        SUCCEEDED(D3D12GetDebugInterface(IID_PPV_ARGS(&settings)))) {
        settings->SetPageFaultEnablement(D3D12_DRED_ENABLEMENT_FORCED_ON);
    }
}

MarkerMemory::~MarkerMemory() {
    buffer.Reset();
    heap.Reset();
    if (words != nullptr) {
        (void)VirtualFree(words, 0, MEM_RELEASE);
    }
}

Status D3D12Device::create_markers() noexcept {
    if (Status created = journal_.create(); !created) {
        return created;
    }
    hang_limit_ns_ = description_.hang_limit_ns != 0 ? description_.hang_limit_ns
                                                     : default_hang_limit_ns(software_adapter_);
    // Without markers the report still has the driver's reason and every queue's state.
    const bool made = description_.markers != MarkerLevel::Off && create_marker_buffer();
    journal_.attach(made ? markers_.words : nullptr,
                    made ? description_.markers : MarkerLevel::Off);
    return ok();
}

bool D3D12Device::create_marker_buffer() noexcept {
    // THE PROCESS'S OWN MEMORY, not a readback heap: a removed device takes its heaps with it, and
    // the markers are read after that.
    ComPtr<ID3D12Device3> device;
    if (FAILED(device_.As(&device))) {
        return false;
    }
    markers_.words = static_cast<u32*>(
        VirtualAlloc(nullptr, kMarkerHeapBytes, MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE));
    if (markers_.words == nullptr ||
        FAILED(device->OpenExistingHeapFromAddress(markers_.words, IID_PPV_ARGS(&markers_.heap)))) {
        return false;
    }
    D3D12_RESOURCE_DESC desc{};
    desc.Dimension = D3D12_RESOURCE_DIMENSION_BUFFER;
    desc.Width = kMarkerHeapBytes;
    desc.Height = 1;
    desc.DepthOrArraySize = 1;
    desc.MipLevels = 1;
    desc.Format = DXGI_FORMAT_UNKNOWN;
    desc.SampleDesc.Count = 1;
    desc.Layout = D3D12_TEXTURE_LAYOUT_ROW_MAJOR;
    // Every heap opened from an address is a cross-adapter one, and its resources must say so.
    desc.Flags = D3D12_RESOURCE_FLAG_ALLOW_CROSS_ADAPTER;
    if (FAILED(device_->CreatePlacedResource(markers_.heap.Get(), 0, &desc,
                                             D3D12_RESOURCE_STATE_COPY_DEST, nullptr,
                                             IID_PPV_ARGS(&markers_.buffer)))) {
        return false;
    }
    (void)markers_.buffer->SetName(L"cy.breadcrumbs");
    D3D12_FEATURE_DATA_D3D12_OPTIONS3 options{};
    if (FAILED(device_->CheckFeatureSupport(D3D12_FEATURE_D3D12_OPTIONS3, &options,
                                            sizeof(options)))) {
        return false;
    }
    marker_lists_ = options.WriteBufferImmediateSupportFlags;
    return marker_lists_ != D3D12_COMMAND_LIST_SUPPORT_FLAG_NONE;
}

void D3D12CommandBuffer::write_marker(PassSerial pass, MarkerWord word, u32 value,
                                      u32 group) noexcept {
    if (pass == 0 || !marker_list) {
        return;
    }
    const bool after = word == MarkerWord::Ended || word == MarkerWord::GroupEnded;
    D3D12_WRITEBUFFERIMMEDIATE_PARAMETER parameter{};
    parameter.Dest =
        device_->marker_address() + (u64{marker_index(pass, word, group)} * sizeof(u32));
    parameter.Value = value;
    const D3D12_WRITEBUFFERIMMEDIATE_MODE mode = after ? D3D12_WRITEBUFFERIMMEDIATE_MODE_MARKER_OUT
                                                       : D3D12_WRITEBUFFERIMMEDIATE_MODE_MARKER_IN;
    marker_list->WriteBufferImmediate(1, &parameter, &mode);
}

void D3D12CommandBuffer::begin_pass_marker(PassSerial pass) noexcept {
    scope_pass(pass);
    if (pass == 0) {
        return;
    }
    first_pass_ = first_pass_ == 0 ? pass : first_pass_;
    ++pass_count_;
    write_marker(pass, MarkerWord::Begun, pass);
}

void D3D12CommandBuffer::end_pass_marker(PassSerial pass) noexcept {
    scope_pass(0);
    write_marker(pass, MarkerWord::Ended, pass);
}

void D3D12CommandBuffer::mark_pipeline(u32 pipeline) noexcept {
    DeviceJournal& journal = *device_->journal();
    const u32 group = pass_ != 0 ? journal.note_pipeline(pass_, pipeline) : 0;
    if (group == 0 || journal.level() != MarkerLevel::DrawGroups) {
        return;
    }
    // Past the words there are, the pass still says how many groups it has.
    if (group > 1 && group - 1 <= kJournalGroupsPerPass) {
        write_marker(pass_, MarkerWord::GroupEnded, pass_, group - 1);
    }
    if (group <= kJournalGroupsPerPass) {
        write_marker(pass_, MarkerWord::GroupBegun, pass_, group);
    }
}

void D3D12Device::attach_markers(D3D12CommandBuffer& command) const noexcept {
    const u32 bit = command.queue() == QueueKind::Graphics
                        ? static_cast<u32>(D3D12_COMMAND_LIST_SUPPORT_FLAG_DIRECT)
                    : command.queue() == QueueKind::AsyncCompute
                        ? static_cast<u32>(D3D12_COMMAND_LIST_SUPPORT_FLAG_COMPUTE)
                        : static_cast<u32>(D3D12_COMMAND_LIST_SUPPORT_FLAG_COPY);
    if (journal_.level() != MarkerLevel::Off && (static_cast<u32>(marker_lists_) & bit) != 0) {
        (void)command.list.As(&command.marker_list);
    }
}

u32 D3D12Device::journal_pipeline(const char* name, const D3D12ShaderModule* first,
                                  const D3D12ShaderModule* second) noexcept {
    PipelineIdentity identity;
    identity.name.assign(name);
    const D3D12ShaderModule* const modules[] = {first, second};
    for (u32 index = 0; index < 2; ++index) {
        if (modules[index] == nullptr) {
            continue;
        }
        identity.shaders[index].assign(modules[index]->name.text);
        for (const u8 byte : modules[index]->bytecode) {
            identity.code_hash = (identity.code_hash ^ byte) * 1'099'511'628'211ULL;
        }
    }
    return journal_.register_pipeline(identity);
}

// --- Waits
// ----------------------------------------------------------------------------------------

u64 D3D12Device::completed_value(u32 queue, bool& known) const noexcept {
    // A removed device answers all ones, which a comparison would take for "everything is done".
    const u64 value = timelines_[queue] ? timelines_[queue]->GetCompletedValue() : ~0ULL;
    known = value != ~0ULL;
    return known ? value : 0;
}

bool D3D12Device::stalled(HangWatch& watch) const noexcept {
    bool pending = false;
    u64 progress = journal_.progress_sum();
    for (u32 queue = 0; queue < kQueueKindCount; ++queue) {
        bool known = false;
        const u64 completed = completed_value(queue, known);
        pending = pending || (known && completed < timeline_values_[queue]);
        progress += completed;
    }
    return pending && watch.slice_expired(progress);
}

Status D3D12Device::wait_bounded(ID3D12Fence* fence, u64 value, HANDLE event, u64 timeout_ns,
                                 const char* what) noexcept {
    const bool bounded = timeout_ns != ~0ULL;
    u64 left = timeout_ns;
    HangWatch watch(hang_limit_ns_);
    while (true) {
        if (journal_.lost()) {
            return make_unexpected(device_lost_error());
        }
        const u64 completed = fence->GetCompletedValue();
        if (completed == ~0ULL) {
            return failed(ErrorCode::Unavailable, "a D3D12 fence reports a removed device", what);
        }
        if (completed >= value) {
            return ok();
        }
        if (FAILED(fence->SetEventOnCompletion(value, event))) {
            return failed(ErrorCode::Unavailable, "a D3D12 wait could not arm its event", what);
        }
        const u64 slice = std::min(HangWatch::kSliceNs, left);
        // Rounded up, so that a wait of less than a millisecond is one.
        const auto milliseconds = static_cast<DWORD>((slice + 999'999ULL) / 1'000'000ULL);
        // Woken, by this value or by one an earlier wait gave up on: asked again above.
        if (WaitForSingleObject(event, milliseconds) == WAIT_OBJECT_0) {
            continue;
        }
        if (bounded) {
            left -= slice;
            if (left == 0) {
                return fail(ErrorCode::Timeout, "a D3D12 wait timed out");
            }
        }
        if (stalled(watch)) {
            lose(LossKind::Hang, DXGI_ERROR_DEVICE_HUNG, what);
            return make_unexpected(device_lost_error());
        }
    }
}

// --- Loss
// -----------------------------------------------------------------------------------------

Unexpected<Error> D3D12Device::failed(ErrorCode code, const char* message,
                                      const char* where) noexcept {
    const HRESULT reason = device_ ? device_->GetDeviceRemovedReason() : S_OK;
    if (SUCCEEDED(reason)) {
        return fail(code, message);
    }
    lose(LossKind::Reported, reason, where);
    return make_unexpected(device_lost_error());
}

void D3D12Device::read_driver_fault(DeviceFault& fault) const noexcept {
    ComPtr<ID3D12DeviceRemovedExtendedData> data;
    if (FAILED(device_.As(&data))) {
        return;
    }
    fault.fault_source = "DRED";
    if (fault.kind != LossKind::Reported) {
        fault.description.assign("not asked: the device was not reported removed");
        return;
    }
    D3D12_DRED_PAGE_FAULT_OUTPUT page{};
    if (FAILED(data->GetPageFaultAllocationOutput(&page)) || page.PageFaultVA == 0) {
        fault.description.assign("no page fault was recorded");
        return;
    }
    fault.description.assign("a page fault");
    fault.address_count = 1;
    fault.addresses[0] = FaultAddress{"page fault", page.PageFaultVA, 0};
    note_allocations(fault, page.pHeadExistingAllocationNode, "existing allocation");
    note_allocations(fault, page.pHeadRecentFreedAllocationNode, "recently freed allocation");
}

void D3D12Device::read_memory_budget() noexcept {
    ComPtr<IDXGIAdapter3> adapter;
    DXGI_QUERY_VIDEO_MEMORY_INFO info{};
    if (adapter_ && SUCCEEDED(adapter_.As(&adapter)) &&
        SUCCEEDED(adapter->QueryVideoMemoryInfo(0, DXGI_MEMORY_SEGMENT_GROUP_LOCAL, &info))) {
        memory_.device_heap_used = info.CurrentUsage;
        memory_.device_heap_budget = info.Budget;
    }
}

void D3D12Device::lose(LossKind kind, HRESULT reason, const char* where) noexcept {
    if (!journal_.mark_lost()) {
        return;
    }
    DeviceFault fault;
    fault.kind = kind;
    fault.where = where;
    fault.code = reason;
    fault.reason = loss_reason(kind, removal_name(reason));
    fault.marker_source = "WriteBufferImmediate";
    for (u32 queue = 0; queue < kQueueKindCount; ++queue) {
        QueueProgress& progress = fault.queues[queue];
        progress.present = queues_[queue] != nullptr;
        progress.submitted = timeline_values_[queue];
        progress.completed = completed_value(queue, progress.completed_known);
    }
    read_driver_fault(fault);
    read_memory_budget();
    report_device_loss(*allocator_, *this, journal_, fault);
}

bool D3D12Device::journal_submission(Span<const CommandBufferHandle> buffers,
                                     u64 timeline) noexcept {
    PassSerial first = 0;
    u32 count = 0;
    for (const CommandBufferHandle handle : buffers) {
        const D3D12CommandBuffer* buffer = command_buffers_.resolve(handle);
        if (buffer != nullptr && buffer->first_pass() != 0) {
            journal_.note_submitted(buffer->first_pass(), buffer->pass_count(), timeline);
            first = first == 0 ? buffer->first_pass() : first;
            count += buffer->pass_count();
        }
    }
    ++submissions_;
    const InjectedLoss& injected = description_.injected_loss;
    if (injected.at_submission == 0 || submissions_ != injected.at_submission) {
        return false;
    }
    // The device is healthy: what it is still running finishes before everything is released.
    (void)wait_idle();
    write_injected_markers(journal_, injected, first, count);
    lose(LossKind::Injected, S_OK, "ExecuteCommandLists");
    return true;
}

}  // namespace cy::rhi::d3d12
