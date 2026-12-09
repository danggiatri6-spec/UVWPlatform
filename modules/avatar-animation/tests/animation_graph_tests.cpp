#include "uvw/avatar_animation/animation_graph.hpp"

#include <cmath>
#include <cstdlib>
#include <iostream>
#include <vector>

using namespace uvw::avatar_animation;

namespace {
void require(bool condition, const char* message) {
    if (!condition) {
        std::cerr << "FAILED: " << message << '\n';
        std::exit(EXIT_FAILURE);
    }
}
bool near(float a, float b) { return std::abs(a - b) <= 1.0e-4F; }

AnimationClip clip_at(float x) {
    AnimationClip clip;
    clip.duration = 1.0F;
    JointTrack track;
    track.joint = 0;
    track.translations = {{0.0F, {x, 0.0F, 0.0F}}, {1.0F, {x, 0.0F, 0.0F}}};
    clip.tracks.push_back(track);
    return clip;
}
AnimationGraph blend_graph(float weight) {
    AnimationGraph graph;
    graph.nodes = {
        {1, AnimationGraphNodeKind::Clip, 0},
        {2, AnimationGraphNodeKind::Clip, 1},
        {3, AnimationGraphNodeKind::Blend, 0, 1, 2, weight},
        {4, AnimationGraphNodeKind::Output, 0, 3}
    };
    graph.output_node = 4;
    return graph;
}
void test_clip_blend_output() {
    const std::vector<AnimationClip> clips{clip_at(0.0F), clip_at(10.0F)};
    const auto graph = blend_graph(0.25F);
    Pose bind_pose(1), output;
    require(validate_graph(graph, clips.size()), "valid Clip -> Blend -> Output graph");
    require(evaluate_graph(graph, clips, 0.5F, bind_pose, output, PlaybackMode::Clamp),
            "graph evaluation succeeds");
    require(output.size() == 1 && near(output[0].translation.x, 2.5F),
            "blend result is weighted correctly");
}
void test_invalid_references_weights_and_kind() {
    const std::vector<AnimationClip> clips{clip_at(0.0F), clip_at(1.0F)};
    auto missing = blend_graph(0.5F);
    missing.nodes[2].input_b = 99;
    require(!validate_graph(missing, clips.size()), "missing node reference rejected");

    auto bad_clip = blend_graph(0.5F);
    bad_clip.nodes[0].clip_index = clips.size();
    require(!validate_graph(bad_clip, clips.size()), "invalid clip index rejected");

    require(!validate_graph(blend_graph(1.5F), clips.size()), "invalid blend weight rejected");

    auto bad_kind = blend_graph(0.5F);
    bad_kind.nodes[0].kind = static_cast<AnimationGraphNodeKind>(255);
    require(!validate_graph(bad_kind, clips.size()), "unknown node kind rejected");
}
void test_cycle_rejected() {
    AnimationGraph graph;
    graph.nodes = {
        {1, AnimationGraphNodeKind::Clip, 0},
        {2, AnimationGraphNodeKind::Blend, 0, 3, 1, 0.5F},
        {3, AnimationGraphNodeKind::Output, 0, 2}
    };
    graph.output_node = 3;
    require(!validate_graph(graph, 1), "cycle through Blend and Output rejected");
}
void test_failed_evaluation_is_transactional() {
    AnimationClip bad;
    bad.duration = 1.0F;
    JointTrack invalid;
    invalid.joint = 7;
    bad.tracks.push_back(invalid);
    AnimationGraph graph;
    graph.nodes = {
        {1, AnimationGraphNodeKind::Clip, 0},
        {2, AnimationGraphNodeKind::Output, 0, 1}
    };
    graph.output_node = 2;
    Pose bind_pose(1), output(1);
    output[0].translation.x = 42.0F;
    require(!evaluate_graph(graph, {bad}, 0.5F, bind_pose, output),
            "invalid clip sample causes evaluation failure");
    require(output.size() == 1 && near(output[0].translation.x, 42.0F),
            "failed evaluation leaves caller output unchanged");
}
} // namespace

int main() {
    test_clip_blend_output();
    test_invalid_references_weights_and_kind();
    test_cycle_rejected();
    test_failed_evaluation_is_transactional();
    std::cout << "All Animation Graph tests passed.\n";
    return EXIT_SUCCESS;
}
