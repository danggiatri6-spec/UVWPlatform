#pragma once

#include "uvw/avatar_animation/animation.hpp"

#include <cstddef>
#include <cstdint>
#include <vector>

namespace uvw::avatar_animation {

using GraphNodeId = std::uint32_t;

enum class AnimationGraphNodeKind {
    Clip,
    Blend,
    Output
};

// Clip nodes reference an entry in the caller-owned clip array.
// Blend nodes use input_a/input_b and blend_weight (0 = A, 1 = B).
// Output nodes use input_a as their single source.
struct AnimationGraphNode {
    GraphNodeId id{0};
    AnimationGraphNodeKind kind{AnimationGraphNodeKind::Clip};
    std::size_t clip_index{0};
    GraphNodeId input_a{0};
    GraphNodeId input_b{0};
    float blend_weight{0.0F};
};

struct AnimationGraph {
    std::vector<AnimationGraphNode> nodes;
    GraphNodeId output_node{0};
};

// Validates node identity, references, output shape, blend weights, and cycles.
// clip_count is used to reject clip nodes that reference unavailable clip slots.
[[nodiscard]] bool validate_graph(
    const AnimationGraph& graph, std::size_t clip_count);

// Evaluates the graph at one shared clip time. Clip storage and bind pose remain
// caller-owned. On failure, output is left unchanged.
[[nodiscard]] bool evaluate_graph(
    const AnimationGraph& graph,
    const std::vector<AnimationClip>& clips,
    float time_seconds,
    const Pose& bind_pose,
    Pose& output,
    PlaybackMode mode = PlaybackMode::Loop);

} // namespace uvw::avatar_animation
