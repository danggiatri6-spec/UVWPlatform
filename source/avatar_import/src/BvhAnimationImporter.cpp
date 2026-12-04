#include "uvw/import/BvhAnimationImporter.hpp"

#include <algorithm>
#include <array>
#include <charconv>
#include <cmath>
#include <cctype>
#include <limits>
#include <map>
#include <sstream>
#include <string>
#include <unordered_map>
#include <utility>
#include <vector>

#include <glm/gtc/constants.hpp>
#include <glm/gtc/quaternion.hpp>
#include "uvw/import/CanonicalBoneMapper.hpp"

namespace uvw::import {
namespace {

enum class ChannelKind : std::uint8_t {
    XPosition, YPosition, ZPosition, XRotation, YRotation, ZRotation
};

struct BvhChannel {
    ChannelKind kind{};
};

struct BvhNode {
    std::string name;
    std::int32_t parentIndex = -1;
    glm::vec3 offset{0.0f};
    std::vector<std::string> channelNames;
    std::vector<BvhChannel> channels;
    bool hasPosition = false;
    bool hasRotation = false;
};

class TokenReader {
public:
    explicit TokenReader(std::string_view text) : _stream(std::string(text)) {}
    bool next(std::string& out) { return static_cast<bool>(_stream >> out); }
    bool number(float& out) {
        std::string token;
        if (!next(token)) return false;
        try {
            std::size_t used = 0;
            const float value = std::stof(token, &used);
            if (used != token.size() || !std::isfinite(value)) return false;
            out = value;
            return true;
        } catch (...) {
            return false;
        }
    }
    bool integer(std::size_t& out) {
        std::string token;
        if (!next(token)) return false;
        std::size_t used = 0;
        try {
            const unsigned long long value = std::stoull(token, &used);
            if (used != token.size() || value > std::numeric_limits<std::size_t>::max()) return false;
            out = static_cast<std::size_t>(value);
            return true;
        } catch (...) {
            return false;
        }
    }
private:
    std::istringstream _stream;
};

void addDiagnostic(BvhAnimationImportResult& out, DiagnosticSeverity severity,
                   std::string code, std::string message) {
    out.diagnostics.push_back({severity, std::move(code), std::move(message)});
}

bool expect(TokenReader& reader, std::string_view expected) {
    std::string token;
    return reader.next(token) && token == expected;
}

bool skipEndSite(TokenReader& reader) {
    if (!expect(reader, "{")) return false;
    int depth = 1;
    std::string token;
    while (depth > 0 && reader.next(token)) {
        if (token == "{") ++depth;
        else if (token == "}") --depth;
    }
    return depth == 0;
}

bool parseNode(TokenReader& reader, std::vector<BvhNode>& nodes, std::size_t depth,
               std::int32_t parentIndex, std::size_t& totalChannels, std::string& error) {
    if (depth > 256 || nodes.size() >= 4096) {
        error = "BVH hierarchy exceeds the supported depth or joint count.";
        return false;
    }

    std::string name;
    if (!reader.next(name) || !expect(reader, "{")) {
        error = "Expected a joint name followed by '{'.";
        return false;
    }

    const std::size_t nodeIndex = nodes.size();
    nodes.push_back(BvhNode{});
    nodes[nodeIndex].name = std::move(name);
    nodes[nodeIndex].parentIndex = parentIndex;

    bool sawOffset = false;
    bool closed = false;
    std::string token;
    while (reader.next(token)) {
        if (token == "}") {
            closed = true;
            break;
        }
        if (token == "OFFSET") {
            float x = 0, y = 0, z = 0;
            if (!reader.number(x) || !reader.number(y) || !reader.number(z)) {
                error = "Invalid OFFSET values in BVH hierarchy.";
                return false;
            }
            nodes[nodeIndex].offset = glm::vec3(x, y, z);
            sawOffset = true;
        } else if (token == "CHANNELS") {
            std::size_t count = 0;
            if (!reader.integer(count) || count > 9 || totalChannels > 65536 - count) {
                error = "Invalid or excessive BVH channel count.";
                return false;
            }
            totalChannels += count;
            for (std::size_t i = 0; i < count; ++i) {
                std::string channel;
                if (!reader.next(channel)) {
                    error = "Unexpected end of BVH while reading CHANNELS.";
                    return false;
                }
                ChannelKind kind{};
                if (channel == "Xposition") { kind = ChannelKind::XPosition; nodes[nodeIndex].hasPosition = true; }
                else if (channel == "Yposition") { kind = ChannelKind::YPosition; nodes[nodeIndex].hasPosition = true; }
                else if (channel == "Zposition") { kind = ChannelKind::ZPosition; nodes[nodeIndex].hasPosition = true; }
                else if (channel == "Xrotation") { kind = ChannelKind::XRotation; nodes[nodeIndex].hasRotation = true; }
                else if (channel == "Yrotation") { kind = ChannelKind::YRotation; nodes[nodeIndex].hasRotation = true; }
                else if (channel == "Zrotation") { kind = ChannelKind::ZRotation; nodes[nodeIndex].hasRotation = true; }
                else {
                    error = "Unsupported BVH channel: " + channel;
                    return false;
                }
                nodes[nodeIndex].channels.push_back({kind});
                nodes[nodeIndex].channelNames.push_back(channel);
            }
        } else if (token == "JOINT") {
            if (!parseNode(reader, nodes, depth + 1, static_cast<std::int32_t>(nodeIndex), totalChannels, error)) return false;
        } else if (token == "End") {
            if (!expect(reader, "Site") || !skipEndSite(reader)) {
                error = "Malformed BVH End Site block.";
                return false;
            }
        } else {
            error = "Unexpected token in BVH hierarchy: " + token;
            return false;
        }
    }
    if (!closed || !sawOffset) {
        error = "BVH joint is missing OFFSET or closing brace.";
        return false;
    }
    return true;
}

glm::quat axisRotation(ChannelKind kind, float degrees) {
    const float radians = glm::radians(degrees);
    switch (kind) {
    case ChannelKind::XRotation: return glm::angleAxis(radians, glm::vec3(1, 0, 0));
    case ChannelKind::YRotation: return glm::angleAxis(radians, glm::vec3(0, 1, 0));
    case ChannelKind::ZRotation: return glm::angleAxis(radians, glm::vec3(0, 0, 1));
    default: return glm::quat(1, 0, 0, 0);
    }
}

} // namespace

BvhAnimationImportResult BvhAnimationImporter::importFromText(
    std::string_view bvhText, const BvhImportOptions& options) const {
    BvhAnimationImportResult out;
    const auto validQuaternionMap = [](const auto& values) {
        for (const auto& [name, q] : values) {
            const float lengthSquared = glm::dot(q, q);
            if (CanonicalBoneMapper::normalize(name).empty() ||
                !std::isfinite(q.w) || !std::isfinite(q.x) ||
                !std::isfinite(q.y) || !std::isfinite(q.z) ||
                !std::isfinite(lengthSquared) || lengthSquared <= 1.0e-12f) return false;
        }
        return true;
    };
    if (!validQuaternionMap(options.sourceToCanonicalAxisCorrections)) {
        addDiagnostic(out, DiagnosticSeverity::Error, "BVH-AXIS-CORRECTION",
                      "Per-joint axis corrections must use non-empty names and finite non-zero quaternions.");
        return out;
    }
    if (!validQuaternionMap(options.restLocalRotations)) {
        addDiagnostic(out, DiagnosticSeverity::Error, "BVH-REST-ROTATION",
                      "Calibrated rest rotations must use non-empty names and finite non-zero quaternions.");
        return out;
    }

    if (bvhText.empty() || bvhText.size() > 256u * 1024u * 1024u || !std::isfinite(options.translationScaleToMeters) ||
        options.translationScaleToMeters <= 0.0f) {
        addDiagnostic(out, DiagnosticSeverity::Error, "BVH-INPUT",
                      "BVH text must be non-empty and translation scale must be finite and positive.");
        return out;
    }

    TokenReader reader(bvhText);
    if (!expect(reader, "HIERARCHY") || !expect(reader, "ROOT")) {
        addDiagnostic(out, DiagnosticSeverity::Error, "BVH-HIERARCHY",
                      "BVH must begin with HIERARCHY ROOT.");
        return out;
    }

    std::vector<BvhNode> nodes;
    std::size_t totalChannels = 0;
    std::string error;
    if (!parseNode(reader, nodes, 0, -1, totalChannels, error) || nodes.empty()) {
        addDiagnostic(out, DiagnosticSeverity::Error, "BVH-HIERARCHY", error.empty() ? "Invalid BVH hierarchy." : error);
        return out;
    }

    if (!expect(reader, "MOTION") || !expect(reader, "Frames:")) {
        addDiagnostic(out, DiagnosticSeverity::Error, "BVH-MOTION", "Expected MOTION and Frames: sections.");
        return out;
    }
    std::size_t frameCount = 0;
    if (!reader.integer(frameCount) || frameCount == 0 || frameCount > 1000000 ||
        !expect(reader, "Frame") || !expect(reader, "Time:")) {
        addDiagnostic(out, DiagnosticSeverity::Error, "BVH-FRAMES", "Invalid BVH frame count or Frame Time header.");
        return out;
    }
    float frameTime = 0.0f;
    if (!reader.number(frameTime) || frameTime <= 0.0f || totalChannels == 0) {
        addDiagnostic(out, DiagnosticSeverity::Error, "BVH-FRAME-TIME", "Frame time must be positive and the hierarchy must define channels.");
        return out;
    }
    if (totalChannels > 0 && (frameCount > std::numeric_limits<std::size_t>::max() / totalChannels ||
        frameCount * totalChannels > 50000000u)) {
        addDiagnostic(out, DiagnosticSeverity::Error, "BVH-SIZE", "BVH motion sample count overflows addressable memory.");
        return out;
    }

    out.frameCount = frameCount;
    out.frameTimeSeconds = frameTime;
    out.sourceSkeleton.reserve(nodes.size());
    for (const auto& node : nodes) {
        BvhSourceJoint sourceJoint;
        sourceJoint.name = node.name;
        sourceJoint.parentIndex = node.parentIndex;
        sourceJoint.offsetMeters = node.offset * options.translationScaleToMeters;
        sourceJoint.canonicalBoneId = CanonicalBoneMapper::map(node.name, options.boneMapping).boneId;
        const std::string normalizedName = CanonicalBoneMapper::normalize(node.name);
        if (const auto correction = options.sourceToCanonicalAxisCorrections.find(normalizedName);
            correction != options.sourceToCanonicalAxisCorrections.end()) {
            sourceJoint.sourceToCanonicalRotation = glm::normalize(correction->second);
            sourceJoint.hasExplicitAxisCorrection = true;
        }
        if (const auto rest = options.restLocalRotations.find(normalizedName);
            rest != options.restLocalRotations.end()) {
            sourceJoint.restLocalRotation = glm::normalize(rest->second);
            sourceJoint.hasExplicitRestRotation = true;
        }
        sourceJoint.channels = node.channelNames;
        out.sourceSkeleton.push_back(std::move(sourceJoint));
    }

    std::map<uvw::avatar::BoneID, std::size_t> trackByBone;
    std::vector<uvw::avatar::BoneID> nodeBoneIds(nodes.size(), uvw::avatar::kInvalidBoneID);
    std::vector<uvw::runtime::avatar::BoneTrack> tracks;
    std::unordered_map<uvw::avatar::BoneID, std::string> mappedNames;
    for (std::size_t i = 0; i < nodes.size(); ++i) {
        const auto bone = CanonicalBoneMapper::map(nodes[i].name, options.boneMapping).boneId;
        if (bone == uvw::avatar::kInvalidBoneID) {
            if (nodes[i].hasRotation || nodes[i].hasPosition) {
                addDiagnostic(out, DiagnosticSeverity::Warning, "BVH-UNMAPPED-BONE",
                              "No canonical BoneID mapping for BVH joint '" + nodes[i].name + "'; its channels are ignored.");
            }
            continue;
        }
        if (mappedNames.contains(bone)) {
            addDiagnostic(out, DiagnosticSeverity::Warning, "BVH-DUPLICATE-BONE",
                          "Multiple BVH joints map to canonical bone '" + std::string(
                              uvw::avatar::CanonicalBoneRegistry::findById(bone)->name) +
                              "'; duplicate joint '" + nodes[i].name + "' is ignored.");
            continue;
        }
        mappedNames.emplace(bone, nodes[i].name);
        nodeBoneIds[i] = bone;
        trackByBone.emplace(bone, tracks.size());
        uvw::runtime::avatar::BoneTrack track;
        track.targetBoneId = bone;
        tracks.push_back(std::move(track));
    }

    std::vector<glm::quat> nodeRestRotations(nodes.size(), glm::quat(1, 0, 0, 0));
    for (std::size_t i = 0; i < nodes.size(); ++i) {
        if (const auto rest = options.restLocalRotations.find(CanonicalBoneMapper::normalize(nodes[i].name));
            rest != options.restLocalRotations.end()) {
            nodeRestRotations[i] = glm::normalize(rest->second);
        }
    }

    for (std::size_t frame = 0; frame < frameCount; ++frame) {
        const float time = static_cast<float>(frame) * frameTime;
        for (std::size_t nodeIndex = 0; nodeIndex < nodes.size(); ++nodeIndex) {
            const auto& node = nodes[nodeIndex];
            glm::vec3 translation(0.0f);
            glm::quat rotation(1, 0, 0, 0);
            bool hasPosition = false;
            bool hasRotation = false;
            for (const auto& channel : node.channels) {
                float value = 0.0f;
                if (!reader.number(value)) {
                    addDiagnostic(out, DiagnosticSeverity::Error, "BVH-MOTION-DATA",
                                  "BVH motion data ended early or contains a non-finite sample.");
                    return out;
                }
                switch (channel.kind) {
                case ChannelKind::XPosition: translation.x = value * options.translationScaleToMeters; hasPosition = true; break;
                case ChannelKind::YPosition: translation.y = value * options.translationScaleToMeters; hasPosition = true; break;
                case ChannelKind::ZPosition: translation.z = value * options.translationScaleToMeters; hasPosition = true; break;
                case ChannelKind::XRotation:
                case ChannelKind::YRotation:
                case ChannelKind::ZRotation:
                    rotation = rotation * axisRotation(channel.kind, value);
                    hasRotation = true;
                    break;
                }
            }

            const auto bone = nodeBoneIds[nodeIndex];
            const auto trackIt = trackByBone.find(bone);
            if (trackIt == trackByBone.end()) continue;
            auto& track = tracks[trackIt->second];
            if (hasPosition) track.translations.push_back({time, translation});
            if (hasRotation) track.rotations.push_back({time, glm::normalize(nodeRestRotations[nodeIndex] * rotation)});
        }
    }

    std::string trailing;
    if (reader.next(trailing)) {
        addDiagnostic(out, DiagnosticSeverity::Warning, "BVH-TRAILING-DATA",
                      "Trailing tokens after declared BVH motion frames were ignored.");
    }

    uvw::runtime::avatar::AnimationClip clip;
    clip.clipId = "bvh_animation";
    clip.displayName = "BVH Animation";
    clip.durationSeconds = static_cast<float>(frameCount - 1) * frameTime;
    for (auto& track : tracks) {
        if (!track.translations.empty() || !track.rotations.empty()) clip.tracks.push_back(std::move(track));
    }
    if (clip.tracks.empty()) {
        addDiagnostic(out, DiagnosticSeverity::Error, "BVH-NO-CANONICAL-TRACKS",
                      "BVH contains no animation channels mapped to UVW canonical bones.");
        return out;
    }
    if (!uvw::runtime::avatar::validateAnimationClip(clip)) {
        addDiagnostic(out, DiagnosticSeverity::Error, "BVH-CLIP-INVALID",
                      "Decoded BVH animation failed UVW AnimationClip validation.");
        return out;
    }

    out.animations.push_back(std::move(clip));
    out.success = true;
    return out;
}

} // namespace uvw::import
