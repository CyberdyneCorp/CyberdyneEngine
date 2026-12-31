// SPDX-License-Identifier: MIT
#pragma once
// Room in the frame's texture table for what an effect hands the forward pass.
//
// The table's last slots are the frame's own, each named in `AuthoredFrame`. An effect takes a free
// one below them, a frame at a time: a world without the effect keeps all of its slots for
// materials, and one whose materials fill the table is drawn without the effect rather than not at
// all.

#include <cy/core/memory/array.h>
#include <cy/rendering/pipeline/frame_bindings.h>
#include <cy/rendering/pipeline/frame_pipelines.h>

namespace cy::sample::effects {

/// How many of the table's last slots the frame names for itself, and to spare.
inline constexpr rhi::BindlessIndex kNamedFrameSlots = 16;

class FrameSlots {
public:
    /// `table` has `bound` entries already and may take more to its end.
    FrameSlots(Span<rendering::pipeline::MaterialTextureSlot> table, usize bound) noexcept
        : table_(table), bound_(bound) {}

    /// The slot `view` was put in, or `kNoMaterialTexture` when there is none left.
    [[nodiscard]] rhi::BindlessIndex put(rhi::TextureViewHandle view) noexcept {
        if (bound_ >= table_.size()) {
            return rendering::pipeline::kNoMaterialTexture;
        }
        for (; next_ > 0; --next_) {
            const rhi::BindlessIndex slot = next_ - 1U;
            if (!taken(slot)) {
                --next_;
                table_[bound_++] = rendering::pipeline::MaterialTextureSlot{slot, view};
                return slot;
            }
        }
        return rendering::pipeline::kNoMaterialTexture;
    }
    [[nodiscard]] usize bound() const noexcept { return bound_; }

private:
    [[nodiscard]] bool taken(rhi::BindlessIndex slot) const noexcept {
        for (usize index = 0; index < bound_; ++index) {
            if (table_[index].slot == slot) {
                return true;
            }
        }
        return false;
    }

    Span<rendering::pipeline::MaterialTextureSlot> table_;
    usize bound_;
    rhi::BindlessIndex next_ = rendering::pipeline::kMaterialTextureSlots - kNamedFrameSlots;
};

}  // namespace cy::sample::effects
