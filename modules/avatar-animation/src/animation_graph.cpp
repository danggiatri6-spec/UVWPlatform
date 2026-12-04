#include "uvw/avatar_animation/animation_graph.hpp"

#include <cmath>
#include <functional>
#include <unordered_map>
#include <unordered_set>
#include <utility>

namespace uvw::avatar_animation {
namespace {

[[nodiscard]] const AnimationGraphNode* find_node(
    const std::unordered_map<GraphNodeId, const AnimationGraphNode*>& nodes,
    GraphNodeId id) {
    const auto found = nodes.find(id);
    return found == nodes.end() ? nullptr : found->second;
}

} // namespace

bool validate_graph(const AnimationGraph& graph, std::size_t clip_count) {
    if (graph.nodes.empty()) {
        return false;
    }

    std::unordered_map<GraphNodeId, const AnimationGraphNode*> by_id;
    by_id.reserve(graph.nodes.size());
    std::size_t output_count = 0;

    for (const AnimationGraphNode& node : graph.nodes) {
        if (!by_id.emplace(node.id, &node).second) {
            return false;
        }
        if (node.kind == AnimationGraphNodeKind::Output) {
            ++output_count;
        }
        if (node.kind == AnimationGraphNodeKind::Clip && node.clip_index >= clip_count) {
            return false;
        }
        if (node.kind == AnimationGraphNodeKind::Blend &&
            (!std::isfinite(node.blend_weight) ||
             node.blend_weight < 0.0F || node.blend_weight > 1.0F)) {
            return false;
        }
    }

    const AnimationGraphNode* output = find_node(by_id, graph.output_node);
    if (output == nullptr || output->kind != AnimationGraphNodeKind::Output ||
        output_count != 1) {
        return false;
    }

    for (const AnimationGraphNode& node : graph.nodes) {
        if (node.kind == AnimationGraphNodeKind::Blend) {
            if (find_node(by_id, node.input_a) == nullptr ||
                find_node(by_id, node.input_b) == nullptr) {
                return false;
            }
        } else if (node.kind == AnimationGraphNodeKind::Output) {
            if (find_node(by_id, node.input_a) == nullptr) {
                return false;
            }
        }
    }

    // 0 = unseen, 1 = visiting, 2 = fully visited.
    std::unordered_map<GraphNodeId, unsigned char> marks;
    marks.reserve(graph.nodes.size());
    std::function<bool(GraphNodeId)> visit = [&](GraphNodeId id) {
        const unsigned char mark = marks[id];
        if (mark == 1) {
            return false;
        }
        if (mark == 2) {
            return true;
        }
        marks[id] = 1;
        const AnimationGraphNode* node = find_node(by_id, id);
        if (node == nullptr) {
            return false;
        }
        if (node->kind == AnimationGraphNodeKind::Blend) {
            if (!visit(node->input_a) || !visit(node->input_b)) {
                return false;
            }
        } else if (node->kind == AnimationGraphNodeKind::Output) {
            if (!visit(node->input_a)) {
                return false;
            }
        }
        marks[id] = 2;
        return true;
    };

    // Validate every node, including disconnected nodes, so malformed graph
    // fragments cannot remain latent and become active after later edits.
    for (const AnimationGraphNode& node : graph.nodes) {
        if (!visit(node.id)) {
            return false;
        }
    }
    return true;
}

bool evaluate_graph(
    const AnimationGraph& graph,
    const std::vector<AnimationClip>& clips,
    float time_seconds,
    const Pose& bind_pose,
    Pose& output,
    PlaybackMode mode) {
    if (!std::isfinite(time_seconds) || !validate_graph(graph, clips.size())) {
        return false;
    }

    std::unordered_map<GraphNodeId, const AnimationGraphNode*> by_id;
    by_id.reserve(graph.nodes.size());
    for (const AnimationGraphNode& node : graph.nodes) {
        by_id.emplace(node.id, &node);
    }

    std::unordered_map<GraphNodeId, Pose> cache;
    std::unordered_set<GraphNodeId> evaluating;
    std::function<bool(GraphNodeId, Pose&)> evaluate =
        [&](GraphNodeId id, Pose& result) -> bool {
            const auto cached = cache.find(id);
            if (cached != cache.end()) {
                result = cached->second;
                return true;
            }
            if (!evaluating.insert(id).second) {
                return false;
            }

            const AnimationGraphNode* node = find_node(by_id, id);
            if (node == nullptr) {
                evaluating.erase(id);
                return false;
            }

            Pose value;
            bool succeeded = false;
            switch (node->kind) {
            case AnimationGraphNodeKind::Clip:
                succeeded = node->clip_index < clips.size() &&
                    sample_clip(clips[node->clip_index], time_seconds,
                                bind_pose, value, mode);
                break;
            case AnimationGraphNodeKind::Blend: {
                Pose a;
                Pose b;
                succeeded = evaluate(node->input_a, a) &&
                    evaluate(node->input_b, b);
                if (succeeded) {
                    blend_poses(a, b, node->blend_weight, value);
                }
                break;
            }
            case AnimationGraphNodeKind::Output:
                succeeded = evaluate(node->input_a, value);
                break;
            }

            evaluating.erase(id);
            if (!succeeded) {
                return false;
            }
            cache.emplace(id, value);
            result = std::move(value);
            return true;
        };

    Pose candidate;
    if (!evaluate(graph.output_node, candidate)) {
        return false;
    }
    output = std::move(candidate);
    return true;
}

} // namespace uvw::avatar_animation
