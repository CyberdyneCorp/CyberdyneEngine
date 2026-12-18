// SPDX-License-Identifier: MIT
// `integration.camera_input` — `camera-system`'s "Camera settings and accessibility": look
// sensitivity applied once, in the input pipeline, and never a second time by a camera.
//
// "Settings SHALL be applied in one place — as processors, modifiers, or rig parameters — and SHALL
// NOT be duplicated independently by input and camera implementations", with the scenario "WHEN a
// player changes look sensitivity THEN it SHALL apply once in the pipeline, and no camera code
// SHALL apply it a second time."
//
// So a real input server and a real camera server, wired the way a game wires them: a mouse look
// action whose binding carries a `SettingScale` modifier keyed on the player's `look_sensitivity`,
// whose value becomes an orbit's look intent. Doubling the player's sensitivity doubles the turn,
// exactly; telling the CAMERA the sensitivity changed (`CameraSettings::look_sensitivity`, which it
// carries for reporting) changes nothing — which is what "no camera code applies it a second time"
// means when it is measured.

#include <cy/core/memory/system_allocator.h>
#include <cy/servers/camera/server.h>
#include <cy/servers/input/server.h>
#include <cy/test/test.h>

#include <cmath>
#include <utility>

using namespace cy;

namespace {

Allocator& memory() {
    return system_allocator(MemoryDomain::Engine);
}

constexpr Nanoseconds kMs = 1'000'000;

camera::RigNodeDesc node(const char* id, const char* input, camera::RigNodeKind kind) {
    camera::RigNodeDesc desc;
    desc.id = Name::intern(id);
    desc.input = input == nullptr ? Name{} : Name::intern(input);
    desc.kind = kind;
    return desc;
}

/// One player: a mouse whose look is scaled by their sensitivity setting, and an orbit camera.
struct Player {
    input::InputServer input{memory()};
    camera::CameraServer cameras{memory()};
    input::ActionId look = 0;
    input::DeviceId mouse;
    camera::RigHandle rig;
    camera::TargetSample target;
    u64 tick = 0;

    Player() {
        CY_REQUIRE(input.configure(input::InputServerConfig{}).has_value());
        CY_REQUIRE(input.initialize().has_value());
        input::ActionDeclaration declaration;
        declaration.name = Name::intern("Look");
        declaration.stable_id = input::ActionStableId{1};
        declaration.type = input::ActionValueType::Axis2;
        auto declared = input.actions().declare(declaration);
        CY_REQUIRE(declared.has_value());
        look = declared.value();
        CY_REQUIRE(input.finalize_declarations().has_value());

        input::Binding binding;
        binding.action = look;
        binding.kind = input::BindingKind::Axis2D;
        binding.interpretation = input::Interpretation::Delta;
        binding.component_count = 2;
        binding.components[0] = {input::mouse_control(input::MouseControl::MoveX),
                                 Vec3{0.001F, 0.0F, 0.0F}};
        binding.components[1] = {input::mouse_control(input::MouseControl::MoveY),
                                 Vec3{0.0F, 0.001F, 0.0F}};
        binding.modifier.kind = input::ModifierKind::SettingScale;
        binding.modifier.key = Name::intern("look_sensitivity");
        binding.modifier.fallback = 1.0F;
        binding.trigger.kind = input::TriggerKind::Down;
        binding.trigger.actuation_threshold = 0.0F;
        input::MappingContext context(memory());
        CY_REQUIRE(context.add(binding).has_value());
        auto registered = input.register_context(std::move(context));
        CY_REQUIRE(registered.has_value());
        CY_REQUIRE(input.user(0).push_context(registered.value(), 0).has_value());
        input::DeviceDescription description;
        description.kind = input::DeviceKind::Mouse;
        auto connected = input.devices().connect(description, 0);
        CY_REQUIRE(connected.has_value());
        mouse = connected.value();
        CY_REQUIRE(input.assign(mouse, 0, 0).has_value());

        CY_REQUIRE(static_cast<bool>(cameras.configure(camera::CameraServerConfig{})));
        CY_REQUIRE(static_cast<bool>(cameras.initialize()));
        camera::RigDefinition definition(memory());
        definition.name = Name::intern("orbit");
        (void)definition.nodes.push_back(node("target", nullptr, camera::RigNodeKind::Target));
        camera::RigNodeDesc orbit = node("orbit", "target", camera::RigNodeKind::Orbit);
        orbit.orbit.distance_half_life = 0.0F;
        (void)definition.nodes.push_back(orbit);
        (void)definition.nodes.push_back(node("output", "orbit", camera::RigNodeKind::Output));
        auto created = cameras.create_definition(definition);
        CY_REQUIRE(static_cast<bool>(created));
        auto made = cameras.create_rig(*created, camera::RigConfig{});
        CY_REQUIRE(static_cast<bool>(made));
        rig = *made;
        camera::TargetBinding bound;
        bound.kind = camera::TargetKind::Entity;
        bound.stable_id = 1;
        CY_REQUIRE(static_cast<bool>(cameras.set_target(rig, bound)));
        target.stable_id = 1;
        target.valid = true;
        (void)frame();
    }

