// SPDX-License-Identifier: MIT
#include "skinned_characters.h"

#include <algorithm>
#include <bit>
#include <cmath>
#include <new>
#include <utility>

namespace cy::sample::editor_window {
namespace {

namespace skinning = rendering::skinning;

/// The dispatch names a joint in eight bits.
constexpr u32 kMostJoints = 256;

void enclose(Aabb& box, Vec3 point) noexcept {
    box.min = cwise_min(box.min, point);
    box.max = cwise_max(box.max, point);
}

[[nodiscard]] Aabb moved(const Aabb& box, const Mat4& matrix) noexcept {
    Aabb out = Aabb::empty();
    for (u32 corner = 0; corner < 8U; ++corner) {
        const Vec4 at{(corner & 1U) != 0U ? box.max.x : box.min.x,
                      (corner & 2U) != 0U ? box.max.y : box.min.y,
                      (corner & 4U) != 0U ? box.max.z : box.min.z, 1.0F};
        enclose(out, (matrix * at).xyz());
    }
    return out;
}

[[nodiscard]] Vec3 any_tangent(Vec3 normal) noexcept {
    return std::fabs(normal.y) > 0.9F ? Vec3{1.0F, 0.0F, 0.0F}
                                      : normalize(cross(Vec3{0.0F, 1.0F, 0.0F}, normal));
}

[[nodiscard]] render::PackedNormalTangent frame_of(const import::MeshData& mesh,
                                                   usize vertex) noexcept {
    const Vec3 normal = mesh.normals.empty() ? Vec3{0, 1, 0} : mesh.normals[vertex];
    if (mesh.tangents.empty()) {
        return render::pack_normal_tangent(normal, any_tangent(normal), 1.0F);
    }
    const Vec4 tangent = mesh.tangents[vertex];
    return render::pack_normal_tangent(normal, tangent.xyz(), tangent.w);
}

/// False when the vertex is bound to a joint there is no box for.
[[nodiscard]] bool enclose_joints(const import::SkinInfluence& skin, Vec3 position,
                                  std::vector<Aabb>& boxes) noexcept {
    for (usize lane = 0; lane < import::kSkinInfluences; ++lane) {
        if (skin.weights[lane] <= 0.0F) {
            continue;
        }
        if (skin.joints[lane] >= boxes.size()) {
            return false;
        }
        enclose(boxes[skin.joints[lane]], position);
    }
    return true;
}

}  // namespace

render::geometry::GpuSkinInfluence packed_influence(const u16* joints,
                                                    const f32* weights) noexcept {
    u8 indices[4] = {};
    u8 bytes[4] = {};
    i32 left = 255;
    usize heaviest = 0;
    for (usize lane = 0; lane < 4U; ++lane) {
        indices[lane] = static_cast<u8>(joints[lane]);
        bytes[lane] = static_cast<u8>(std::lround(weights[lane] * 255.0F));
        left -= bytes[lane];
        heaviest = weights[lane] > weights[heaviest] ? lane : heaviest;
    }
    // The four bytes sum to 255 exactly (`skin_dispatch.h`): the rounding goes to the heaviest.
    bytes[heaviest] = static_cast<u8>(bytes[heaviest] + left);
    return render::geometry::skin_influence(indices, bytes);
}

SkinnedCharacters::~SkinnedCharacters() {
    forget_scene();
}

void SkinnedCharacters::forget_scene() noexcept {
    if (scene_ != nullptr) {
        (void)device_->wait_idle();
        scene_->destroy();
        scene_.reset();
    }
    for (const auto& skin : skins_) {
        skin->uploaded = false;
    }
}

void SkinnedCharacters::begin() noexcept {
    previous_ = std::exchange(characters_, {});
    std::swap(matrices_, previous_matrices_);
    matrices_.clear();
    recalled_.clear();
}

Status SkinnedCharacters::build(const import::MeshData& mesh, Skin& out) noexcept {
    const usize vertices = mesh.positions.size();
    if (vertices == 0 || mesh.skin.size() != vertices) {
        return fail(ErrorCode::InvalidArgument, "its mesh has no skin; import its model again");
    }
    std::vector<Aabb> boxes(out.joints, Aabb::empty());
    for (usize vertex = 0; vertex < vertices; ++vertex) {
        const import::SkinInfluence& skin = mesh.skin[vertex];
        if (!enclose_joints(skin, mesh.positions[vertex], boxes)) {
            return fail(ErrorCode::InvalidArgument,
                        "its mesh is bound to joints its rig does not have; bake the rig again");
        }
        if (!out.frames.push_back(frame_of(mesh, vertex)) ||
            !out.influences.push_back(packed_influence(skin.joints, skin.weights))) {
            return fail(ErrorCode::OutOfMemory, "a character's skin streams");
        }
    }
    for (u32 joint = 0; joint < out.joints; ++joint) {
        if (boxes[joint].min.x <= boxes[joint].max.x) {
            out.boxes.push_back({joint, boxes[joint]});
        }
    }
    return ok();
}

Expected<SkinnedCharacters::Skin*, Error> SkinnedCharacters::skin_of(const std::string& reference,
                                                                     const import::MeshData& mesh,
                                                                     u32 joints) noexcept {
    const auto known = std::ranges::find_if(skins_, [&](const auto& skin) {
        return skin->reference == reference && skin->mesh == &mesh && skin->joints == joints;
    });
    if (known != skins_.end()) {
        return known->get();
    }
    if (joints > kMostJoints) {
        return fail(ErrorCode::OutOfRange, "an animated character has at most 256 joints");
    }
    auto skin =
        std::make_unique<Skin>(Skin{reference,
                                    &mesh,
                                    joints,
                                    {},
                                    Array<render::PackedNormalTangent>(*allocator_),
                                    Array<render::geometry::GpuSkinInfluence>(*allocator_)});
    if (Status built = build(mesh, *skin); !built) {
        return make_unexpected(built.error());
    }
    skins_.push_back(std::move(skin));
    return skins_.back().get();
}

Expected<u32, Error> SkinnedCharacters::add(u64 identity, const std::string& reference,
                                            const import::MeshData& mesh, Span<const Mat4> matrices,
                                            Aabb& bounds) noexcept {
    const auto skin = skin_of(reference, mesh, static_cast<u32>(matrices.size()));
    if (!skin) {
        return make_unexpected(skin.error());
    }
    bounds = Aabb::empty();
    for (const JointBox& each : (*skin)->boxes) {
        const Aabb box = moved(each.box, matrices[each.joint]);
        enclose(bounds, box.min);
        enclose(bounds, box.max);
    }
    Character character{identity, *skin, static_cast<u32>(matrices_.size()), {}};
    if (Status kept = matrices_.append(matrices); !kept) {
        return make_unexpected(kept.error());
    }
    characters_.push_back(character);
    return static_cast<u32>(characters_.size() - 1U);
}

bool SkinnedCharacters::fits() const noexcept {
    u32 vertices = 0;
    for (const Character& character : characters_) {
        vertices += static_cast<u32>(character.skin->mesh->positions.size());
    }
    // A window a character leaves is taken by one of its own size, or by none: the count alone
    // does not say there is room for another shape, and `place` starts over when there is not.
    return scene_ != nullptr && vertices <= room_.max_instance_vertices &&
           matrices_.size() <= room_.max_pose_matrices && characters_.size() <= room_.max_instances;
}

Status SkinnedCharacters::make_scene() noexcept {
    forget_scene();
    // A mesh nothing wears any more goes with the scene that held it.
    std::erase_if(skins_, [this](const auto& skin) {
        return std::ranges::none_of(characters_,
                                    [&](const Character& each) { return each.skin == skin.get(); });
    });
    u32 mesh_vertices = 0;
    for (const auto& skin : skins_) {
        mesh_vertices += static_cast<u32>(skin->mesh->positions.size());
    }
    u32 vertices = 0;
    for (const Character& character : characters_) {
        vertices += static_cast<u32>(character.skin->mesh->positions.size());
    }
    // Room for as many again, so that characters arriving one at a time do not each start over.
    room_.max_mesh_vertices = mesh_vertices * 2U;
    room_.max_instance_vertices = vertices * 2U;
    room_.max_pose_matrices = std::bit_ceil(static_cast<u32>(matrices_.size())) * 2U;
    room_.max_meshes = static_cast<u32>(skins_.size()) * 2U;
    room_.max_instances = static_cast<u32>(characters_.size()) * 2U;
    scene_ = std::make_unique<skinning::SkinnedScene>(*allocator_);
    return scene_->create(*device_, room_);
}

Status SkinnedCharacters::upload_skins() noexcept {
    for (const auto& skin : skins_) {
        if (skin->uploaded) {
            continue;
        }
        skinning::SkinnedMeshDescription described;
        described.positions = skin->mesh->positions.span();
        described.frames = skin->frames.span();
        described.influences = skin->influences.span();
        described.bone_count = skin->joints;
        const auto added = scene_->add_mesh(described);
        if (!added) {
            return make_unexpected(added.error());
        }
        skin->id = *added;
        skin->uploaded = true;
    }
    return ok();
}

SkinnedCharacters::Character* SkinnedCharacters::kept(const Character& gone,
                                                      usize& cursor) noexcept {
    // They come in the same order as a rule, with one more or one less among them.
    for (usize tried = 0; tried < characters_.size(); ++tried) {
        Character& each = characters_[(cursor + tried) % characters_.size()];
        if (each.identity == gone.identity) {
            cursor += tried + 1U;
            return each.skin == gone.skin ? &each : nullptr;
        }
    }
    return nullptr;
}

Status SkinnedCharacters::carry_over() noexcept {
    usize cursor = 0;
    for (const Character& gone : previous_) {
        if (!gone.instance.valid()) {
            continue;
        }
        if (Character* const each = kept(gone, cursor); each != nullptr) {
            each->instance = gone.instance;
        } else if (Status removed = scene_->remove_instance(gone.instance); !removed) {
            return removed;
        }
    }
    return ok();
}

Status SkinnedCharacters::recall_poses() noexcept {
    recalled_.assign(characters_.size(), kNoMatrix);
    usize cursor = 0;
    for (const Character& gone : previous_) {
        const Character* const each = kept(gone, cursor);
        if (each == nullptr) {
            continue;
        }
        recalled_[static_cast<usize>(each - characters_.data())] =
            static_cast<u32>(matrices_.size());
        const auto pose = previous_matrices_.span().subspan(gone.first_matrix, gone.skin->joints);
        if (Status added = matrices_.append(pose); !added) {
            return added;
        }
    }
    return ok();
}

Status SkinnedCharacters::place() noexcept {
    if (Status uploaded = upload_skins(); !uploaded) {
        return uploaded;
    }
    // Those that are gone give up their windows before those that are new ask for one.
    if (Status carried = carry_over(); !carried) {
        return carried;
    }
    for (Character& character : characters_) {
        if (!character.instance.valid()) {
            const auto added = scene_->add_instance(character.skin->id);
            if (!added) {
                return make_unexpected(added.error());
            }
            character.instance = *added;
        }
        if (Status posed = scene_->set_pose(character.instance, character.first_matrix); !posed) {
            return posed;
        }
    }
    for (usize index = 0; index < recalled_.size(); ++index) {
        if (recalled_[index] == kNoMatrix) {
            continue;
        }
        if (Status posed = scene_->set_previous_pose(characters_[index].instance, recalled_[index]);
            !posed) {
            return posed;
        }
    }
    return scene_->upload_poses(matrices_.span(), 0, static_cast<u32>(matrices_.size()));
}

Status SkinnedCharacters::finish() noexcept {
    if (characters_.empty()) {
        forget_scene();
        skins_.clear();
        previous_.clear();
        return ok();
    }
    if (fits() && place()) {
        return ok();
    }
    for (Character& character : characters_) {
        character.instance = {};
    }
    if (Status recalled = recall_poses(); !recalled) {
        return recalled;
    }
    // Their windows go with the scene that held them.
    for (Character& gone : previous_) {
        gone.instance = {};
    }
    const Status made = make_scene();
    return made ? place() : made;
}

Status SkinnedCharacters::declare(rendering::RenderGraph& graph) noexcept {
    return characters_.empty() ? ok() : scene_->declare(graph, ++frame_);
}

Span<const rendering::ResourceId> SkinnedCharacters::reads() const noexcept {
    return characters_.empty() ? Span<const rendering::ResourceId>() : scene_->vertex_reads();
}

bool SkinnedCharacters::geometry(u32 character, const skinning::SkinnedDrawMesh& mesh,
                                 rendering::pipeline::DrawGeometry& out) const noexcept {
    return character < characters_.size() &&
           skinning::skinned_draw_geometry(*scene_, characters_[character].instance, mesh, out);
}

}  // namespace cy::sample::editor_window
