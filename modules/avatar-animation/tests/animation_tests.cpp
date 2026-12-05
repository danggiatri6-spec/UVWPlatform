#include "uvw/avatar_animation/animation.hpp"

#include <cmath>
#include <cstdlib>
#include <iostream>

using namespace uvw::avatar_animation;

namespace {

void require(bool condition, const char* message) {
    if (!condition) {
        std::cerr << "FAILED: " << message << '\n';
        std::exit(EXIT_FAILURE);
    }
}

bool near(float a, float b, float epsilon = 1.0e-4F) {
    return std::abs(a - b) <= epsilon;
}

void test_linear_sampling_and_bind_pose() {
    Pose bind_pose(2);
    bind_pose[1].translation = {0.0F, 3.0F, 0.0F};

    AnimationClip clip;
    clip.name = "walk";
    clip.duration = 2.0F;
    JointTrack root;
    root.joint = 0;
    root.translations = {{0.0F, {0.0F, 0.0F, 0.0F}}, {2.0F, {2.0F, 0.0F, 0.0F}}};
    clip.tracks.push_back(root);

    Pose output;
    require(sample_clip(clip, 1.0F, bind_pose, output, PlaybackMode::Clamp),
            "clip should sample");
    require(near(output[0].translation.x, 1.0F), "translation midpoint");
    require(near(output[1].translation.y, 3.0F), "untouched joint retains bind pose");
}

void test_loop_and_clamp() {
    AnimationClip clip;
    clip.duration = 2.0F;
    JointTrack root;
    root.joint = 0;
    root.translations = {{0.0F, {0.0F, 0.0F, 0.0F}}, {2.0F, {2.0F, 0.0F, 0.0F}}};
    clip.tracks.push_back(root);
    Pose bind_pose(1), output;

    require(sample_clip(clip, 3.0F, bind_pose, output, PlaybackMode::Loop),
            "loop sample should succeed");
    require(near(output[0].translation.x, 1.0F), "loop wraps 3s to 1s");
    require(sample_clip(clip, 3.0F, bind_pose, output, PlaybackMode::Clamp),
            "clamp sample should succeed");
    require(near(output[0].translation.x, 2.0F), "clamp holds final key");
}

void test_quaternion_slerp() {
    const float half_sqrt = std::sqrt(0.5F);
    const Quat identity{};
    const Quat quarter_turn{0.0F, 0.0F, half_sqrt, half_sqrt};
    const Quat halfway = slerp(identity, quarter_turn, 0.5F);
    require(near(halfway.z, std::sin(3.1415926535F / 8.0F)), "slerp z component");
    require(near(halfway.w, std::cos(3.1415926535F / 8.0F)), "slerp w component");
}

void test_pose_blending() {
    Pose a(1), b(1), output;
    a[0].translation = {0.0F, 0.0F, 0.0F};
    b[0].translation = {10.0F, 2.0F, 0.0F};
    blend_poses(a, b, 0.25F, output);
    require(near(output[0].translation.x, 2.5F), "weighted translation blend");
    require(near(output[0].translation.y, 0.5F), "weighted translation blend y");
}

void test_invalid_joint_is_rejected_without_partial_output() {
    AnimationClip clip;
    clip.duration = 1.0F;
    JointTrack invalid;
    invalid.joint = 4;
    clip.tracks.push_back(invalid);
    Pose bind_pose(1), output(1);
    output[0].translation = {99.0F, 0.0F, 0.0F};
    require(!sample_clip(clip, 0.5F, bind_pose, output),
            "invalid joint must fail");
    require(near(output[0].translation.x, 99.0F),
            "failed sample must not partially overwrite output");
}

void test_clip_validation() {
    AnimationClip clip;
    clip.duration = 1.0F;
    JointTrack track;
    track.joint = 0;
    track.translations = {
        {0.75F, {1.0F, 0.0F, 0.0F}},
        {0.25F, {2.0F, 0.0F, 0.0F}}
    };
    clip.tracks.push_back(track);
    require(!validate_clip(clip), "unordered keys must be rejected");

    clip.tracks[0].translations = {
        {0.0F, {0.0F, 0.0F, 0.0F}},
        {1.0F, {1.0F, 0.0F, 0.0F}}
    };
    clip.tracks.push_back(clip.tracks[0]);
    require(!validate_clip(clip), "duplicate joint tracks must be rejected");
}

void test_masked_layer_blending() {
    Pose base(3), layer(3), output;
    for (std::size_t i = 0; i < 3; ++i) {
        base[i].translation = {0.0F, 0.0F, 0.0F};
        layer[i].translation = {10.0F, 0.0F, 0.0F};
    }
    const std::vector<float> upper_body_mask{0.0F, 1.0F, 0.5F};
    blend_poses_masked(base, layer, upper_body_mask, 0.8F, output);
    require(near(output[0].translation.x, 0.0F), "masked-out joint stays on base pose");
    require(near(output[1].translation.x, 8.0F), "full mask applies global layer weight");
    require(near(output[2].translation.x, 4.0F), "partial mask scales layer weight");
}

void test_state_machine_cross_fade_timing() {
    AnimationStateMachine machine(
        {1, 2, 3},
        {{1, 2, 0.5F}, {2, 3, 0.25F}});

    require(machine.is_configured(), "state machine should be configured");
    require(machine.set_initial_state(1), "initial state should be accepted");
    require(machine.request_transition(2), "configured transition should be accepted");
    require(machine.is_transitioning(), "transition should be active");
    require(machine.active_state() == 1, "source remains active during cross-fade");
    require(machine.target_state() == 2, "target state should be exposed");

    machine.advance(0.2F);
    require(near(machine.blend_weight(), 0.4F), "cross-fade weight after 0.2 seconds");
    machine.advance(0.3F);
    require(!machine.is_transitioning(), "transition should complete");
    require(machine.active_state() == 2, "target becomes active at completion");
    require(near(machine.blend_weight(), 0.0F), "completed transition has no active blend");
}

void test_state_machine_rejects_undefined_transition() {
    AnimationStateMachine machine({10, 20}, {{10, 20, 0.0F}});
    require(machine.set_initial_state(10), "initial state should be accepted");
    require(!machine.request_transition(99), "unknown state should be rejected");
    require(machine.request_transition(20),
            "zero-duration configured transition should be accepted");
    require(machine.active_state() == 20, "zero-duration transition should switch immediately");
}

} // namespace

int main() {
    test_linear_sampling_and_bind_pose();
    test_loop_and_clamp();
    test_quaternion_slerp();
    test_pose_blending();
    test_invalid_joint_is_rejected_without_partial_output();
    test_clip_validation();
    test_masked_layer_blending();
    test_state_machine_cross_fade_timing();
    test_state_machine_rejects_undefined_transition();
    std::cout << "All Avatar Animation tests passed.\n";
    return EXIT_SUCCESS;
}
