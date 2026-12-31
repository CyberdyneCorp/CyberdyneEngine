// SPDX-License-Identifier: MIT
#pragma once
// The characters of a world, drawn as they are posed: each node something animates
// (`AnimatedNode`), its mesh skinned on the device in one pass for all of them.
//
// A frame is `begin`, one `add` for each, `finish`, then `declare` before the passes that draw
// them. The device's buffers are made for the characters there are, and made again when more
// arrive. What a character's pose was a frame ago goes along then, so that none of the others loses
// its motion because one came.

#include <cy/core/math/shapes.h>
#include <cy/import/mesh.h>
#include <cy/rendering/skinning/frame_skinning.h>
#include <cy/rendering/skinning/skinned_scene.h>
#include <cy/servers/render/geometry/skin_dispatch.h>

#include <memory>
#include <string>
#include <vector>

namespace cy::sample::editor_window {

/// One vertex's four influences as the dispatch reads them.
[[nodiscard]] render::geometry::GpuSkinInfluence packed_influence(const u16* joints,
                                                                  const f32* weights) noexcept;

class SkinnedCharacters {
public:
    SkinnedCharacters(Allocator& allocator, rhi::Device& device) noexcept
        : allocator_(&allocator),
          device_(&device),
          matrices_(allocator),
          previous_matrices_(allocator) {}
    ~SkinnedCharacters();

    SkinnedCharacters(const SkinnedCharacters&) = delete;
    SkinnedCharacters& operator=(const SkinnedCharacters&) = delete;
    SkinnedCharacters(SkinnedCharacters&&) = delete;
    SkinnedCharacters& operator=(SkinnedCharacters&&) = delete;

    void begin() noexcept;
    /// `mesh` is the cooked mesh `reference` names, at rest; `matrices` its joints' for this frame.
    /// `bounds` is where the pose puts it, in the mesh's own space. The character's number, for
    /// `geometry`.
    [[nodiscard]] Expected<u32, Error> add(u64 identity, const std::string& reference,
                                           const import::MeshData& mesh, Span<const Mat4> matrices,
                                           Aabb& bounds) noexcept;
    [[nodiscard]] Status finish() noexcept;

    [[nodiscard]] Status declare(rendering::RenderGraph& graph) noexcept;
    /// What a pass that draws a character reads. Empty when `declare` had none.
    [[nodiscard]] Span<const rendering::ResourceId> reads() const noexcept;
    [[nodiscard]] bool geometry(u32 character, const rendering::skinning::SkinnedDrawMesh& mesh,
                                rendering::pipeline::DrawGeometry& out) const noexcept;
    [[nodiscard]] u32 count() const noexcept { return static_cast<u32>(characters_.size()); }

private:
    /// What one joint moves, at rest.
    struct JointBox {
        u32 joint = 0;
        Aabb box = Aabb::empty();
    };
    struct Skin {
        std::string reference;
        const import::MeshData* mesh = nullptr;
        u32 joints = 0;
        std::vector<JointBox> boxes;
        Array<render::PackedNormalTangent> frames;
        Array<render::geometry::GpuSkinInfluence> influences;
        rendering::skinning::SkinnedMeshId id = 0;
        /// In the scene as it stands.
        bool uploaded = false;
    };
    struct Character {
        u64 identity = 0;
        const Skin* skin = nullptr;
        u32 first_matrix = 0;
        rendering::skinning::SkinnedInstance instance;
    };
    static constexpr u32 kNoMatrix = 0xFFFFFFFFU;

    [[nodiscard]] Expected<Skin*, Error> skin_of(const std::string& reference,
                                                 const import::MeshData& mesh, u32 joints) noexcept;
    [[nodiscard]] static Status build(const import::MeshData& mesh, Skin& out) noexcept;
    [[nodiscard]] bool fits() const noexcept;
    [[nodiscard]] Status make_scene() noexcept;
    [[nodiscard]] Status upload_skins() noexcept;
    /// A character of the last frame keeps its instance; one that is gone gives it back.
    [[nodiscard]] Status carry_over() noexcept;
    /// The character `gone` of the last frame is in this one, from where the last was found.
    [[nodiscard]] Character* kept(const Character& gone, usize& cursor) noexcept;
    /// Put the last frame's pose of each character after this frame's, for a scene made again.
    [[nodiscard]] Status recall_poses() noexcept;
    [[nodiscard]] Status place() noexcept;
    void forget_scene() noexcept;

    Allocator* allocator_;
    rhi::Device* device_;
    std::vector<std::unique_ptr<Skin>> skins_;
    /// This frame's, and the last one's, whose instances they take over.
    std::vector<Character> characters_;
    std::vector<Character> previous_;
    Array<Mat4> matrices_;
    Array<Mat4> previous_matrices_;
    /// Where in `matrices_` the last pose of each character is, after `recall_poses`.
    std::vector<u32> recalled_;
    std::unique_ptr<rendering::skinning::SkinnedScene> scene_;
    rendering::skinning::SkinnedSceneDescription room_;
    u64 frame_ = 0;
};

}  // namespace cy::sample::editor_window
