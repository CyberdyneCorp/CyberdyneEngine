// SPDX-License-Identifier: MIT
// See authored_grade.h.

#include "authored_grade.h"

#include "authored_fields.h"

#include <cy/rendering/grading/look_file.h>
#include <cy/rendering/post/look.h>

#include <cstring>
#include <string_view>
#include <system_error>

namespace cy::sample::effects {
namespace {

namespace files = std::filesystem;
using rendering::GradingSettings;

constexpr std::string_view kType = "ColourGrading";
constexpr f32 kNeutralKelvin = 6500.0F;
constexpr f32 kGrainsPerSecond = 24.0F;
/// The most that a grain of strength 1 moves a middle grey, of the display's range.
constexpr f32 kMostGrain = 0.16F;
/// Below this no pixel of eight bits changes.
constexpr f32 kLeast = 1.0F / 512.0F;
constexpr FieldRange kEitherWay{-1.0F, 1.0F};
constexpr FieldRange kUpToTwice{0.0F, 2.0F};

constexpr usize kEntries =
    usize{rendering::kDisplayLutSize} * rendering::kDisplayLutSize * rendering::kDisplayLutSize;

[[nodiscard]] Vec3 colour(const ComponentReader& from, const char* const (&names)[3], f32 fallback,
                          FieldRange range) noexcept {
    return {number(from, names[0], fallback, range), number(from, names[1], fallback, range),
            number(from, names[2], fallback, range)};
}

[[nodiscard]] files::file_time_type written(const std::string& path) noexcept {
    std::error_code failed;
    const auto when = files::last_write_time(path, failed);
    return failed || path.empty() ? files::file_time_type::min() : when;
}

[[nodiscard]] Vec3 decoded(Vec3 encoded) noexcept {
    return {rendering::display_log_decode(encoded.x), rendering::display_log_decode(encoded.y),
            rendering::display_log_decode(encoded.z)};
}
[[nodiscard]] Vec3 encoded(Vec3 linear) noexcept {
    return {rendering::display_log_encode(linear.x), rendering::display_log_encode(linear.y),
            rendering::display_log_encode(linear.z)};
}

/// Whether the two bake the same table, of the controls a world has.
[[nodiscard]] bool same(const GradingSettings& a, const GradingSettings& b) noexcept {
    return a.temperature == b.temperature && a.tint == b.tint && a.contrast == b.contrast &&
           a.saturation == b.saturation && a.lift == b.lift && a.gamma == b.gamma &&
           a.gain == b.gain;
}

/// Whether a path says a file below the project, wherever that is.
[[nodiscard]] bool is_below(std::string_view path) noexcept {
    return !path.empty() && path.front() != '/' && path.find('\\') == std::string_view::npos &&
           path.find(':') == std::string_view::npos && path.find("..") == std::string_view::npos;
}

}  // namespace

bool is_look_path(std::string_view path) noexcept {
    return is_below(path) && (path.ends_with(".cygrade") || path.ends_with(".cube"));
}

std::string table_of_look(std::string_view look, std::string_view cube) {
    std::string table =
        (files::path(look).parent_path() / files::path(cube)).lexically_normal().generic_string();
    return is_below(table) ? table : std::string();
}

AuthoredGradeSettings read_grade(const World& world) {
    AuthoredGradeSettings out;
    read_each(world, kType, [&out](const WorldNode& node, const ComponentReader& from) {
        if (!from.flag("enabled", true)) {
            return true;
        }
        out.identity = node.identity;
        GradingSettings& controls = out.controls;
        controls.temperature = kNeutralKelvin * (1.0F - number(from, "warmth", 0.0F, kEitherWay));
        controls.tint = number(from, "tint", 0.0F, kEitherWay);
        controls.contrast = number(from, "contrast", 1.0F, kUpToTwice);
        controls.saturation = number(from, "saturation", 1.0F, kUpToTwice);
        controls.lift = colour(from, {"lift.r", "lift.g", "lift.b"}, 0.0F, {-0.5F, 0.5F});
        controls.gamma = colour(from, {"gamma.r", "gamma.g", "gamma.b"}, 1.0F, {0.2F, 5.0F});
        controls.gain = colour(from, {"gain.r", "gain.g", "gain.b"}, 1.0F, {0.0F, 4.0F});
        out.look = std::string(from.text("look"));
        const f32 vignette = number(from, "vignette", 0.0F, {});
        out.film.vignette = vignette < kLeast ? 0.0F : vignette;
        out.film.vignette_start = 1.0F - number(from, "vignette_softness", 0.6F, {0.05F, 1.0F});
        const f32 grain = number(from, "grain", 0.0F, {}) * kMostGrain;
        out.film.grain = grain < kLeast ? 0.0F : grain;
        return true;
    });
    return out;
}

rendering::grading::FilmSettings AuthoredGrade::film_at(f32 seconds) const noexcept {
    rendering::grading::FilmSettings film = settings_.film;
    const f64 pattern = std::floor(static_cast<f64>(seconds) * static_cast<f64>(kGrainsPerSecond));
    film.picture = pattern > 0.0 ? static_cast<u32>(std::fmod(pattern, 16777216.0)) : 0U;
    return film;
}

Status AuthoredGrade::load(const std::string& project, const std::string& path) noexcept {
    look_size_ = 0;
    cube_path_.clear();
    Allocator& allocator = look_table_.allocator();
    if (path.ends_with(".cygrade")) {
        rendering::Look look;
        if (Status parsed = rendering::grading::read_look(path.c_str(), allocator, look); !parsed) {
            return parsed;
        }
        if (look.cube[0] != '\0') {
            const std::string cube = table_of_look(settings_.look, look.cube);
            if (cube.empty()) {
                return fail(ErrorCode::InvalidArgument,
                            "the .cube that a look names is a file inside the project");
            }
            cube_path_ = project + "/" + cube;
        }
        const Status read =
            rendering::grading::load_look(path.c_str(), allocator, look, look_table_);
        if (read) {
            look_size_ = look.lut_size;
        }
        return read;
    }
    rendering::CubeLut cube(allocator);
    if (Status read = rendering::grading::load_cube(path.c_str(), cube); !read) {
        return read;
    }
    if (Status sized = look_table_.resize(kEntries); !sized) {
        return sized;
    }
    rendering::DisplayGrade grade;
    grade.cube = &cube;
    if (!rendering::bake_display_lut(grade, rendering::kDisplayLutSize, look_table_.data(),
                                     look_table_.size())) {
        return fail(ErrorCode::InvalidArgument, "the table of the .cube cannot be used");
    }
    look_size_ = rendering::kDisplayLutSize;
    return ok();
}

bool AuthoredGrade::refresh_look(const std::string& project) noexcept {
    const std::string path =
        settings_.look.empty() ? std::string() : project + "/" + settings_.look;
    const Written look_written = written(path);
    if (path == look_path_ && look_written == look_written_ &&
        written(cube_path_) == cube_written_) {
        return false;
    }
    look_path_ = path;
    look_written_ = look_written;
    look_size_ = 0;
    problem_ = nullptr;
    if (path.empty()) {
        cube_path_.clear();
    } else if (!is_look_path(settings_.look)) {
        problem_ = "a look is a .cygrade or a .cube file inside the project";
    } else if (Status loaded = load(project, path); !loaded) {
        problem_ = loaded.error().message;
    }
    cube_written_ = written(cube_path_);
    return true;
}

Status AuthoredGrade::bake() noexcept {
    if (Status sized = table_.resize(kEntries); !sized) {
        return sized;
    }
    rendering::DisplayGrade grade;
    grade.settings = settings_.controls;
    if (!rendering::bake_display_lut(grade, rendering::kDisplayLutSize, table_.data(),
                                     table_.size())) {
        return fail(ErrorCode::Internal, "the colour grade could not be baked");
    }
    if (look_size_ != 0) {
        for (Vec3& entry : table_) {
            entry = encoded(
                rendering::sample_display_lut(look_table_.data(), look_size_, decoded(entry)));
        }
    }
    ++revision_;
    return ok();
}

Status AuthoredGrade::prepare(const std::string& project) noexcept {
    const bool another_look = refresh_look(project);
    if (look_size_ == 0 && settings_.controls.neutral()) {
        baked_ = false;
        return ok();
    }
    if (baked_ && !another_look && same(settings_.controls, baked_controls_)) {
        return ok();
    }
    baked_controls_ = settings_.controls;
    baked_ = true;
    return bake();
}

}  // namespace cy::sample::effects
