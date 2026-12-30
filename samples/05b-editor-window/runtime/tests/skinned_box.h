// SPDX-License-Identifier: MIT
#pragma once
#include "authored_frame.h"

#include <cy/core/math/matrix.h>
#include <cy/core/math/vec.h>

#include <vector>

namespace cy::sample::shadow_studio {
using cy::sample::editor_window::SkinnedPreview;

/// A box about its middle that is skinned: modelled a metre aside, and taken back by its one joint.
class SkinnedBox {
public:
    SkinnedBox(Vec3 middle, Vec3 size)
        : joints_(kInfluences, u16{0}), weights_(kInfluences, 0.0F), middle_(middle) {
        const Vec3 modelled{1.0F, 0.5F, 1.0F};
        const Vec3 half = size * 0.5F;
        const Vec3 axes[3] = {{1.0F, 0.0F, 0.0F}, {0.0F, 1.0F, 0.0F}, {0.0F, 0.0F, 1.0F}};
        for (u32 face = 0; face < 6; ++face) {
            const f32 side = face < 3U ? 1.0F : -1.0F;
            const Vec3 normal = axes[face % 3U] * side;
            const Vec3 u = axes[(face + 1U) % 3U] * side;
            const Vec3 v = axes[(face + 2U) % 3U];
            const auto first = static_cast<u32>(positions_.size());
            for (const Vec3 corner :
                 {normal - u - v, normal + u - v, normal + u + v, normal - u + v}) {
                weights_[positions_.size() * 4U] = 1.0F;
                positions_.push_back(modelled + cwise_mul(corner, half));
                normals_.push_back(normal);
            }
            for (const u32 index : {0U, 1U, 2U, 0U, 2U, 3U}) {
                indices_.push_back(first + index);
            }
        }
        matrix_ = Mat4::from_translation(modelled * -1.0F);
    }
    [[nodiscard]] SkinnedPreview preview(u64 identity) const {
        SkinnedPreview out;
        out.mesh_identity = identity;
        out.positions = {positions_.data(), positions_.size()};
        out.normals = {normals_.data(), normals_.size()};
        out.joints = {joints_.data(), joints_.size()};
        out.weights = {weights_.data(), weights_.size()};
        out.indices = {indices_.data(), indices_.size()};
        out.matrices = {&matrix_, 1};
        out.position = middle_;
        return out;
    }

private:
    /// Four a vertex, four vertices a face.
    static constexpr usize kInfluences = usize{6} * 4U * 4U;

    std::vector<Vec3> positions_;
    std::vector<Vec3> normals_;
    std::vector<u16> joints_;
    std::vector<f32> weights_;
    std::vector<u32> indices_;
    Mat4 matrix_ = Mat4::identity();
    Vec3 middle_;
};

}  // namespace cy::sample::shadow_studio
