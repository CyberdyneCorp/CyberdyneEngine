// SPDX-License-Identifier: MIT
// What a compiled effect says of itself. Apart from compile.cpp, so that a program that only runs
// one links no compiler.

#include <cy/vfx/compile.h>

namespace cy::vfx {

CompiledEmitter::CompiledEmitter(Allocator& allocator) noexcept
    : layout_(allocator), kernels_(allocator), sources_(allocator) {}

const VfxKernel* CompiledEmitter::kernel_for(Stage stage) const noexcept {
    // AN EXACT MATCH WINS. With Initialise and Update fused there are two kernels covering Update —
    // the fused one, which runs over the newly spawned, and the plain one, which runs over the
    // live. Asking for `Update` and being handed the fused kernel would re-initialise every live
    // particle every step, which is the defect this preference exists to make impossible.
    for (const VfxKernel& kernel : kernels_) {
        if (kernel.stages() == stage_bit(stage)) {
            return &kernel;
        }
    }
    for (const VfxKernel& kernel : kernels_) {
        if (kernel.covers(stage)) {
            return &kernel;
        }
    }
    return nullptr;
}

usize CompiledEmitter::source_bytes() const noexcept {
    usize bytes = 0;
    for (const GeneratedSource& source : sources_) {
        bytes += source.text.size();
    }
    return bytes;
}

CompiledSystem::CompiledSystem(Allocator& allocator) noexcept
    : emitters_(allocator), parameters_(allocator), channels_(allocator) {}

const CompiledEmitter* CompiledSystem::find_emitter(Name emitter) const noexcept {
    for (const CompiledEmitter& candidate : emitters_) {
        if (candidate.name() == emitter) {
            return &candidate;
        }
    }
    return nullptr;
}

u32 CompiledSystem::capacity() const noexcept {
    u32 total = 0;
    for (const CompiledEmitter& emitter : emitters_) {
        total += emitter.capacity();
    }
    return total;
}

}  // namespace cy::vfx
