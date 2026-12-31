#include <cy/rendering/lighting/cascades.h>

#include <cy/core/math/projection.h>
#include <cy/core/math/scalar.h>

#include <cmath>

namespace cy::rendering {
namespace {

/// The eight world-space corners of the sub-frustum between two distances.
void sub_frustum_corners(const CascadeCamera& camera, f32 near_distance, f32 far_distance,
                         Vec3 (&corners)[8]) noexcept {
    const f32 tan_half = std::tan(camera.fov_y_radians * 0.5F);
    const f32 near_height = tan_half * near_distance;
    const f32 near_width = near_height * camera.aspect;
    const f32 far_height = tan_half * far_distance;
    const f32 far_width = far_height * camera.aspect;

    const Vec3 near_center = camera.position + (camera.forward * near_distance);
    const Vec3 far_center = camera.position + (camera.forward * far_distance);

    corners[0] = near_center + (camera.up * near_height) + (camera.right * near_width);
    corners[1] = near_center + (camera.up * near_height) - (camera.right * near_width);
    corners[2] = near_center - (camera.up * near_height) + (camera.right * near_width);
    corners[3] = near_center - (camera.up * near_height) - (camera.right * near_width);
    corners[4] = far_center + (camera.up * far_height) + (camera.right * far_width);
    corners[5] = far_center + (camera.up * far_height) - (camera.right * far_width);
    corners[6] = far_center - (camera.up * far_height) + (camera.right * far_width);
    corners[7] = far_center - (camera.up * far_height) - (camera.right * far_width);
}

/// The bounding sphere of eight corners. Centre is their centroid, which for a frustum's corners is
/// on the view axis by symmetry; radius is the furthest corner. Not the minimal enclosing sphere,
/// and deliberately so: the minimal sphere's centre moves discontinuously as the support set
/// changes, which reintroduces exactly the swimming this whole file exists to remove.
void bounding_sphere(const Vec3 (&corners)[8], Vec3& center, f32& radius) noexcept {
    center = Vec3{0.0F, 0.0F, 0.0F};
    for (const Vec3& corner : corners) {
        center = center + corner;
    }
    center = center * (1.0F / 8.0F);
    f32 furthest = 0.0F;
    for (const Vec3& corner : corners) {
        furthest = math::max(furthest, length_squared(corner - center));
    }
    radius = std::sqrt(furthest);
}

/// An up vector that is not parallel to the light. Choosing it from the light alone — rather than
/// from the camera — is part of stabilisation: an up vector that followed the camera would rotate
/// the shadow projection every time the camera rolled.
[[nodiscard]] Vec3 stable_up_for(Vec3 light_direction) noexcept {
    return std::abs(light_direction.y) > 0.99F ? Vec3{0.0F, 0.0F, 1.0F} : Vec3{0.0F, 1.0F, 0.0F};
}

/// The light's own axes. `right` and `up` span its maps; `back` is towards it.
struct LightAxes {
    Vec3 right;
    Vec3 up;
    Vec3 back;
};

[[nodiscard]] LightAxes light_axes(Vec3 direction) noexcept {
    const Mat4 basis = look_at(Vec3{0.0F, 0.0F, 0.0F}, direction, stable_up_for(direction));
    return LightAxes{Vec3{basis.columns[0].x, basis.columns[1].x, basis.columns[2].x},
                     Vec3{basis.columns[0].y, basis.columns[1].y, basis.columns[2].y},
                     Vec3{basis.columns[0].z, basis.columns[1].z, basis.columns[2].z}};
}

[[nodiscard]] f64 along(Vec3 axis, Vec3 at) noexcept {
    return (static_cast<f64>(axis.x) * static_cast<f64>(at.x)) +
           (static_cast<f64>(axis.y) * static_cast<f64>(at.y)) +
           (static_cast<f64>(axis.z) * static_cast<f64>(at.z));
}

/// The nearest place of the lattice of `texel`s that lies still in the light's own space.
[[nodiscard]] f64 snapped(f64 at, f64 texel) noexcept {
    return std::floor(at / texel) * texel;
}

/// The world's bounds seen from the light: the middle of a square map and half its width.
struct WorldSquare {
    f64 x = 0.0;
    f64 y = 0.0;
    f64 back = 0.0;
    f32 radius = 1.0F;
};

/// How many texels a map keeps round what it is fitted to: one for the snapped middle and two for
/// the filter.
constexpr f32 kMarginTexels = 3.0F;

/// `radius` with that margin about it.
[[nodiscard]] f32 with_margin(f32 radius, u32 resolution, u32 step = 1) noexcept {
    const f32 side = static_cast<f32>(resolution);
    const f32 margin = kMarginTexels + static_cast<f32>(step - 1U);
    return radius * side / math::max(side - (2.0F * margin), 1.0F);
}

/// The next of `steps` sizes to the doubling. What is fitted to a size that changes a little every
/// frame has to keep still while it does.
[[nodiscard]] f32 stepped_up(f32 size, f32 steps) noexcept {
    return std::exp2(std::ceil((std::log2(size) * steps) - 1.0e-3F) / steps);
}

[[nodiscard]] WorldSquare square_over(const Aabb& bounds, const LightAxes& axes,
                                      u32 resolution) noexcept {
    const Vec3 middle = (bounds.min + bounds.max) * 0.5F;
    const Vec3 size = bounds.max - bounds.min;
    const f32 largest = math::max(math::max(size.x, size.y), math::max(size.z, 1.0F));
    // A ball round the box, whichever way the light falls. A cube's corners are let go: 0.85 of its
    // side is the most a map has ever been, and no world's is to be coarser.
    const f32 ball = math::max(length(size) * 0.5F, 0.5F);
    WorldSquare square;
    square.radius = math::min(stepped_up(with_margin(ball, resolution), 16.0F), largest * 0.85F);
    const f64 texel = 2.0 * static_cast<f64>(square.radius) / static_cast<f64>(resolution);
    square.x = snapped(along(axes.right, middle), texel);
    square.y = snapped(along(axes.up, middle), texel);
    square.back = along(axes.back, middle);
    return square;
}

/// The world's map as a matrix, from positions relative to `origin`. The eye stands two radii
/// before the middle and sees four deep; reversed Z, one at the near plane.
[[nodiscard]] Mat4 square_clip(const WorldSquare& square, const LightAxes& axes, Vec3 origin,
                               f32 near_plane, f32 depth_range) noexcept {
    const f64 radius = static_cast<f64>(square.radius);
    const f64 far_back =
        square.back + (2.0 * radius) - static_cast<f64>(near_plane) - static_cast<f64>(depth_range);
    const f64 offsets[3] = {
        (along(axes.right, origin) - square.x) / radius,
        (along(axes.up, origin) - square.y) / radius,
        (along(axes.back, origin) - far_back) / static_cast<f64>(depth_range),
    };
    const Vec3 rows[3] = {axes.right / square.radius, axes.up / square.radius,
                          axes.back / depth_range};
    Mat4 out = Mat4::identity();
    for (u32 row = 0; row < 3; ++row) {
        out.at(row, 0) = rows[row].x;
        out.at(row, 1) = rows[row].y;
        out.at(row, 2) = rows[row].z;
        out.at(row, 3) = static_cast<f32>(offsets[row]);
    }
    return out;
}

/// The ball round everything the camera sees nearer than one metre: how far ahead of the eye its
/// middle is, and its radius. Both grow with the distance.
struct ViewBall {
    f32 ahead = 0.0F;
    f32 radius = 1.0F;
};

[[nodiscard]] ViewBall view_ball(const CascadeCamera& camera) noexcept {
    const f32 upright = std::tan(camera.fov_y_radians * 0.5F);
    // The picture's corner. In steps, so that a zoom by the field of view changes the maps' scale a
    // few times and not in every frame.
    const f32 corner =
        stepped_up(upright * std::sqrt(1.0F + (camera.aspect * camera.aspect)), 8.0F);
    const f32 cosine = 1.0F / std::sqrt(1.0F + (corner * corner));
    if (corner >= 1.0F) {
        return ViewBall{cosine, corner * cosine};
    }
    // Narrow enough that the ball passes through the eye as well.
    return ViewBall{0.5F / cosine, 0.5F / cosine};
}

/// How far `at` is from `box`, metres; 0 inside it.
[[nodiscard]] f32 distance_to(const Aabb& box, Vec3 at) noexcept {
    return length(cwise_max(box.min, cwise_min(at, box.max)) - at);
}

}  // namespace

Status compute_cascade_splits(const CascadeSettings& settings, f32 near_plane,
                              Span<f32> out) noexcept {
    if (settings.count == 0 || settings.count > kMaxShadowCascades) {
        return fail(ErrorCode::InvalidArgument, "cascades: count must be 1..kMaxShadowCascades");
    }
    if (out.size() < settings.count) {
        return fail(ErrorCode::InvalidArgument, "cascades: the output span is too small");
    }
    const f32 near_distance = math::max(near_plane, 1e-3F);
    const f32 far_distance = math::max(settings.shadow_distance, near_distance * 2.0F);
    const f32 blend = math::clamp(settings.split_blend, 0.0F, 1.0F);
    const f32 ratio = far_distance / near_distance;
    const f32 range = far_distance - near_distance;

    for (u32 index = 0; index < settings.count; ++index) {
        const f32 fraction = static_cast<f32>(index + 1) / static_cast<f32>(settings.count);
        // The two classical distributions, mixed. Logarithmic matches how perspective distributes
        // detail; uniform keeps the near cascades from collapsing onto the near plane.
        const f32 logarithmic = near_distance * std::pow(ratio, fraction);
        const f32 uniform = near_distance + (range * fraction);
        out[index] = (blend * logarithmic) + ((1.0F - blend) * uniform);
    }
    return ok();
}

Status compute_cascades(const CascadeSettings& settings, const CascadeCamera& camera,
                        Vec3 light_direction, Span<ShadowCascade> out) noexcept {
    if (out.size() < settings.count) {
        return fail(ErrorCode::InvalidArgument, "cascades: the output span is too small");
    }
    if (settings.resolution == 0) {
        return fail(ErrorCode::InvalidArgument, "cascades: resolution must be non-zero");
    }
    f32 splits[kMaxShadowCascades] = {};
    if (Status computed = compute_cascade_splits(settings, camera.near_plane,
                                                 Span<f32>(splits, kMaxShadowCascades));
        !computed) {
        return computed;
    }

    const Vec3 direction = normalize(light_direction);
    const Vec3 up = stable_up_for(direction);
    f32 near_distance = math::max(camera.near_plane, 1e-3F);

    for (u32 index = 0; index < settings.count; ++index) {
        ShadowCascade& cascade = out[index];
        cascade.near_distance = near_distance;
        cascade.far_distance = splits[index];

        Vec3 corners[8];
        sub_frustum_corners(camera, cascade.near_distance, cascade.far_distance, corners);
        bounding_sphere(corners, cascade.center, cascade.radius);
        cascade.radius = math::max(cascade.radius, 1e-3F);

        // The depth range: from behind the casters to the far side of the sphere. Pulling the eye
        // back by `caster_extent_scale · radius` is the "fit the near plane to the actual caster
        // bounds" requirement expressed as a knob rather than as a second scene traversal — the
        // exact caster bounds are the shadow cull's, and re-deriving them here would mean culling
        // twice.
        const f32 extent = cascade.radius * math::max(settings.caster_extent_scale, 0.0F);
        cascade.texel_world_size = (2.0F * cascade.radius) / static_cast<f32>(settings.resolution);

        // TEXEL SNAPPING, AND THE PART THAT IS EASY TO GET WRONG. The centre must be snapped to a
        // lattice that is FIXED IN THE LIGHT'S OWN SPACE, not to one derived from the centre — a
        // projection built with its eye placed at the centre has the centre at the light-space
        // origin by construction, so snapping it there rounds zero to zero and does nothing at all.
        //
        // So the basis is built first, from the light direction alone; the centre is expressed in
        // it; its lateral coordinates are rounded to whole texels; and the eye is placed behind the
        // SNAPPED centre. The lattice is then the same one every frame, and the projection can only
        // move in whole texels — which is what stops the shadow edges crawling.
        const auto [light_right, light_up, light_back] = light_axes(direction);

        const f32 snapped_x =
            std::floor(dot(light_right, cascade.center) / cascade.texel_world_size) *
            cascade.texel_world_size;
        const f32 snapped_y = std::floor(dot(light_up, cascade.center) / cascade.texel_world_size) *
                              cascade.texel_world_size;
        const Vec3 snapped_center = (light_right * snapped_x) + (light_up * snapped_y) +
                                    (light_back * dot(light_back, cascade.center));

        const Vec3 eye = snapped_center - (direction * (cascade.radius + extent));
        cascade.view = look_at(eye, snapped_center, up);
        cascade.projection =
            orthographic_reversed_z(-cascade.radius, cascade.radius, -cascade.radius,
                                    cascade.radius, 0.0F, (2.0F * cascade.radius) + extent);
        cascade.view_projection = cascade.projection * cascade.view;

        near_distance = cascade.far_distance;
    }
    return ok();
}

CascadeLookup select_cascade(const CascadeSettings& settings, Span<const ShadowCascade> cascades,
                             f32 view_depth) noexcept {
    CascadeLookup lookup;
    if (cascades.empty()) {
        lookup.fade = 0.0F;
        return lookup;
    }
    const auto count = static_cast<u32>(cascades.size());
    lookup.index = count - 1;
    for (u32 index = 0; index < count; ++index) {
        if (view_depth <= cascades[index].far_distance) {
            lookup.index = index;
            break;
        }
    }

    // The transition band, measured back from this cascade's far edge. Inside it both cascades are
    // sampled and blended, which is what removes the seam a hard switch leaves.
    const ShadowCascade& cascade = cascades[lookup.index];
    if (lookup.index + 1 < count && settings.transition_fraction > 0.0F) {
        const f32 extent = cascade.far_distance - cascade.near_distance;
        const f32 band = extent * math::clamp(settings.transition_fraction, 0.0F, 1.0F);
        if (band > 0.0F && view_depth > cascade.far_distance - band) {
            lookup.blend =
                math::clamp((view_depth - (cascade.far_distance - band)) / band, 0.0F, 1.0F);
        }
    }

    // The distant fade. Past the last cascade there is nothing to sample, so shadowing has to reach
    // zero smoothly rather than stop.
    const f32 distance = math::max(settings.shadow_distance, 1e-3F);
    const f32 fade_start = distance * math::clamp(settings.fade_start_fraction, 0.0F, 1.0F);
    if (view_depth > fade_start) {
        const f32 fade_range = math::max(distance - fade_start, 1e-3F);
        lookup.fade = math::clamp(1.0F - ((view_depth - fade_start) / fade_range), 0.0F, 1.0F);
    }
    return lookup;
}

SunShadowFit fit_sun_shadows(const SunCascadeSettings& settings, const CascadeCamera& camera,
                             Vec3 light_direction, const SunShadowScene& scene) noexcept {
    constexpr f32 kNearPlane = 0.1F;
    // A map hardly finer than the world's is no map worth drawing.
    constexpr f32 kWorthwhile = 0.75F;
    const u32 world_side = math::max(settings.world_resolution, 1U);
    SunShadowFit fit;
    fit.direction = normalize(light_direction);
    const LightAxes axes = light_axes(fit.direction);
    const WorldSquare world = square_over(scene.bounds, axes, world_side);
    fit.radius = world.radius;
    fit.depth_range = (4.0F * world.radius) - kNearPlane;
    fit.texel_world_size = 2.0F * world.radius / static_cast<f32>(world_side);
    fit.world_to_clip = square_clip(world, axes, Vec3{}, kNearPlane, fit.depth_range);
    fit.relative_to_clip = square_clip(world, axes, camera.position, kNearPlane, fit.depth_range);

    const u32 most = math::min(settings.count, kMaxSunCascades);
    const u32 side = math::max(settings.resolution, 1U);
    const u32 step = math::max(settings.step_texels, 1U);
    const ViewBall ball = view_ball(camera);
    f32 reach = math::max(settings.nearest_reach, 1.0e-3F);
    const f32 nearest = distance_to(scene.body, camera.position);
    f32 released = 0.0F;  // the last rung that ends before the world begins
    constexpr f32 kFarthestRung = 1.0e6F;
    while (reach <= math::min(nearest, kFarthestRung)) {
        released = reach;
        reach *= 2.0F;
    }
    f32 covered = 0.0F;
    while (fit.cascade_count < most && covered < scene.farthest_seen) {
        const f32 radius = with_margin(ball.radius * reach, side, step);
        const f32 texel = 2.0F * radius / static_cast<f32>(side);
        const f64 lattice = static_cast<f64>(texel) * step;
        if (texel > kWorthwhile * fit.texel_world_size) {
            break;
        }
        const Vec3 middle = camera.position + (camera.forward * (ball.ahead * reach));
        const f64 x = snapped(along(axes.right, middle), lattice);
        const f64 y = snapped(along(axes.up, middle), lattice);
        SunCascade& cascade = fit.cascades[fit.cascade_count++];
        cascade.reach = reach;
        cascade.texel_world_size = texel;
        cascade.scale = fit.radius / radius;
        cascade.offset_x = static_cast<f32>((world.x - x) / static_cast<f64>(radius));
        cascade.offset_y = static_cast<f32>((world.y - y) / static_cast<f64>(radius));
        covered = reach * (1.0F - settings.blend);
        reach *= 2.0F;
    }
    // Only a full set gains a rung by letting one go.
    if (fit.cascade_count == most && released > 0.0F) {
        fit.last_strength = math::clamp(((nearest / released) - 1.0F) * 4.0F, 0.0F, 1.0F);
    }
    return fit;
}

Mat4 sun_cascade_clip(const SunCascade& cascade, const Mat4& to_clip) noexcept {
    Mat4 out = to_clip;
    for (u32 column = 0; column < 4; ++column) {
        const f32 w = to_clip.at(3, column);
        out.at(0, column) = (to_clip.at(0, column) * cascade.scale) + (w * cascade.offset_x);
        out.at(1, column) = (to_clip.at(1, column) * cascade.scale) + (w * cascade.offset_y);
    }
    return out;
}

CascadeLookup select_sun_cascade(const SunCascadeSettings& settings, const SunShadowFit& fit,
                                 f32 distance) noexcept {
    CascadeLookup lookup;
    while (lookup.index < fit.cascade_count && distance >= fit.cascades[lookup.index].reach) {
        ++lookup.index;
    }
    if (lookup.index == fit.cascade_count) {
        return lookup;
    }
    const f32 reach = fit.cascades[lookup.index].reach;
    const f32 band = math::max(reach * settings.blend, 1.0e-3F);
    lookup.blend = math::clamp((distance - (reach - band)) / band, 0.0F, 1.0F);
    if (lookup.index + 1U == fit.cascade_count) {
        lookup.blend = 1.0F - ((1.0F - lookup.blend) * fit.last_strength);
    }
    return lookup;
}

}  // namespace cy::rendering
