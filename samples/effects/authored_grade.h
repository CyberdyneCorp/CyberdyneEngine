// SPDX-License-Identifier: MIT
#pragma once
// The colours of an authored world's picture, and the film it seems to be taken on.
//
//   ColourGrading
//     enabled            (bool)
//     warmth             (float) -1 to 1: above zero is warmer, below is colder
//     tint               (float) -1 to 1: above zero is greener, below is more magenta
//     contrast           (float) 0 to 2, 1 is none
//     saturation         (float) 0 to 2, 1 is none and 0 is grey
//     lift.r, .g, .b     (float) -0.5 to 0.5, 0 is none: added to the darkest tones
//     gamma.r, .g, .b    (float) 0.2 to 5, 1 is none: bends the middle tones, more is brighter
//     gain.r, .g, .b     (float) 0 to 4, 1 is none: multiplies, the brightest tones the most
//     look               (text)  a .cygrade or a .cube file of the project, applied after the rest
//     vignette           (float) 0 to 1: how much darker the corners are
//     vignette_softness  (float) 0.05 to 1: how far from the corners the darkening begins
//     grain              (float) 0 to 1
//
// A world has one: the first shown. Without it, or with one that changes nothing, it draws the
// frame it always drew, byte for byte.
//
// ALL OF IT IS OF THE PICTURE AS IT IS SHOWN: after the exposure, the bloom and the tone curve, and
// before what the editor draws over it. Controls and look are baked into one table, so that a
// picture pays one lookup however many of them are used.
//
// THE GRAIN IS A FUNCTION OF THE WORLD'S CLOCK, 24 patterns a second: a world that is paused, or
// drawn twice at one moment, has the same.

#include <cy/core/base/expected.h>
#include <cy/core/math/vec.h>
#include <cy/core/memory/allocator.h>
#include <cy/core/memory/array.h>
#include <cy/rendering/grading/grading_renderer.h>
#include <cy/rendering/post/lut.h>
#include <cy/scene/serialization/worldfile.h>

#include <filesystem>
#include <string>

namespace cy::sample::effects {

struct AuthoredGradeSettings {
    /// The object that asks for it.
    u64 identity = 0;
    rendering::GradingSettings controls;
    std::string look;
    rendering::grading::FilmSettings film;

    [[nodiscard]] bool grades() const noexcept { return !look.empty() || !controls.neutral(); }
    [[nodiscard]] bool has_film() const noexcept {
        return film.vignette > 0.0F || film.grain > 0.0F;
    }
};

/// What a world asks for: nothing without one, or where it is off.
[[nodiscard]] AuthoredGradeSettings read_grade(const scene::serialization::World& world);

/// Whether a project's file may be this: below the project, and one of the two kinds.
[[nodiscard]] bool is_look_path(std::string_view path) noexcept;

/// The file of the project that a `.cygrade` at `look` means by `cube`, which is written from its
/// own directory. Empty where that is outside the project.
[[nodiscard]] std::string table_of_look(std::string_view look, std::string_view cube);

class AuthoredGrade {
public:
    explicit AuthoredGrade(Allocator& allocator) noexcept
        : look_table_(allocator), table_(allocator) {}

    void read(const scene::serialization::World& world) { settings_ = read_grade(world); }
    /// Bake the table again if a control moved or the look's file was written. A look that cannot
    /// be read is left out, and `problem` says why.
    [[nodiscard]] Status prepare(const std::string& project) noexcept;

    [[nodiscard]] const AuthoredGradeSettings& settings() const noexcept { return settings_; }
    /// Whether the picture needs a resolve of its own.
    [[nodiscard]] bool wanted() const noexcept { return graded() || settings_.has_film(); }
    [[nodiscard]] bool graded() const noexcept { return baked_; }
    [[nodiscard]] Span<const Vec3> table() const noexcept { return table_.span(); }
    /// Another number is another table.
    [[nodiscard]] u32 revision() const noexcept { return revision_; }
    [[nodiscard]] rendering::grading::FilmSettings film_at(f32 seconds) const noexcept;
    /// Why the look is not in the picture, or null.
    [[nodiscard]] const char* problem() const noexcept { return problem_; }

private:
    using Written = std::filesystem::file_time_type;

    /// The look the settings name, whose file is at `path`.
    [[nodiscard]] Status load(const std::string& project, const std::string& path) noexcept;
    /// Read the look again if it is another, or was written since. Whether it was.
    [[nodiscard]] bool refresh_look(const std::string& project) noexcept;
    [[nodiscard]] Status bake() noexcept;

    AuthoredGradeSettings settings_;
    const char* problem_ = nullptr;

    std::string look_path_;
    std::string cube_path_;
    Written look_written_;
    Written cube_written_;
    Array<Vec3> look_table_;
    u32 look_size_ = 0;

    rendering::GradingSettings baked_controls_;
    bool baked_ = false;
    Array<Vec3> table_;
    u32 revision_ = 0;
};

}  // namespace cy::sample::effects
