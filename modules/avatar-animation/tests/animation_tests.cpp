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

void test_invalid_joint_is_rejected() {
    AnimationClip clip;
    clip.duration = 1.0F;
    JointTrack invalid;
    invalid.joint = 4;
    clip.tracks.push_back(invalid);
    Pose bind_pose(1), output;
    require(!sample_clip(clip, 0.5F, bind_pose, output), "invalid joint must fail");
}

} // namespace

int main() {
    test_linear_sampling_and_bind_pose();
    test_loop_and_clamp();
    test_quaternion_slerp();
    test_pose_blending();
    test_invalid_joint_is_rejected();
    std::cout << "All Avatar Animation tests passed.\n";
    return EXIT_SUCCESS;
}
