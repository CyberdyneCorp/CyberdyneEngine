// SPDX-License-Identifier: MIT
// The device's markers, the waits that cannot outlive it, and what is gathered when it is lost.
//
// `diagnostics-profiling-and-crash` — "Graphics device diagnostics". The marker layout and the
// report are the RHI's (device_journal.h, device_loss.h); this file is the Vulkan half: which
// command writes a word, which calls can say the device is lost, and what the driver knows about
// the fault.

#include "vulkan_device.h"

#include <algorithm>

namespace cy::rhi::vulkan {
namespace {

[[nodiscard]] const char* address_kind(VkDeviceFaultAddressTypeEXT type) noexcept {
    switch (type) {
        case VK_DEVICE_FAULT_ADDRESS_TYPE_READ_INVALID_EXT:
            return "invalid read";
        case VK_DEVICE_FAULT_ADDRESS_TYPE_WRITE_INVALID_EXT:
            return "invalid write";
        case VK_DEVICE_FAULT_ADDRESS_TYPE_EXECUTE_INVALID_EXT:
            return "invalid execute";
        case VK_DEVICE_FAULT_ADDRESS_TYPE_INSTRUCTION_POINTER_UNKNOWN_EXT:
            return "instruction pointer";
        case VK_DEVICE_FAULT_ADDRESS_TYPE_INSTRUCTION_POINTER_INVALID_EXT:
            return "invalid instruction pointer";
        case VK_DEVICE_FAULT_ADDRESS_TYPE_INSTRUCTION_POINTER_FAULT_EXT:
            return "faulting instruction pointer";
        default:
            break;
    }
    return "unclassified address";
}

}  // namespace

// --- Markers
// --------------------------------------------------------------------------------------

MarkerLevel VulkanDevice::choose_marker_level(MarkerLevel asked) const noexcept {
    // Without the extension a marker is a transfer, which a render pass does not admit.
    return !buffer_marker_ && asked == MarkerLevel::DrawGroups ? MarkerLevel::Passes : asked;
}

void VulkanDevice::write_marker(VkCommandBuffer commands, PassSerial pass, MarkerWord word,
                                u32 value, u32 group) const noexcept {
    if (pass == 0 || breadcrumb_buffer_ == VK_NULL_HANDLE) {
        return;
    }
    const VkDeviceSize offset =
        static_cast<VkDeviceSize>(marker_index(pass, word, group)) * sizeof(u32);
    const bool after = word == MarkerWord::Ended || word == MarkerWord::GroupEnded;
    if (buffer_marker_) {
        vkCmdWriteBufferMarkerAMD(
            commands,
            after ? VK_PIPELINE_STAGE_BOTTOM_OF_PIPE_BIT : VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT,
            breadcrumb_buffer_, offset, value);
        return;
    }
    // A transfer waits for nothing on its own, so the marker that says "completed" needs the
    // barrier that makes it true. The one that says "begun" does not.
    if (after) {
        VkMemoryBarrier2 barrier{};
        barrier.sType = VK_STRUCTURE_TYPE_MEMORY_BARRIER_2;
        barrier.srcStageMask = VK_PIPELINE_STAGE_2_ALL_COMMANDS_BIT;
        barrier.dstStageMask = VK_PIPELINE_STAGE_2_TRANSFER_BIT;
        barrier.srcAccessMask = VK_ACCESS_2_TRANSFER_WRITE_BIT;
        barrier.dstAccessMask = VK_ACCESS_2_TRANSFER_WRITE_BIT;
        VkDependencyInfo dependency{};
        dependency.sType = VK_STRUCTURE_TYPE_DEPENDENCY_INFO;
        dependency.memoryBarrierCount = 1;
        dependency.pMemoryBarriers = &barrier;
        vkCmdPipelineBarrier2(commands, &dependency);
    }
    vkCmdFillBuffer(commands, breadcrumb_buffer_, offset, sizeof(u32), value);
}

void VulkanCommandBuffer::begin_pass_marker(PassSerial pass) noexcept {
    scope_pass(pass);
    if (pass == 0) {
        return;
    }
    first_pass_ = first_pass_ == 0 ? pass : first_pass_;
    ++pass_count_;
    device_->write_marker(commands_, pass, MarkerWord::Begun, pass);
}

void VulkanCommandBuffer::end_pass_marker(PassSerial pass) noexcept {
    scope_pass(0);
    device_->write_marker(commands_, pass, MarkerWord::Ended, pass);
}

void VulkanCommandBuffer::mark_pipeline(u32 pipeline) noexcept {
    DeviceJournal& journal = *device_->journal();
    const u32 group = pass_ != 0 ? journal.note_pipeline(pass_, pipeline) : 0;
    if (group == 0 || journal.level() != MarkerLevel::DrawGroups) {
        return;
    }
    // Past the words there are, the pass still says how many groups it has.
    if (group > 1 && group - 1 <= kJournalGroupsPerPass) {
        device_->write_marker(commands_, pass_, MarkerWord::GroupEnded, pass_, group - 1);
    }
    if (group <= kJournalGroupsPerPass) {
        device_->write_marker(commands_, pass_, MarkerWord::GroupBegun, pass_, group);
    }
}

u32 VulkanDevice::journal_pipeline(const char* name, const VulkanShaderModule* first,
                                   const VulkanShaderModule* second) noexcept {
    PipelineIdentity identity;
    identity.name.assign(name);
    const VulkanShaderModule* const modules[] = {first, second};
    for (u32 index = 0; index < 2; ++index) {
        if (modules[index] != nullptr) {
            identity.shaders[index].assign(modules[index]->name.text);
            identity.code_hash =
                (identity.code_hash * 1099511628211ULL) ^ modules[index]->code_hash;
        }
    }
    return journal_.register_pipeline(identity);
}

bool VulkanDevice::journal_submission(Span<const CommandBufferHandle> buffers,
                                      u64 timeline) noexcept {
    PassSerial first = 0;
    u32 count = 0;
    for (const CommandBufferHandle handle : buffers) {
        const VulkanCommandBuffer* buffer = command_buffers_.resolve(handle);
        if (buffer != nullptr && buffer->first_pass() != 0) {
            journal_.note_submitted(buffer->first_pass(), buffer->pass_count(), timeline);
            first = first == 0 ? buffer->first_pass() : first;
            count += buffer->pass_count();
        }
    }
    return lose_as_asked(first, count);
}

// --- Waits
// ----------------------------------------------------------------------------------------

u64 VulkanDevice::completed_value(u32 queue, bool& known) const noexcept {
    u64 value = 0;
    known = timelines_[queue] != VK_NULL_HANDLE &&
            vkGetSemaphoreCounterValue(device_, timelines_[queue], &value) == VK_SUCCESS;
    // A driver may answer a lost device's counter with all ones.
    known = known && value <= timeline_values_[queue];
    return known ? value : 0;
}

bool VulkanDevice::stalled(HangWatch& watch) const noexcept {
    bool pending = false;
    u64 progress = journal_.progress_sum();
    for (u32 queue = 0; queue < kQueueKindCount; ++queue) {
        bool known = false;
        const u64 completed = completed_value(queue, known);
        pending = pending || (known && completed < submitted_values_[queue]);
        progress += completed;
    }
    // With nothing submitted that has not completed, what is waited for is not the device's work.
    return pending && watch.slice_expired(progress);
}

Status VulkanDevice::wait_bounded(const WaitTarget& target, u64 timeout_ns,
                                  const char* what) noexcept {
    if (journal_.lost()) {
        return make_unexpected(device_lost_error());
    }
    const bool bounded = timeout_ns != 0 && timeout_ns != ~0ULL;
    const u64 slice = bounded ? timeout_ns : HangWatch::kSliceNs;
    HangWatch watch(hang_limit_ns_);
    while (true) {
        const VkResult result = target.semaphores != nullptr
                                    ? vkWaitSemaphores(device_, target.semaphores, slice)
                                    : vkWaitForFences(device_, 1, &target.fence, VK_TRUE, slice);
        if (result == VK_SUCCESS) {
            return ok();
        }
        if (result != VK_TIMEOUT || bounded) {
            return make_unexpected(failed(result, what));
        }
        if (stalled(watch)) {
            lose(LossKind::Hang, VK_TIMEOUT, what);
            return make_unexpected(device_lost_error());
        }
    }
}

Status VulkanDevice::wait_idle() {
    VkSemaphore semaphores[kQueueKindCount] = {};
    u64 values[kQueueKindCount] = {};
    u32 count = 0;
    for (u32 queue = 0; queue < kQueueKindCount; ++queue) {
        if (submitted_values_[queue] != 0) {
            semaphores[count] = timelines_[queue];
            values[count] = submitted_values_[queue];
            ++count;
        }
    }
    VkSemaphoreWaitInfo wait{};
    wait.sType = VK_STRUCTURE_TYPE_SEMAPHORE_WAIT_INFO;
    wait.semaphoreCount = count;
    wait.pSemaphores = semaphores;
    wait.pValues = values;
    // THE TIMELINES FIRST, because vkDeviceWaitIdle takes no limit and a hung device never answers
    // it. With every submission complete, what is left for it is presentation.
    if (Status waited =
            count != 0 ? wait_bounded(WaitTarget{&wait, VK_NULL_HANDLE}, 0, "wait_idle") : ok();
        !waited) {
        return waited;
    }
    if (journal_.lost()) {
        return make_unexpected(device_lost_error());
    }
    if (const VkResult result = vkDeviceWaitIdle(device_); result != VK_SUCCESS) {
        return make_unexpected(failed(result, "vkDeviceWaitIdle"));
    }
    return ok();
}

// --- Loss
// -----------------------------------------------------------------------------------------

Error VulkanDevice::failed(VkResult result, const char* what) noexcept {
    if (result != VK_ERROR_DEVICE_LOST) {
        return error_from(result, what);
    }
    lose(LossKind::Reported, result, what);
    return device_lost_error();
}

void VulkanDevice::read_driver_fault(DeviceFault& fault) const noexcept {
    if (!device_fault_) {
        return;
    }
    fault.fault_source = VK_EXT_DEVICE_FAULT_EXTENSION_NAME;
    // Defined only for a device the API has called lost.
    if (fault.kind != LossKind::Reported) {
        fault.description.assign("not asked: the driver has not reported the device lost");
        return;
    }
    VkDeviceFaultCountsEXT counts{};
    counts.sType = VK_STRUCTURE_TYPE_DEVICE_FAULT_COUNTS_EXT;
    if (vkGetDeviceFaultInfoEXT(device_, &counts, nullptr) < 0) {
        fault.description.assign("the driver refused to answer");
        return;
    }
    VkDeviceFaultAddressInfoEXT addresses[kMaxFaultAddresses] = {};
    VkDeviceFaultVendorInfoEXT vendors[kMaxVendorFaults] = {};
    counts.addressInfoCount = std::min(counts.addressInfoCount, kMaxFaultAddresses);
    counts.vendorInfoCount = std::min(counts.vendorInfoCount, kMaxVendorFaults);
    counts.vendorBinarySize = 0;
    VkDeviceFaultInfoEXT info{};
    info.sType = VK_STRUCTURE_TYPE_DEVICE_FAULT_INFO_EXT;
    info.pAddressInfos = addresses;
    info.pVendorInfos = vendors;
    // VK_INCOMPLETE is a success here: it says there was more than was asked for.
    if (vkGetDeviceFaultInfoEXT(device_, &counts, &info) < 0) {
        fault.description.assign("the driver refused to answer");
        return;
    }
    fault.description.assign(info.description);
    fault.address_count = std::min(counts.addressInfoCount, kMaxFaultAddresses);
    for (u32 index = 0; index < fault.address_count; ++index) {
        fault.addresses[index] =
            FaultAddress{address_kind(addresses[index].addressType),
                         addresses[index].reportedAddress, addresses[index].addressPrecision};
    }
    fault.vendor_count = std::min(counts.vendorInfoCount, kMaxVendorFaults);
    for (u32 index = 0; index < fault.vendor_count; ++index) {
        fault.vendors[index].description.assign(vendors[index].description);
        fault.vendors[index].code = vendors[index].vendorFaultCode;
        fault.vendors[index].data = vendors[index].vendorFaultData;
    }
}

void VulkanDevice::lose(LossKind kind, VkResult result, const char* where) noexcept {
    if (!journal_.mark_lost()) {
        return;
    }
    hung_ = kind == LossKind::Hang;
    DeviceFault fault;
    fault.kind = kind;
    fault.where = where;
    fault.code = result;
    fault.reason = loss_reason(kind, "VK_ERROR_DEVICE_LOST");
    fault.marker_source =
        buffer_marker_ ? VK_AMD_BUFFER_MARKER_EXTENSION_NAME : "vkCmdFillBuffer behind a barrier";
    for (u32 queue = 0; queue < kQueueKindCount; ++queue) {
        QueueProgress& progress = fault.queues[queue];
        progress.present = queue_present_[queue];
        progress.submitted = timeline_values_[queue];
        progress.completed = completed_value(queue, progress.completed_known);
    }
    read_driver_fault(fault);
    report_device_loss(*allocator_, *this, journal_, fault);
}

bool VulkanDevice::lose_as_asked(PassSerial first_pass, u32 pass_count) noexcept {
    ++submissions_;
    if (injected_.at_submission == 0 || submissions_ != injected_.at_submission) {
        return false;
    }
    // The device is healthy and the caller is about to release everything it was given, so what it
    // is still running finishes first. The lost submission is never handed over.
    (void)vkDeviceWaitIdle(device_);
    write_injected_markers(journal_, injected_, first_pass, pass_count);
    lose(LossKind::Injected, VK_ERROR_DEVICE_LOST, "vkQueueSubmit2");
    return true;
}

}  // namespace cy::rhi::vulkan
