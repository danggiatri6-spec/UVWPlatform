#include "uvw/runtime/avatar/AnimationGraph.hpp"

#include <cmath>
#include <functional>
#include <unordered_map>
#include <unordered_set>
#include <utility>

namespace uvw::runtime::avatar {
namespace {

const AnimationGraphNode* findNode(
    const std::unordered_map<AnimationGraphNodeId, const AnimationGraphNode*>& nodes,
    AnimationGraphNodeId id) {
    const auto found = nodes.find(id);
    return found == nodes.end() ? nullptr : found->second;
}

} // namespace

bool validateAnimationGraph(
    const AnimationGraph& graph,
    const std::vector<std::shared_ptr<const AnimationClip>>& clips) {
    if (graph.nodes.empty()) {
        return false;
    }

    std::unordered_map<AnimationGraphNodeId, const AnimationGraphNode*> byId;
    byId.reserve(graph.nodes.size());
    std::size_t outputCount = 0;

    for (const AnimationGraphNode& node : graph.nodes) {
        if (!byId.emplace(node.id, &node).second) {
            return false;
        }

        switch (node.kind) {
        case AnimationGraphNodeKind::Clip:
            if (node.clipIndex >= clips.size() || !clips[node.clipIndex] ||
                !validateAnimationClip(*clips[node.clipIndex])) {
                return false;
            }
            break;
        case AnimationGraphNodeKind::Blend:
            if (!std::isfinite(node.blendWeight) ||
                node.blendWeight < 0.0f || node.blendWeight > 1.0f) {
                return false;
            }
            break;
        case AnimationGraphNodeKind::Output:
            ++outputCount;
            break;
        default:
            return false;
        }
    }

    const AnimationGraphNode* output = findNode(byId, graph.outputNode);
    if (output == nullptr || output->kind != AnimationGraphNodeKind::Output ||
        outputCount != 1) {
        return false;
    }

    for (const AnimationGraphNode& node : graph.nodes) {
        if (node.kind == AnimationGraphNodeKind::Blend) {
            if (findNode(byId, node.inputA) == nullptr ||
                findNode(byId, node.inputB) == nullptr) {
                return false;
            }
        } else if (node.kind == AnimationGraphNodeKind::Output &&
                   findNode(byId, node.inputA) == nullptr) {
            return false;
        }
    }

    // Validate every node, including disconnected nodes, to reject latent cycles.
    // 0 = unseen, 1 = visiting, 2 = complete.
    std::unordered_map<AnimationGraphNodeId, unsigned char> marks;
    marks.reserve(graph.nodes.size());
    std::function<bool(AnimationGraphNodeId)> visit = [&](AnimationGraphNodeId id) {
        const unsigned char mark = marks[id];
        if (mark == 1) return false;
        if (mark == 2) return true;

        marks[id] = 1;
        const AnimationGraphNode* node = findNode(byId, id);
        if (node == nullptr) return false;

        if (node->kind == AnimationGraphNodeKind::Blend) {
            if (!visit(node->inputA) || !visit(node->inputB)) return false;
        } else if (node->kind == AnimationGraphNodeKind::Output) {
            if (!visit(node->inputA)) return false;
        }

        marks[id] = 2;
        return true;
    };

    for (const AnimationGraphNode& node : graph.nodes) {
        if (!visit(node.id)) return false;
    }
    return true;
}

bool evaluateAnimationGraph(
    const AnimationGraph& graph,
    const std::vector<std::shared_ptr<const AnimationClip>>& clips,
    float timeSeconds,
    bool looping,
    const uvw::avatar::CanonicalRigBinding& rig,
    const AnimationLocalPose& bindPose,
    AnimationLocalPose& output) {
    if (!std::isfinite(timeSeconds) ||
        !validateAnimationGraph(graph, clips)) {
        return false;
    }

    std::unordered_map<AnimationGraphNodeId, const AnimationGraphNode*> byId;
    byId.reserve(graph.nodes.size());
    for (const AnimationGraphNode& node : graph.nodes) {
        byId.emplace(node.id, &node);
    }

    std::unordered_map<AnimationGraphNodeId, AnimationLocalPose> cache;
    std::unordered_set<AnimationGraphNodeId> evaluating;
    std::function<bool(AnimationGraphNodeId, AnimationLocalPose&)> evaluate =
        [&](AnimationGraphNodeId id, AnimationLocalPose& result) -> bool {
            const auto cached = cache.find(id);
            if (cached != cache.end()) {
                result = cached->second;
                return true;
            }
            if (!evaluating.insert(id).second) {
                return false;
            }

            const AnimationGraphNode* node = findNode(byId, id);
            if (node == nullptr) {
                evaluating.erase(id);
                return false;
            }

            AnimationLocalPose value;
            bool succeeded = false;
            switch (node->kind) {
            case AnimationGraphNodeKind::Clip: {
                const AnimationClip& clip = *clips[node->clipIndex];
                value = bindPose;
                const float sampleTime = clip.wrapTime(timeSeconds, looping);
                for (const BoneTrack& track : clip.tracks) {
                    const uvw::avatar::JointIndex joint =
                        rig.findJoint(track.targetBoneId);
                    if (joint == uvw::avatar::kInvalidJointIndex) {
                        continue; // Source bone is optional on this target rig.
                    }
                    if (joint < 0 || static_cast<std::size_t>(joint) >= value.size()) {
                        evaluating.erase(id);
                        return false;
                    }
                    AnimationClip::sampleTrack(
                        track, sampleTime, clip.durationSeconds, false,
                        value[static_cast<std::size_t>(joint)]);
                }
                succeeded = true;
                break;
            }
            case AnimationGraphNodeKind::Blend: {
                AnimationLocalPose a;
                AnimationLocalPose b;
                succeeded = evaluate(node->inputA, a) &&
                            evaluate(node->inputB, b);
                if (succeeded && a.size() == b.size()) {
                    value.resize(a.size());
                    for (std::size_t i = 0; i < value.size(); ++i) {
                        value[i] = uvw::avatar::Transform::blend(
                            a[i], b[i], node->blendWeight);
                    }
                } else if (succeeded) {
                    succeeded = false;
                }
                break;
            }
            case AnimationGraphNodeKind::Output:
                succeeded = evaluate(node->inputA, value);
                break;
            default:
                succeeded = false;
                break;
            }

            evaluating.erase(id);
            if (!succeeded) return false;
            cache.emplace(id, value);
            result = std::move(value);
            return true;
        };

    AnimationLocalPose candidate;
    if (!evaluate(graph.outputNode, candidate)) {
        return false;
    }
    output = std::move(candidate);
    return true;
}


bool evaluateAnimationGraphRootMotion(
    const AnimationGraph& graph,
    const std::vector<std::shared_ptr<const AnimationClip>>& clips,
    float unwrappedTimeSeconds,
    bool looping,
    glm::vec3& output) {
    if (!std::isfinite(unwrappedTimeSeconds) || !validateAnimationGraph(graph, clips)) return false;

    std::unordered_map<AnimationGraphNodeId, const AnimationGraphNode*> byId;
    byId.reserve(graph.nodes.size());
    for (const auto& node : graph.nodes) byId.emplace(node.id, &node);

    std::unordered_map<AnimationGraphNodeId, glm::vec3> cache;
    std::unordered_set<AnimationGraphNodeId> evaluating;
    std::function<bool(AnimationGraphNodeId, glm::vec3&)> evaluate =
        [&](AnimationGraphNodeId id, glm::vec3& value) -> bool {
            if (const auto found = cache.find(id); found != cache.end()) {
                value = found->second;
                return true;
            }
            if (!evaluating.insert(id).second) return false;
            const auto found = byId.find(id);
            if (found == byId.end()) { evaluating.erase(id); return false; }
            const auto& node = *found->second;
            bool success = false;
            switch (node.kind) {
            case AnimationGraphNodeKind::Clip:
                value = AnimationClip::sampleRootMotionTranslation(
                    *clips[node.clipIndex], unwrappedTimeSeconds, looping);
                success = true;
                break;
            case AnimationGraphNodeKind::Blend: {
                glm::vec3 a(0.0f), b(0.0f);
                success = evaluate(node.inputA, a) && evaluate(node.inputB, b);
                if (success) value = glm::mix(a, b, node.blendWeight);
                break;
            }
            case AnimationGraphNodeKind::Output:
                success = evaluate(node.inputA, value);
                break;
            default:
                success = false;
                break;
            }
            evaluating.erase(id);
            if (!success) return false;
            cache.emplace(id, value);
            return true;
        };

    glm::vec3 candidate(0.0f);
    if (!evaluate(graph.outputNode, candidate) ||
        !std::isfinite(candidate.x) || !std::isfinite(candidate.y) || !std::isfinite(candidate.z)) return false;
    output = candidate;
    return true;
}

} // namespace uvw::runtime::avatar
