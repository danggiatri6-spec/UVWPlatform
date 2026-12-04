#pragma once

#include <cstddef>
#include <cstdint>
#include <memory>
#include <vector>

#include <uvw/avatar/CanonicalBoneRegistry.hpp>
#include <uvw/avatar/MathTypes.hpp>
#include "AnimationClip.hpp"

namespace uvw::runtime::avatar {

using AnimationGraphNodeId = std::uint32_t;

enum class AnimationGraphNodeKind : std::uint8_t {
    Clip,
    Blend,
    Output
};

/// Clip nodes address the clip array; Blend nodes mix two local poses;
/// Output selects the graph's final local pose.
struct AnimationGraphNode {
    AnimationGraphNodeId id = 0;
    AnimationGraphNodeKind kind = AnimationGraphNodeKind::Clip;
    std::size_t clipIndex = 0;
    AnimationGraphNodeId inputA = 0;
    AnimationGraphNodeId inputB = 0;
    float blendWeight = 0.0f;
};

struct AnimationGraph {
    std::vector<AnimationGraphNode> nodes;
    AnimationGraphNodeId outputNode = 0;
};

using AnimationLocalPose = std::vector<uvw::avatar::Transform>;

/// Rejects duplicate IDs, missing references, invalid clip slots, invalid
/// blend weights, invalid node kinds, invalid output shape, and cycles.
[[nodiscard]] bool validateAnimationGraph(
    const AnimationGraph& graph,
    const std::vector<std::shared_ptr<const AnimationClip>>& clips);

/// Evaluates against the target asset's canonical BoneID -> JointIndex mapping.
/// The caller's bind pose and output use the canonical UVW Transform type.
/// On failure, output is unchanged.
[[nodiscard]] bool evaluateAnimationGraph(
    const AnimationGraph& graph,
    const std::vector<std::shared_ptr<const AnimationClip>>& clips,
    float timeSeconds,
    bool looping,
    const uvw::avatar::CanonicalRigBinding& rig,
    const AnimationLocalPose& bindPose,
    AnimationLocalPose& output);

/// Evaluates the graph's blended cumulative root displacement at unwrapped playback time.
[[nodiscard]] bool evaluateAnimationGraphRootMotion(
    const AnimationGraph& graph,
    const std::vector<std::shared_ptr<const AnimationClip>>& clips,
    float unwrappedTimeSeconds,
    bool looping,
    glm::vec3& output);

} // namespace uvw::runtime::avatar
