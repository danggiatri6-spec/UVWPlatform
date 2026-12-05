#include "uvw/import/MhcloClothingImporter.hpp"

#include <algorithm>
#include <charconv>
#include <cmath>
#include <sstream>
#include <string_view>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <vector>

namespace uvw::import {

namespace {

enum class ParseSection { None, Vertices, DeleteVertices };

bool parseIndex(std::string_view token, std::uint32_t& value) {
    const auto result = std::from_chars(token.data(), token.data() + token.size(), value);
    return result.ec == std::errc{} && result.ptr == token.data() + token.size();
}

bool parseFloat(std::string_view token, float& value) {
    const auto result = std::from_chars(
        token.data(), token.data() + token.size(), value, std::chars_format::general);
    return result.ec == std::errc{} && result.ptr == token.data() + token.size() &&
        std::isfinite(value);
}

std::vector<std::string_view> splitWords(const std::string& line) {
    std::vector<std::string_view> words;
    std::size_t pos = 0;
    while (pos < line.size()) {
        while (pos < line.size() && (line[pos] == ' ' || line[pos] == '\t' ||
                                     line[pos] == '\r' || line[pos] == '\f')) ++pos;
        const std::size_t begin = pos;
        while (pos < line.size() && line[pos] != ' ' && line[pos] != '\t' &&
               line[pos] != '\r' && line[pos] != '\f') ++pos;
        if (pos > begin) words.emplace_back(line.data() + begin, pos - begin);
    }
    return words;
}

bool isZeroOffset(const glm::vec3& value) {
    return glm::dot(value, value) <= 1e-16f;
}

bool encodeSurfaceFrameOffset(
    const uvw::asset::MeshData& body,
    const std::uint32_t indices[3],
    const glm::vec3& sourceOffset,
    glm::vec3& encoded) {
    if (isZeroOffset(sourceOffset)) {
        encoded = glm::vec3{0.0f};
        return true;
    }
    const glm::vec3& p0 = body.positions[indices[0]];
    const glm::vec3& p1 = body.positions[indices[1]];
    const glm::vec3& p2 = body.positions[indices[2]];
    const glm::vec3 edge = p1 - p0;
    const glm::vec3 cross = glm::cross(edge, p2 - p0);
    const float edgeLength = glm::length(edge);
    const float crossLength = glm::length(cross);
    if (edgeLength <= 1e-8f || crossLength <= 1e-8f) return false;
    const glm::vec3 tangent = edge / edgeLength;
    const glm::vec3 normal = cross / crossLength;
    const glm::vec3 bitangent = glm::cross(normal, tangent);
    encoded = glm::vec3{
        glm::dot(sourceOffset, tangent),
        glm::dot(sourceOffset, bitangent),
        glm::dot(sourceOffset, normal),
    };
    return true;
}

} // namespace

bool MhcloClothingImporter::buildAppearanceEntry(
    std::string_view mhcloText,
    const uvw::asset::AvatarAsset& avatar,
    std::uint32_t clothingMeshIndex,
    std::uint32_t bodyMeshIndex,
    std::string itemId,
    uvw::asset::AppearanceEntry& outEntry,
    std::string* errorOut,
    uvw::asset::SkinningData* outClothingSkinning) {
    const auto fail = [&](std::string message) {
        if (errorOut) *errorOut = std::move(message);
        return false;
    };

    if (itemId.empty()) return fail("MHCLO import requires a non-empty UVW itemId.");
    if (clothingMeshIndex >= avatar.meshes.size() || bodyMeshIndex >= avatar.meshes.size() ||
        clothingMeshIndex == bodyMeshIndex) {
        return fail("MHCLO clothingMeshIndex/bodyMeshIndex is invalid.");
    }
    if (avatar.nativeManifest.topologyStandard.empty()) {
        return fail("MHCLO fitting requires a body AvatarAsset with a topologyStandard.");
    }

    const auto& clothingMesh = avatar.meshes[clothingMeshIndex];
    const auto& bodyMesh = avatar.meshes[bodyMeshIndex];
    if (clothingMesh.vertexCount() == 0 || bodyMesh.vertexCount() == 0 ||
        bodyMesh.indices.empty() || bodyMesh.indices.size() % 3u != 0u) {
        return fail("MHCLO fitting requires non-empty clothing vertices and a triangle body mesh.");
    }
    for (const std::uint32_t index : bodyMesh.indices) {
        if (index >= bodyMesh.vertexCount()) return fail("MHCLO body mesh contains an out-of-range triangle index.");
    }

    std::vector<uvw::asset::ClothingVertexFit> vertexFits;
    std::unordered_set<std::uint32_t> deletedVertices;
    ParseSection section = ParseSection::None;
    bool sawVertices = false;
    bool sawDeleteVertices = false;
    std::size_t lineNumber = 0;
    std::istringstream input{std::string(mhcloText)};
    std::string line;

    while (std::getline(input, line)) {
        ++lineNumber;
        const auto words = splitWords(line);
        if (words.empty()) {
            section = ParseSection::None;
            continue;
        }
        if (words[0] == "#") continue;

        // MPFB recognizes name even when it appears between vertex records.
        if (words[0] == "name") continue;
        if (section == ParseSection::Vertices &&
            (words[0] == "material" || words[0].starts_with("vertexboneweights"))) continue;

        if (section == ParseSection::None) {
            if (words[0] == "verts") {
                if (words.size() < 2) return fail("MHCLO line " + std::to_string(lineNumber) + ": 'verts' requires an argument.");
                section = ParseSection::Vertices;
                sawVertices = true;
                continue;
            }
            if (words[0] == "delete_verts") {
                section = ParseSection::DeleteVertices;
                sawDeleteVertices = true;
                continue;
            }
            continue;
        }

        if (section == ParseSection::Vertices) {
            std::uint32_t first = 0;
            if (!parseIndex(words[0], first)) {
                // MHCLO section terminators are consumed and discarded.
                section = ParseSection::None;
                continue;
            }
            uvw::asset::ClothingVertexFit fit;
            if (words.size() == 1) {
                if (first >= bodyMesh.vertexCount()) {
                    return fail("MHCLO line " + std::to_string(lineNumber) + ": exact body vertex index is out of range.");
                }
                fit.bodyVertexIndices[0] = first;
                fit.bodyVertexIndices[1] = first;
                fit.bodyVertexIndices[2] = first;
                fit.weights[0] = 1.0f;
                fit.weights[1] = 0.0f;
                fit.weights[2] = 0.0f;
            } else {
                if (words.size() < 9) {
                    return fail("MHCLO line " + std::to_string(lineNumber) + ": weighted vertex mapping requires 9 fields.");
                }
                for (std::size_t i = 0; i < 3; ++i) {
                    if (!parseIndex(words[i], fit.bodyVertexIndices[i]) ||
                        fit.bodyVertexIndices[i] >= bodyMesh.vertexCount()) {
                        return fail("MHCLO line " + std::to_string(lineNumber) + ": invalid body vertex reference.");
                    }
                }
                float weightSum = 0.0f;
                for (std::size_t i = 0; i < 3; ++i) {
                    if (!parseFloat(words[3 + i], fit.weights[i]) || fit.weights[i] < 0.0f) {
                        return fail("MHCLO line " + std::to_string(lineNumber) + ": invalid barycentric weight.");
                    }
                    weightSum += fit.weights[i];
                }
                if (std::abs(weightSum - 1.0f) > 1e-3f) {
                    return fail("MHCLO line " + std::to_string(lineNumber) + ": barycentric weights must sum to 1.");
                }

                // MHCLO offsets use MakeHuman's Y-up coordinates, matching the GLB body mesh basis.
                glm::vec3 rawOffset;
                if (!parseFloat(words[6], rawOffset.x) ||
                    !parseFloat(words[7], rawOffset.y) ||
                    !parseFloat(words[8], rawOffset.z)) {
                    return fail("MHCLO line " + std::to_string(lineNumber) + ": invalid offset vector.");
                }
                if (!isZeroOffset(rawOffset)) {
                    if (!encodeSurfaceFrameOffset(bodyMesh, fit.bodyVertexIndices, rawOffset, fit.surfaceFrameOffset)) {
                        return fail("MHCLO line " + std::to_string(lineNumber) + ": cannot encode offset on a degenerate body triangle.");
                    }
                    fit.hasSurfaceFrameOffset = true;
                }
            }
            vertexFits.push_back(fit);
            continue;
        }

        if (section == ParseSection::DeleteVertices) {
            std::size_t i = 0;
            while (i < words.size()) {
                std::uint32_t first = 0;
                if (!parseIndex(words[i], first)) {
                    if (i == 0) {
                        section = ParseSection::None;
                        break;
                    }
                    return fail("MHCLO line " + std::to_string(lineNumber) + ": malformed delete_verts list.");
                }
                ++i;
                std::uint32_t last = first;
                if (i < words.size() && words[i] == "-") {
                    if (i + 1 >= words.size() || !parseIndex(words[i + 1], last) || last < first) {
                        return fail("MHCLO line " + std::to_string(lineNumber) + ": malformed delete_verts range.");
                    }
                    i += 2;
                }
                if (last >= bodyMesh.vertexCount()) {
                    return fail("MHCLO line " + std::to_string(lineNumber) + ": delete_verts index is out of range.");
                }
                for (std::uint64_t v = first; v <= last; ++v) {
                    deletedVertices.insert(static_cast<std::uint32_t>(v));
                }
            }
        }
    }

    if (!sawVertices) return fail("MHCLO file has no 'verts' mapping section.");
    if (vertexFits.size() != clothingMesh.vertexCount()) {
        return fail("MHCLO vertex mapping count does not match the imported clothing mesh vertex count.");
    }

    uvw::asset::AppearanceEntry entry;
    entry.itemId = std::move(itemId);
    entry.slot = uvw::asset::AppearanceSlot::Clothing;
    entry.visible = true;
    entry.meshIndices.push_back(clothingMeshIndex);

    uvw::asset::ClothingFitBinding fit;
    fit.clothingMeshIndex = clothingMeshIndex;
    fit.bodyMeshIndex = bodyMeshIndex;
    fit.vertexFits = std::move(vertexFits);
    fit.targetTopologyId = avatar.nativeManifest.topologyStandard;
    fit.targetVertexCount = static_cast<std::uint32_t>(bodyMesh.vertexCount());
    fit.targetIndexCount = static_cast<std::uint32_t>(bodyMesh.indices.size());
    fit.targetTopologyFingerprint = bodyMesh.topologyFingerprint();
    entry.clothingFits.push_back(std::move(fit));

    if (outClothingSkinning) {
        *outClothingSkinning = {};
        const uvw::asset::SkinningData* bodySkinning = nullptr;
        for (const auto& candidate : avatar.skinning) {
            if (candidate.meshIndex != bodyMeshIndex) continue;
            if (bodySkinning) return fail("MHCLO body mesh has ambiguous duplicate SkinningData bindings.");
            bodySkinning = &candidate;
        }
        if (bodySkinning) {
            if (bodySkinning->vertexCount() != bodyMesh.vertexCount()) {
                return fail("MHCLO body SkinningData vertex count does not match the body mesh.");
            }
            uvw::asset::SkinningData clothingSkinning;
            clothingSkinning.meshIndex = clothingMeshIndex;
            clothingSkinning.inverseBindMatrices = bodySkinning->inverseBindMatrices;
            for (const auto& vertexFit : entry.clothingFits.front().vertexFits) {
                std::unordered_map<uvw::avatar::JointIndex, float> accumulated;
                for (std::size_t corner = 0; corner < 3; ++corner) {
                    const float barycentric = vertexFit.weights[corner];
                    if (barycentric <= 1e-8f) continue;
                    const auto influences = bodySkinning->vertexInfluences(vertexFit.bodyVertexIndices[corner]);
                    if (influences.empty()) return fail("MHCLO body vertex has no skinning influences.");
                    for (const auto& influence : influences) {
                        if (influence.jointIndex < 0 || !std::isfinite(influence.weight) || influence.weight < 0.0f) {
                            return fail("MHCLO body SkinningData contains an invalid influence.");
                        }
                        accumulated[influence.jointIndex] += barycentric * influence.weight;
                    }
                }
                float totalWeight = 0.0f;
                for (const auto& [joint, weight] : accumulated) {
                    (void)joint;
                    if (std::isfinite(weight) && weight > 1e-8f) totalWeight += weight;
                }
                if (!std::isfinite(totalWeight) || totalWeight <= 1e-8f) {
                    return fail("MHCLO skinning interpolation produced an empty influence set.");
                }
                std::vector<uvw::asset::SkinInfluence> interpolated;
                interpolated.reserve(accumulated.size());
                for (const auto& [joint, weight] : accumulated) {
                    if (weight > 1e-8f) interpolated.push_back({joint, weight / totalWeight});
                }
                std::sort(interpolated.begin(), interpolated.end(),
                    [](const auto& lhs, const auto& rhs) { return lhs.jointIndex < rhs.jointIndex; });
                clothingSkinning.addVertexInfluences(
                    std::span<const uvw::asset::SkinInfluence>(interpolated.data(), interpolated.size()));
            }
            *outClothingSkinning = std::move(clothingSkinning);
        }
    }

    if (sawDeleteVertices && !deletedVertices.empty()) {
        std::vector<std::uint8_t> hidden(bodyMesh.vertexCount(), 0u);
        for (const auto vertex : deletedVertices) hidden[vertex] = 1u;

        std::size_t triangle = 0;
        while (triangle < bodyMesh.indices.size() / 3u) {
            const auto isHidden = [&](std::size_t tri) {
                const std::size_t offset = tri * 3u;
                return hidden[bodyMesh.indices[offset]] != 0u &&
                    hidden[bodyMesh.indices[offset + 1u]] != 0u &&
                    hidden[bodyMesh.indices[offset + 2u]] != 0u;
            };
            if (!isHidden(triangle)) {
                ++triangle;
                continue;
            }
            const std::size_t firstTriangle = triangle;
            while (triangle < bodyMesh.indices.size() / 3u && isHidden(triangle)) ++triangle;

            uvw::asset::HiddenFaceGroup group;
            group.targetMeshIndex = bodyMeshIndex;
            group.firstIndex = static_cast<std::uint32_t>(firstTriangle * 3u);
            group.indexCount = static_cast<std::uint32_t>((triangle - firstTriangle) * 3u);
            group.maskTag = entry.itemId + ":delete_verts";
            group.targetTopologyId = avatar.nativeManifest.topologyStandard;
            group.targetVertexCount = static_cast<std::uint32_t>(bodyMesh.vertexCount());
            group.targetIndexCount = static_cast<std::uint32_t>(bodyMesh.indices.size());
            group.targetTopologyFingerprint = bodyMesh.topologyFingerprint();
            entry.hiddenFaceGroups.push_back(std::move(group));
        }
    }

    outEntry = std::move(entry);
    if (errorOut) errorOut->clear();
    return true;
}

} // namespace uvw::import
