// SPDX-License-Identifier: MIT
// A level's animated characters and effects, checked and stored by the cook and loaded as a game
// loads them, with no device: what is stored is what was authored, and what cannot be shown is
// refused naming the rig, the object and the reason. smoke.playable_world plays them.

#include <cy/test/test.h>

#include <algorithm>
#include <string>

#include "graph_surface.h"
#include "level_copy.h"
#include "presence_cook.h"
#include "scene_effect_system.h"

#if defined(CY_WORLD_HAS_ANIMATION) && defined(CY_EDITOR_WINDOW_HAS_VFX)

#    include <cy/vfx/stored.h>

namespace {

namespace window = cy::sample::editor_window;
using namespace sample::authored;
using namespace sample::authored::testing;

const std::string kRig = "/.cy/cooked/animation/guard/";
const std::string kEffect = "effects/embers.cyvfxdoc";

/// The quoted text that follows `key` in `text`.
[[nodiscard]] std::string quoted_after(const std::string& text, const std::string& key) {
    const usize found = text.find(key + '"');
    CY_TEST_INFO(text);
    CY_REQUIRE(found != std::string::npos);
    const usize first = found + key.size() + 1;
    return text.substr(first, text.find('"', first) - first);
}

/// The path of the cooked asset that the rig's manifest gives as its `part`.
[[nodiscard]] std::string cooked_part(const Level& level, const std::string& part) {
    return "/.cy/cooked/" +
           quoted_after(slurp(level.at("level" + kRig + "rig.cyrig")), "\n" + part + " ") +
           ".cyasset";
}

struct Cooked {
    explicit Cooked(const Level& level) {
        std::string detail;
        const cy::Status cooked = level.cook("out", report, detail);
        CY_TEST_INFO(detail);
        CY_REQUIRE(cooked.has_value());
    }
    CookReport report;
};

}  // namespace

CY_TEST_CASE("the package holds the level's rig as it was baked, and its effect compiled") {
    const Level level("presence", {});
    const Cooked cooked(level);
    CY_CHECK_EQ(cooked.report.rigs, 1U);
    CY_CHECK_EQ(cooked.report.effects, 1U);
    CY_CHECK(tree(level.at("level" + kRig)) == tree(level.at("out/project" + kRig)));
    for (const std::string part : {"skeleton", "mesh"}) {
        const std::string path = cooked_part(level, part);
        CY_CHECK(slurp(level.at("level" + path)) == slurp(level.at("out/project" + path)));
    }
    CY_CHECK_FALSE(files::exists(level.at("out/project/" + kEffect)));

    const auto stored =
        window::stored_effect_system(kEffect, level.at("out/project").string(), allocator());
    const auto compiled =
        window::compile_effect_system(kEffect, level.at("level").string(), allocator());
    CY_REQUIRE(stored.has_value());
    CY_REQUIRE(compiled.has_value());
    cy::Array<u8> held(allocator());
    cy::Array<u8> made(allocator());
    CY_REQUIRE(cy::vfx::write_stored_system(*stored, held).has_value());
    CY_REQUIRE(cy::vfx::write_stored_system(*compiled, made).has_value());
    CY_CHECK(std::ranges::equal(held.span(), made.span()));
}

CY_TEST_CASE("a rig that would not play is refused when packaging, by name") {
    const Level level("rigs", {});
    const files::path manifest = level.at("level" + kRig + "rig.cyrig");
    const std::string whole = slurp(manifest);
    spill(manifest, "cyrig 1\nnot a rig\n");
    CY_CHECK(contains(level.refused_cook(), "the animation rig 'guard'"));
    spill(manifest, whole);

    const files::path program = level.at("level" + kRig + "program.cyasset");
    const std::string compiled = slurp(program);
    spill(program, compiled.substr(0, compiled.size() / 2));
    CY_CHECK(contains(level.refused_cook(), "the animation rig 'guard'"));
    spill(program, compiled);

    files::remove(level.at("level" + cooked_part(level, "skeleton")));
    CY_CHECK(contains(level.refused_cook(), "the animation rig 'guard'"));
}

CY_TEST_CASE("a character the skinned pipelines cannot draw is refused, by object and material") {
    const Level level("shaded", {"masonry"});
    // The guard's material becomes a graph with a shader of its own.
    level.rewrite(quoted_after(slurp(kLevel + "/characters/guard.glb.import"),
                               "sub_asset.\"material/armour\" = "),
                  "materials/masonry.cygraph");
    const std::string told = level.refused_cook();
    CY_CHECK(contains(told, "'Guard', materials/masonry.cygraph"));
    CY_CHECK(contains(told, "an imported material or a graph of one colour"));
}

CY_TEST_CASE("an effect that cannot be shown is refused when packaging, by object and asset") {
    const Level level("effects", {});
    const files::path document = level.at("level/" + kEffect);
    const std::string whole = slurp(document);
    spill(document, "cyvfxdoc 1\n00");
    CY_CHECK(level.refused_cook().starts_with("'Embers', " + kEffect));
    files::remove(document);
    CY_CHECK(level.refused_cook().starts_with("'Embers', " + kEffect));
    spill(document, whole);
    level.rewrite("system.density.float", "system.nothing.float");
    CY_CHECK(level.refused_cook().starts_with("'Embers', " + kEffect));
}

CY_TEST_CASE("a stored effect that is missing, damaged or of another version is refused") {
    const Level level("stored", {});
    const Cooked cooked(level);
    const std::string project = level.at("out/project").string();
    const files::path path = files::path(project) / window::stored_effect_path(kEffect);
    const std::string whole = slurp(path);
    const auto loads = [&] {
        return window::stored_effect_system(kEffect, project, allocator()).has_value();
    };
    CY_CHECK(loads());
    for (usize at = 0; at < whole.size(); at += (whole.size() / 24) + 1) {
        std::string altered = whole;
        altered[at] = static_cast<char>(altered[at] ^ 0x10);
        spill(path, altered);
        CY_CHECK_FALSE(loads());
    }
    spill(path, whole.substr(0, whole.size() / 2));
    CY_CHECK_FALSE(loads());
    files::remove(path);
    CY_CHECK_FALSE(loads());
}

#endif
