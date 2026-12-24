// SPDX-License-Identifier: MIT
// cy_hero_cook — content/third-person/hero into the package the sample loads.
//
//     cy_hero_cook --source content/third-person/hero --out hero.cypak
//
// THE ENGINE'S OWN IMPORT, END TO END: `soldier.glb` and `motions.glb` go through the glTF
// importer; the motions, authored on another skeleton, are retargeted onto the soldier's by the two
// rigs' humanoid joints (`cook_animation_clips`); and what comes out is the runtime's cooked
// records. What is this file's own is what a game decides: which clip plays which part, and where
// a footstep is heard. See hero_set.h for the package and hero_motion.h for the strides.

#include <cy/animation/cooked.h>
#include <cy/core/assets/package.h>
#include <cy/core/math/color.h>
#include <cy/core/memory/system_allocator.h>
#include <cy/import/animation_cook.h>
#include <cy/import/gltf.h>
#include <cy/import/image_codecs.h>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

#include "hero_motion.h"
#include "hero_set.h"
#include "map_ground.h"

namespace {

using cy::f32;
using cy::Name;
using cy::Span;
using cy::Status;
using cy::u32;
using cy::u8;
using cy::usize;
using namespace sample::tps;  // NOLINT(google-build-using-namespace) — this program is its cook.
namespace animation = cy::animation;
namespace import = cy::import;
namespace map = sample::rts::map;

[[nodiscard]] cy::Allocator& memory() noexcept {
    return cy::system_allocator(cy::MemoryDomain::Assets);
}

struct Entry {
    cy::AssetId id;
    cy::assets::AssetKind kind = cy::assets::AssetKind::Binary;
    std::vector<u8> bytes;
};

[[nodiscard]] Entry entry(cy::AssetId id, cy::assets::AssetKind kind, const cy::Array<u8>& bytes) {
    return Entry{id, kind, std::vector<u8>(bytes.data(), bytes.data() + bytes.size())};
}

[[nodiscard]] Status import_model(const std::string& path, import::ImportResult& out) {
    std::vector<u8> bytes;
    if (Status read = map::read_file(path, bytes); !read) {
        return read;
    }
    const auto name = cy::assets::VirtualPath::normalise("hero/model.glb");
    if (!name) {
        return cy::make_unexpected(name.error());
    }
    import::GltfImporter importer;
    import::ImportRequest request;
    request.source = *name;
    request.bytes = Span<const u8>(bytes.data(), bytes.size());
    if (Status imported = importer.import(request, out); !imported) {
        return imported;
    }
    return out.has_errors() ? Status(cy::fail(cy::ErrorCode::InvalidArgument,
                                              "the importer reports an error in a hero model"))
                            : cy::ok();
}

// --- The mesh ------------------------------------------------------------------------------------

/// Four weights as shares of 255 that add up to it: the largest takes the rounding.
void quantise(const import::SkinInfluence& from, HeroVertex& to) noexcept {
    int left = 255;
    usize largest = 0;
    for (usize slot = 0; slot < 4U; ++slot) {
        const auto share = static_cast<int>(std::lround(from.weights[slot] * 255.0F));
        to.joints[slot] = static_cast<u8>(share > 0 ? from.joints[slot] : 0U);
        to.weights[slot] = static_cast<u8>(share);
        left -= share;
        largest = from.weights[slot] > from.weights[largest] ? slot : largest;
    }
    to.weights[largest] = static_cast<u8>(to.weights[largest] + left);
}

[[nodiscard]] Status cook_mesh(const import::ImportResult& soldier, u32 joints,
                               std::vector<Entry>& out) {
    for (const import::SubAsset& produced : soldier.assets()) {
        if (produced.kind != cy::assets::AssetKind::Mesh) {
            continue;
        }
        import::MeshData mesh;
        if (Status read = import::read_cooked_mesh(
                Span<const u8>(produced.payload.data(), produced.payload.size()), mesh);
            !read) {
            return read;
        }
        if (mesh.skin.size() != mesh.vertex_count() || mesh.uvs.size() != mesh.vertex_count() ||
            mesh.normals.size() != mesh.vertex_count() || joints > 256U) {
            return cy::fail(cy::ErrorCode::InvalidArgument,
                            "the hero's mesh has no skin, normals or UVs, or too many joints");
        }
        HeroMesh hero;
        hero.joint_count = joints;
        for (usize vertex = 0; vertex < mesh.vertex_count(); ++vertex) {
            HeroVertex to;
            to.position = mesh.positions[vertex];
            to.normal = mesh.normals[vertex];
            to.uv = mesh.uvs[vertex];
            quantise(mesh.skin[vertex], to);
            hero.vertices.push_back(to);
        }
        hero.indices.assign(mesh.indices.data(), mesh.indices.data() + mesh.indices.size());
        std::printf("mesh vertices=%zu triangles=%zu joints=%u\n", hero.vertices.size(),
                    hero.indices.size() / 3U, joints);
        Entry& made = out.emplace_back();
        made.id = kHeroMeshAsset;
        made.kind = cy::assets::AssetKind::Mesh;
        encode_hero_mesh(hero, made.bytes);
        return cy::ok();
    }
    return cy::fail(cy::ErrorCode::NotFound, "the hero's model holds no mesh");
}

// --- The pictures --------------------------------------------------------------------------------

[[nodiscard]] f32 linear_of(u8 value, bool srgb) noexcept {
    const f32 unit = static_cast<f32>(value) / 255.0F;
    if (!srgb) {
        return unit;
    }
    return unit <= 0.04045F ? unit / 12.92F : std::pow((unit + 0.055F) / 1.055F, 2.4F);
}

[[nodiscard]] Status cook_picture(const std::string& source, HeroPicture which,
                                  std::vector<Entry>& out) {
    constexpr const char* kFiles[kHeroPictures] = {"albedo", "normal", "orm", "emission"};
    std::vector<u8> bytes;
    if (Status read =
            map::read_file(source + "/soldier_" + std::string(kFiles[which]) + ".png", bytes);
        !read) {
        return read;
    }
    const cy::Expected<import::ImageData, cy::Error> image =
        import::decode_png(Span<const u8>(bytes.data(), bytes.size()));
    if (!image) {
        return cy::make_unexpected(image.error());
    }
    if (image->channels < 3U) {
        return cy::fail(cy::ErrorCode::InvalidArgument, "a hero picture has three channels");
    }
    const bool srgb = which == kAlbedo || which == kEmission;
    f32 linear[256];
    for (u32 value = 0; value < 256U; ++value) {
        linear[value] = linear_of(static_cast<u8>(value), srgb);
    }
    std::vector<cy::Vec4> texels(usize{image->width} * image->height);
    for (usize texel = 0; texel < texels.size(); ++texel) {
        const u8* from = image->pixels.data() + (texel * image->channels);
        texels[texel] = cy::Vec4{linear[from[0]], linear[from[1]], linear[from[2]], 1.0F};
    }
    Entry& made = out.emplace_back();
    made.id = kHeroPictureAssets[which];
    made.kind = cy::assets::AssetKind::Texture;
    map::encode_texture(map::encode_mips(image->width, image->height, texels, srgb), made.bytes);
    return cy::ok();
}

// --- The motions ---------------------------------------------------------------------------------

struct Part {
    const char* source = nullptr;
    bool looping = false;
    bool strides = false;
    /// The part of the clip that is wanted, as shares of its length, and the seconds it is to take.
    /// Zero seconds is the whole clip at its own pace.
    f32 from = 0.0F;
    f32 to = 1.0F;
    f32 seconds = 0.0F;
};
/// Which of the library's clips plays which part, in `HeroClip`'s order. A jump from a run is the
/// jog's own flight, slowed to the jump's: off the right foot with the left knee through, then
/// reaching for the ground with the left.
constexpr Part kParts[kHeroClips] = {
    {"Idle_Loop", true, false},
    {"Walk_Loop", true, true},
    {"Jog_Fwd_Loop", true, true},
    {"Jump_Start", false, false},
    {"Jump_Loop", true, false},
    {"Jump_Land", false, false},
    {"Jog_Fwd_Loop", false, false, 0.74F, 0.90F, 0.55F},
    {"Jog_Fwd_Loop", false, false, 0.90F, 0.98F, 0.60F},
};

/// The pace the library's walk is brought to, metres a second: the game's (game/Hero.swift). Its
/// own is a 1.2 m/s stroll. At this one its cycle is as long as the jog's, so that every speed
/// between the two is their strides' own blend and no foot slides at any of them.
constexpr f32 kWalkPace = 1.8F;

/// Where the jog sits in the space, of the speed its feet really go: legs blended part way between
/// two strides reach a little less far than the mean of the two, and at the game's run this makes
/// it up (integration.third_person_hero measures what is left).
constexpr f32 kJogPlace = 0.9F;

/// Play `clip` `rate` times as fast: the same keys, closer together.
[[nodiscard]] Status retime(animation::Clip& clip, f32 rate) {
    std::vector<animation::TrackDesc> tracks(clip.tracks().begin(), clip.tracks().end());
    std::vector<animation::PackedKey> keys(clip.keys().begin(), clip.keys().end());
    for (animation::PackedKey& key : keys) {
        key.time /= rate;
    }
    clip.set_duration(clip.duration() / rate);
    return clip.adopt_compressed(Span<const animation::TrackDesc>(tracks.data(), tracks.size()),
                                 Span<const animation::PackedKey>(keys.data(), keys.size()));
}

/// How finely a cut clip is sampled.
constexpr u32 kCutFrames = 24;

/// `clip` over `part`'s share of it: a pose a frame, one after the other.
[[nodiscard]] Status sample_part(const animation::Skeleton& skeleton, const Part& part,
                                 const animation::Clip& clip, cy::Array<cy::Transform>& out) {
    const usize joints = skeleton.joint_count();
    if (Status sized = out.resize(joints * (kCutFrames + 1U)); !sized) {
        return sized;
    }
    animation::ClipCursor cursor(memory());
    animation::SampleStats stats;
    const auto mask = animation::JointMask::all(skeleton.joint_count());
    for (u32 frame = 0; frame <= kCutFrames; ++frame) {
        const f32 along = static_cast<f32>(frame) / static_cast<f32>(kCutFrames);
        const Span<cy::Transform> pose = out.span().subspan(joints * frame, joints);
        skeleton.reference_pose(pose);
        if (Status posed = clip.sample_unwrapped(
                clip.duration() * (part.from + ((part.to - part.from) * along)), mask, cursor, pose,
                stats);
            !posed) {
            return posed;
        }
    }
    return cy::ok();
}

/// One track of a cut clip: `value` of each frame's pose of `joint`.
template <typename Value>
[[nodiscard]] Status add_track(animation::Clip& clip, animation::TrackKind kind, cy::u16 joint,
                               f32 seconds, const Value& value) {
    const cy::Expected<u32, cy::Error> track =
        clip.add_joint_track(kind, joint, animation::Interpolation::Linear);
    if (!track) {
        return cy::make_unexpected(track.error());
    }
    for (u32 frame = 0; frame <= kCutFrames; ++frame) {
        const f32 time = seconds * static_cast<f32>(frame) / static_cast<f32>(kCutFrames);
        if (Status kept = clip.add_key(*track, time, value(frame)); !kept) {
            return kept;
        }
    }
    return cy::ok();
}

/// `part` of `clip`, the seconds it asks for long.
[[nodiscard]] Status cut(const animation::Skeleton& skeleton, const Part& part,
                         animation::Clip& clip) {
    cy::Array<cy::Transform> poses(memory());
    if (Status sampled = sample_part(skeleton, part, clip, poses); !sampled) {
        return sampled;
    }
    const cy::u16 joints = skeleton.joint_count();
    animation::Clip made(memory());
    made.set_name(clip.name());
    made.set_duration(part.seconds);
    for (cy::u16 joint = 0; joint < joints; ++joint) {
        const auto pose = [&](u32 frame) -> const cy::Transform& {
            return poses[(usize{joints} * frame) + joint];
        };
        const auto place = [&](u32 frame) {
            const cy::Vec3 at = pose(frame).translation;
            return cy::Vec4{at.x, at.y, at.z, 0.0F};
        };
        const auto turn = [&](u32 frame) {
            const cy::Quat by = pose(frame).rotation;
            return cy::Vec4{by.x, by.y, by.z, by.w};
        };
        if (Status added =
                add_track(made, animation::TrackKind::Translation, joint, part.seconds, place);
            !added) {
            return added;
        }
        if (Status added =
                add_track(made, animation::TrackKind::Rotation, joint, part.seconds, turn);
            !added) {
            return added;
        }
    }
    if (Status compressed = made.compress(animation::CompressionSettings{}); !compressed) {
        return compressed;
    }
    clip = std::move(made);
    return cy::ok();
}

/// Mark where the feet land, for the blend space to keep step by and for the game to hear. A
/// `footstep`'s parameter is the foot: 0 left, 1 right.
[[nodiscard]] Status mark_footfalls(animation::Clip& clip, const Stride& stride, bool heard) {
    constexpr const char* kMarkers[2] = {"l_down", "r_down"};
    // Markers are added in the order they come.
    const u32 first = stride.lands[0] <= stride.lands[1] ? 0U : 1U;
    for (const u32 side : {first, 1U - first}) {
        if (Status added = clip.add_marker(Name::intern(kMarkers[side]), stride.lands[side]);
            !added) {
            return added;
        }
        if (!heard) {
            continue;
        }
        if (Status added = clip.add_event(Name::intern("footstep"), stride.lands[side],
                                          static_cast<f32>(side));
            !added) {
            return added;
        }
    }
    return cy::ok();
}

[[nodiscard]] Status finish_clip(const animation::Skeleton& skeleton, HeroClip which,
                                 const cy::Array<u8>& cooked, HeroMotion& motion,
                                 std::vector<Entry>& out) {
    animation::Clip clip(memory());
    cy::Array<Name> joints(memory());
    if (Status read = animation::decode_clip(cooked.span(), clip, joints); !read) {
        return read;
    }
    if (kParts[which].seconds > 0.0F) {
        if (Status made = cut(skeleton, kParts[which], clip); !made) {
            return made;
        }
    }
    // Standing still has no footfall: its markers only give the space something to keep step with.
    Stride stride;
    stride.lands[1] = clip.duration() * 0.5F;
    if (kParts[which].strides) {
        if (Status measured = measure_stride(skeleton, clip, stride); !measured) {
            return measured;
        }
        if (which == kWalk) {
            const f32 rate = kWalkPace / stride.speed;
            if (Status retimed = retime(clip, rate); !retimed) {
                return retimed;
            }
            stride = Stride{{stride.lands[0] / rate, stride.lands[1] / rate}, kWalkPace};
            motion.walk_speed = stride.speed;
        } else {
            motion.jog_speed = stride.speed * kJogPlace;
        }
    }
    motion.durations[which] = clip.duration();
    if (kParts[which].strides || which == kIdle) {
        if (Status marked = mark_footfalls(clip, stride, kParts[which].strides); !marked) {
            return marked;
        }
    }
    std::printf("clip %s seconds=%.3f keys=%zu lands=%.3f,%.3f speed=%.2f\n", hero_clip_name(which),
                static_cast<double>(clip.duration()), clip.keys().size(),
                static_cast<double>(stride.lands[0]), static_cast<double>(stride.lands[1]),
                static_cast<double>(stride.speed));
    cy::Array<u8> bytes(memory());
    if (Status written = animation::encode_clip(clip, joints.span(), bytes); !written) {
        return written;
    }
    out.push_back(entry(kHeroClipAssets[which], cy::assets::AssetKind::Animation, bytes));
    return cy::ok();
}

[[nodiscard]] Status cook_motions(const import::ImportResult& soldier,
                                  const import::ImportResult& motions, u32& joints,
                                  std::vector<Entry>& out) {
    std::vector<import::AnimationClipSource> clips;
    clips.reserve(kHeroClips);
    for (u32 which = 0; which < kHeroClips; ++which) {
        clips.push_back({&motions, hero_clip_name(static_cast<HeroClip>(which)),
                         kParts[which].looping, kParts[which].source});
    }
    import::CookedAnimationSet set;
    if (Status cooked = import::cook_animation_clips(soldier, clips, set); !cooked) {
        return cooked;
    }
    joints = set.joints;
    std::printf("rig joints=%u humanoid=%u height_scale=%.3f\n", set.joints, set.humanoid_mapped,
                static_cast<double>(set.clips[kIdle].height_scale));
    out.push_back(entry(kHeroSkeletonAsset, cy::assets::AssetKind::Binary, set.skeleton));

    animation::Skeleton skeleton(memory());
    animation::SkeletonProfile humanoid;
    if (Status read = animation::decode_skeleton(set.skeleton.span(), skeleton, humanoid); !read) {
        return read;
    }
    HeroMotion motion;
    motion.joints = skeleton.joint_count();
    const cy::u16 foot = skeleton.find(Name::intern(kHeroLegs[0].foot));
    if (foot == animation::kInvalidJoint) {
        return cy::fail(cy::ErrorCode::NotFound, "the hero's rig has no foot of that name");
    }
    motion.ankle_height = skeleton.bind_model()[foot].translation.y;
    for (u32 which = 0; which < kHeroClips; ++which) {
        if (Status finished = finish_clip(skeleton, static_cast<HeroClip>(which),
                                          set.clips[which].bytes, motion, out);
            !finished) {
            return finished;
        }
    }
    const cy::Expected<cy::graph::pose::PoseProgram, cy::Error> program =
        compile_hero_program(memory(), motion);
    if (!program) {
        return cy::make_unexpected(program.error());
    }
    cy::Array<u8> bytes(memory());
    if (Status written = animation::encode_program(*program, bytes); !written) {
        return written;
    }
    out.push_back(entry(kHeroProgramAsset, cy::assets::AssetKind::Binary, bytes));
    return cy::ok();
}

// --- The package ---------------------------------------------------------------------------------

[[nodiscard]] Status write_package(const std::vector<Entry>& entries, const std::string& path) {
    cy::assets::PackageManifest manifest;
    if (Status named = manifest.set_build_id("third-person-hero"); !named) {
        return named;
    }
    if (Status named = manifest.set_bundle("hero"); !named) {
        return named;
    }
    cy::assets::PackageWriter writer;
    if (Status set = writer.set_manifest(manifest); !set) {
        return set;
    }
    for (const Entry& one : entries) {
        cy::assets::PackageWriter::EntryOptions options;
        options.kind = one.kind;
        if (Status added = writer.add(one.id, cy::assets::VariantKey{},
                                      Span<const u8>(one.bytes.data(), one.bytes.size()), options);
            !added) {
            return added;
        }
    }
    return writer.write(path.c_str());
}

[[nodiscard]] Status cook(const std::string& source, const std::string& path) {
    import::ImportResult soldier;
    import::ImportResult motions;
    if (Status read = import_model(source + "/soldier.glb", soldier); !read) {
        return read;
    }
    if (Status read = import_model(source + "/motions.glb", motions); !read) {
        return read;
    }
    std::vector<Entry> entries;
    u32 joints = 0;
    if (Status cooked = cook_motions(soldier, motions, joints, entries); !cooked) {
        return cooked;
    }
    if (Status cooked = cook_mesh(soldier, joints, entries); !cooked) {
        return cooked;
    }
    for (u32 which = 0; which < kHeroPictures; ++which) {
        if (Status cooked = cook_picture(source, static_cast<HeroPicture>(which), entries);
            !cooked) {
            return cooked;
        }
    }
    return write_package(entries, path);
}

}  // namespace

int main(int argc, char** argv) {
    std::string source;
    std::string out;
    for (int index = 1; index + 1 < argc; index += 2) {
        if (std::strcmp(argv[index], "--source") == 0) {
            source = argv[index + 1];
        } else if (std::strcmp(argv[index], "--out") == 0) {
            out = argv[index + 1];
        }
    }
    if (source.empty() || out.empty()) {
        std::fprintf(stderr, "usage: cy_hero_cook --source DIR --out FILE\n");
        return 2;
    }
    if (const Status cooked = cook(source, out); !cooked) {
        std::fprintf(stderr, "cy_hero_cook: %s\n", cooked.error().message);
        return 1;
    }
    return 0;
}