    /// One frame: resolve input, hand the look to the camera as intent, evaluate.
    const camera::EvaluatedCamera& frame() {
        ++tick;
        input.resolve_tick(tick, static_cast<Nanoseconds>(tick) * 16 * kMs, 1.0F / 60.0F);
        camera::CameraIntent intent;
        const Vec3 axis = input.user(0).action_state(look).value.axis;
        intent.look = Vec2{axis.x, axis.y};
        CY_REQUIRE(static_cast<bool>(cameras.apply_intent(rig, intent)));
        camera::EvaluationContext context;
        context.delta_seconds = 1.0F / 60.0F;
        context.targets = Span<const camera::TargetSample>(&target, 1);
        CY_REQUIRE(static_cast<bool>(cameras.evaluate(rig, context)));
        return *cameras.evaluated(rig);
    }

    /// The orbit's yaw after the mouse moves `counts` to the right.
    f32 turn(f32 counts) {
        const f32 before = yaw();
        CY_REQUIRE(input
                       .inject(mouse, input::mouse_control(input::MouseControl::MoveX), counts,
                               (static_cast<Nanoseconds>(tick) * 16 * kMs) + kMs)
                       .has_value());
        (void)frame();
        return yaw() - before;
    }

    f32 yaw() const {
        const Vec3 offset = cameras.evaluated(rig)->pose.translation;
        return std::atan2(offset.x, offset.z);
    }
};

}  // namespace

CY_TEST_CASE("camera input: look sensitivity applies once, in the input pipeline") {
    Player baseline;
    const f32 base_turn = baseline.turn(200.0F);
    CY_REQUIRE(std::fabs(base_turn) > 0.05F);

    // The player doubles their sensitivity: one setting on the input user, read by the binding's
    // modifier. The turn doubles, exactly.
    Player doubled;
    CY_REQUIRE(static_cast<bool>(
        doubled.input.user(0).set_setting(Name::intern("look_sensitivity"), 2.0F)));
    const f32 doubled_turn = doubled.turn(200.0F);
    CY_CHECK_NEAR(doubled_turn, 2.0F * base_turn, 1e-4F);

    // And the camera, told the same setting, applies nothing on top. Doubling it there too would
    // make the turn four times the original: the duplication the requirement forbids.
    Player reported;
    CY_REQUIRE(static_cast<bool>(
        reported.input.user(0).set_setting(Name::intern("look_sensitivity"), 2.0F)));
    camera::CameraSettings settings;
    settings.look_sensitivity = 2.0F;
    settings.aim_sensitivity = 2.0F;
    reported.cameras.set_settings(settings);
    CY_CHECK_NEAR(reported.turn(200.0F), doubled_turn, 1e-4F);
}
