#include "uvw/import/MhcloClothingImporter.hpp"

#include <algorithm>
#include <array>
#include <functional>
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

using SourceTriangleKey = std::array<std::uint32_t, 3>;

struct SourceTriangleKeyHash {
    std::size_t operator()(const SourceTriangleKey& key) const noexcept {
        std::size_t seed = 0;
        for (const std::uint32_t value : key) {
            seed ^= std::hash<std::uint32_t>{}(value) + 0x9e3779b9u + (seed << 6u) + (seed >> 2u);
        }
        return seed;
    }
};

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
    const auto& clothingMesh = avatar.meshes[clothingMeshIndex];
    const auto& bodyMesh = avatar.meshes[bodyMeshIndex];
    if (avatar.nativeManifest.topologyStandard.empty() && bodyMesh.sourceTopologyId.empty()) {
        return fail("MHCLO fitting requires an explicit body source topology ID or UVW native topology standard.");
    }
    if (clothingMesh.vertexCount() == 0 || bodyMesh.vertexCount() == 0 ||
        bodyMesh.indices.empty() || bodyMesh.indices.size() % 3u != 0u) {
        return fail("MHCLO fitting requires non-empty clothing vertices and a triangle body mesh.");
    }
    for (const std::uint32_t index : bodyMesh.indices) {
        if (index >= bodyMesh.vertexCount()) return fail("MHCLO body mesh contains an out-of-range triangle index.");
    }

    const bool hasSourceMap = !bodyMesh.sourceVertexIndices.empty();
    if (!bodyMesh.sourceTopologyId.empty() && !hasSourceMap) {
        return fail("MHCLO body mesh declares a source topology but has no _UVW_SOURCE_VERTEX_ID correspondence.");
    }
    if (hasSourceMap && (bodyMesh.sourceTopologyId.empty() || bodyMesh.sourceTopologyVersion.empty() ||
                         bodyMesh.sourceVertexCount == 0)) {
        return fail("MHCLO source correspondence requires sourceTopologyId, sourceTopologyVersion, and exact sourceVertexCount metadata.");
    }
    if (hasSourceMap && bodyMesh.sourceVertexIndices.size() != bodyMesh.vertexCount()) {
        return fail("MHCLO body mesh sourceVertexIndices size does not match body vertex count.");
    }

    std::unordered_map<std::uint32_t, std::vector<std::uint32_t>> sourceToBodyVertices;
    std::uint32_t maxSourceVertexId = 0;
    if (hasSourceMap) {
        sourceToBodyVertices.reserve(bodyMesh.vertexCount());
        for (std::uint32_t bv = 0; bv < bodyMesh.vertexCount(); ++bv) {
            const std::uint32_t sv = bodyMesh.sourceVertexIndices[bv];
            if (bodyMesh.sourceVertexCount != 0 && sv >= bodyMesh.sourceVertexCount) {
                return fail("MHCLO body mesh sourceVertexIndices contains an out-of-range source index.");
            }
            auto& renderVertices = sourceToBodyVertices[sv];
            if (!renderVertices.empty()) {
                const glm::vec3& referencePosition = bodyMesh.positions[renderVertices.front()];
                const glm::vec3& duplicatePosition = bodyMesh.positions[bv];
                const glm::vec3 difference = duplicatePosition - referencePosition;
                if (!std::isfinite(referencePosition.x) || !std::isfinite(referencePosition.y) ||
                    !std::isfinite(referencePosition.z) || !std::isfinite(duplicatePosition.x) ||
                    !std::isfinite(duplicatePosition.y) || !std::isfinite(duplicatePosition.z) ||
                    glm::dot(difference, difference) > 1e-12f) {
                    return fail("MHCLO body source vertex ID " + std::to_string(sv) +
                                " maps to render vertices with inconsistent positions.");
                }
            }
            renderVertices.push_back(bv);
            maxSourceVertexId = std::max(maxSourceVertexId, sv);
        }
    }

    // Index source-topology triangles once. The former per-clothing-vertex scan of
    // every body triangle was O(clothingVertices * bodyTriangles), which became
    // expensive for production MPFB2 meshes and multiple garment layers.
    std::unordered_map<SourceTriangleKey, std::array<std::uint32_t, 3>, SourceTriangleKeyHash>
        bodyTriangleBySourceKey;
    std::unordered_set<SourceTriangleKey, SourceTriangleKeyHash> ambiguousSourceTriangles;
    if (hasSourceMap) {
        bodyTriangleBySourceKey.reserve(bodyMesh.indices.size() / 3u);
        for (std::size_t t = 0; t + 2 < bodyMesh.indices.size(); t += 3) {
            const std::array<std::uint32_t, 3> triangle{
                bodyMesh.indices[t], bodyMesh.indices[t + 1], bodyMesh.indices[t + 2]};
            SourceTriangleKey key{
                bodyMesh.sourceVertexIndices[triangle[0]],
                bodyMesh.sourceVertexIndices[triangle[1]],
                bodyMesh.sourceVertexIndices[triangle[2]]};
            std::sort(key.begin(), key.end());
            if (!bodyTriangleBySourceKey.emplace(key, triangle).second) {
                ambiguousSourceTriangles.insert(key);
            }
        }
    }

    const auto resolveSourceVertex = [&](std::uint32_t srcIdx, std::uint32_t& outBodyIdx) -> bool {
        if (!hasSourceMap) {
            if (srcIdx >= bodyMesh.vertexCount()) return false;
            outBodyIdx = srcIdx;
            return true;
        }
        const auto it = sourceToBodyVertices.find(srcIdx);
        if (it == sourceToBodyVertices.end() || it->second.empty()) return false;
        outBodyIdx = it->second.front();
        return true;
    };

    const auto resolveSourceTriangle = [&](
        const std::array<std::uint32_t, 3>& srcIdx,
        std::uint32_t outBodyIdx[3]) -> bool {
        if (!hasSourceMap) {
            for (std::size_t k = 0; k < 3; ++k) {
                if (srcIdx[k] >= bodyMesh.vertexCount()) return false;
                outBodyIdx[k] = srcIdx[k];
            }
            return true;
        }
        SourceTriangleKey key = srcIdx;
        std::sort(key.begin(), key.end());
        if (ambiguousSourceTriangles.contains(key)) return false;
        const auto triangleIt = bodyTriangleBySourceKey.find(key);
        if (triangleIt == bodyTriangleBySourceKey.end()) return false;

        const auto& triangle = triangleIt->second;
        const std::uint32_t source[3] = {
            bodyMesh.sourceVertexIndices[triangle[0]],
            bodyMesh.sourceVertexIndices[triangle[1]],
            bodyMesh.sourceVertexIndices[triangle[2]]};
        // Preserve the MHCLO source order while resolving UV/normal seam duplicates
        // to the one authoritative body triangle found by the precomputed index.
        for (int a = 0; a < 3; ++a) {
            for (int b = 0; b < 3; ++b) {
                if (b == a) continue;
                const int c = 3 - a - b;
                if (c == a || c == b) continue;
                if (source[a] == srcIdx[0] && source[b] == srcIdx[1] &&
                    source[c] == srcIdx[2]) {
                    outBodyIdx[0] = triangle[a];
                    outBodyIdx[1] = triangle[b];
                    outBodyIdx[2] = triangle[c];
                    return true;
                }
            }
        }
        return false;
    };

    struct PendingScaleReference { std::uint32_t v0=0; std::uint32_t v1=0; float distance=0.0f; bool present=false; };
    std::array<PendingScaleReference, 3> pendingScaleReferences{};
    std::string declaredBasemesh;
    std::vector<uvw::asset::ClothingVertexFit> sourceVertexFits;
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
        if (section == ParseSection::None && (words[0] == "x_scale" || words[0] == "y_scale" || words[0] == "z_scale")) {
            if (words.size() != 4) return fail("MHCLO scale reference requires two vertex indices and a distance.");
            const std::size_t axis = words[0] == "x_scale" ? 0u : (words[0] == "y_scale" ? 1u : 2u);
            auto& scale = pendingScaleReferences[axis];
            if (scale.present || !parseIndex(words[1], scale.v0) || !parseIndex(words[2], scale.v1) || !parseFloat(words[3], scale.distance) || scale.distance <= 1.0e-8f || scale.v0 == scale.v1) return fail("Invalid or duplicate MHCLO axis scale reference.");
            scale.present = true;
            continue;
        }
        if (section == ParseSection::None && words[0] == "basemesh" && words.size() >= 2) {
            declaredBasemesh = words[1];
            const std::string& bodyTopo = !bodyMesh.sourceTopologyId.empty()
                ? bodyMesh.sourceTopologyId
                : avatar.nativeManifest.topologyStandard;
            if (!bodyTopo.empty() && bodyTopo != declaredBasemesh) {
                return fail("MHCLO basemesh '" + declaredBasemesh +
                            "' mismatches body topology '" + bodyTopo + "'.");
            }
            continue;
        }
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
                if (!resolveSourceVertex(first, fit.bodyVertexIndices[0])) {
                    return fail("MHCLO line " + std::to_string(lineNumber) + ": exact body vertex index is out of range or unmapped.");
                }
                fit.bodyVertexIndices[1] = fit.bodyVertexIndices[0];
                fit.bodyVertexIndices[2] = fit.bodyVertexIndices[0];
                fit.weights[0] = 1.0f;
                fit.weights[1] = 0.0f;
                fit.weights[2] = 0.0f;
            } else {
                if (words.size() < 9) {
                    return fail("MHCLO line " + std::to_string(lineNumber) + ": weighted vertex mapping requires 9 fields.");
                }
                std::array<std::uint32_t, 3> srcIndices{};
                for (std::size_t i = 0; i < 3; ++i) {
                    if (!parseIndex(words[i], srcIndices[i])) {
                        return fail("MHCLO line " + std::to_string(lineNumber) + ": invalid body vertex reference.");
                    }
                }
                if (!resolveSourceTriangle(srcIndices, fit.bodyVertexIndices)) {
                    return fail("MHCLO line " + std::to_string(lineNumber) + ": body vertex reference is out of range or unmapped in split topology.");
                }
                float weightSum = 0.0f;
                for (std::size_t i = 0; i < 3; ++i) {
                    if (!parseFloat(words[3 + i], fit.weights[i]) ||
                        !std::isfinite(fit.weights[i])) {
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
                fit.mhcloSourceOffset = rawOffset;
                fit.hasMhcloSourceOffset = !isZeroOffset(rawOffset);
                if (!isZeroOffset(rawOffset)) {
                    if (!encodeSurfaceFrameOffset(bodyMesh, fit.bodyVertexIndices, rawOffset, fit.surfaceFrameOffset)) {
                        return fail("MHCLO line " + std::to_string(lineNumber) + ": cannot encode offset on a degenerate body triangle.");
                    }
                    fit.hasSurfaceFrameOffset = true;
                }
            }
            sourceVertexFits.push_back(fit);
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
                if ((!hasSourceMap && last >= bodyMesh.vertexCount()) ||
                    (hasSourceMap && last > maxSourceVertexId)) {
                    return fail("MHCLO line " + std::to_string(lineNumber) + ": delete_verts index is out of range.");
                }
                for (std::uint64_t v = first; v <= last; ++v) {
                    if (!hasSourceMap) {
                        deletedVertices.insert(static_cast<std::uint32_t>(v));
                    } else if (const auto it = sourceToBodyVertices.find(static_cast<std::uint32_t>(v));
                               it != sourceToBodyVertices.end()) {
                        for (const std::uint32_t bv : it->second) {
                            deletedVertices.insert(bv);
                        }
                    }
                }
            }
        }
    }

    if (!sawVertices) return fail("MHCLO file has no 'verts' mapping section.");
    if (hasSourceMap && declaredBasemesh.empty()) {
        return fail("MHCLO source-indexed fitting requires an explicit basemesh declaration.");
    }
    std::vector<uvw::asset::ClothingVertexFit> vertexFits;
    if (!clothingMesh.sourceVertexIndices.empty()) {
        if (clothingMesh.sourceVertexIndices.size() != clothingMesh.vertexCount()) {
            return fail("MHCLO clothing sourceVertexIndices size does not match clothing vertex count.");
        }
        if (clothingMesh.sourceVertexCount == 0 ||
            sourceVertexFits.size() != clothingMesh.sourceVertexCount) {
            return fail("MHCLO source mapping record count does not match the companion mesh's exact sourceVertexCount.");
        }
        vertexFits.reserve(clothingMesh.vertexCount());
        for (const std::uint32_t sourceId : clothingMesh.sourceVertexIndices) {
            if (sourceId >= sourceVertexFits.size()) {
                return fail("MHCLO clothing sourceVertexIndices references a missing source mapping record.");
            }
            vertexFits.push_back(sourceVertexFits[sourceId]);
        }
    } else {
        if (sourceVertexFits.size() != clothingMesh.vertexCount()) {
            return fail("MHCLO mapping records do not match clothing vertex count and no source vertex correspondence is available.");
        }
        vertexFits = std::move(sourceVertexFits);
    }

    uvw::asset::AppearanceEntry entry;
    entry.itemId = std::move(itemId);
    entry.slot = uvw::asset::AppearanceSlot::Clothing;
    entry.visible = true;
    entry.meshIndices.push_back(clothingMeshIndex);

    const bool anyScaleReference = std::any_of(pendingScaleReferences.begin(), pendingScaleReferences.end(), [](const auto& v) { return v.present; });
    const bool allScaleReferences = std::all_of(pendingScaleReferences.begin(), pendingScaleReferences.end(), [](const auto& v) { return v.present; });
    if (anyScaleReference != allScaleReferences) return fail("MHCLO scaling requires x_scale, y_scale, and z_scale together.");
    uvw::asset::ClothingFitBinding fit;
    fit.clothingMeshIndex = clothingMeshIndex;
    fit.bodyMeshIndex = bodyMeshIndex;
    fit.vertexFits = std::move(vertexFits);
    if (allScaleReferences) {
        for (std::size_t axis = 0; axis < 3; ++axis) {
            const auto& source = pendingScaleReferences[axis];
            auto& target = fit.mhcloScaleReferences[axis];
            if (!resolveSourceVertex(source.v0, target.bodyVertexIndices[0]) || !resolveSourceVertex(source.v1, target.bodyVertexIndices[1])) return fail("MHCLO scale reference points to an unmapped body vertex.");
            target.referenceDistance = source.distance;
            // The MHCLO file offsets and UVW body positions are both MakeHuman Y-up.
            // MPFB2 converts both through Blender's Z-up basis internally; in this
            // importer-facing basis the scale components therefore remain X/Y/Z.
            target.coordinateAxis = static_cast<std::uint8_t>(axis);
        }
        fit.hasMhcloScaleReferences = true;
    }
    if (!bodyMesh.sourceTopologyId.empty()) {
        fit.targetSourceTopologyId = bodyMesh.sourceTopologyId;
        fit.targetSourceTopologyVersion = bodyMesh.sourceTopologyVersion;
    } else {
        fit.targetTopologyId = avatar.nativeManifest.topologyStandard;
    }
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
            const auto& bodyOffsets = bodySkinning->vertexInfluenceOffsets;
            const auto& bodyInfluences = bodySkinning->influences;
            if (bodyOffsets.size() != bodyMesh.vertexCount() + 1u ||
                bodyOffsets.empty() || bodyOffsets.front() != 0u ||
                bodyOffsets.back() != bodyInfluences.size()) {
                return fail("MHCLO body SkinningData has malformed CSR offsets.");
            }
            for (std::size_t vertex = 0; vertex < bodyMesh.vertexCount(); ++vertex) {
                if (bodyOffsets[vertex] > bodyOffsets[vertex + 1u] ||
                    bodyOffsets[vertex + 1u] > bodyInfluences.size()) {
                    return fail("MHCLO body SkinningData has malformed CSR offsets.");
                }
            }
            for (const auto& influence : bodyInfluences) {
                if (!std::isfinite(influence.weight)) {
                    return fail("MHCLO body SkinningData contains a non-finite influence.");
                }
            }
            for (const auto& [sourceId, renderVertices] : sourceToBodyVertices) {
                if (renderVertices.size() < 2u) continue;
                const auto sortedInfluences = [&](std::uint32_t vertex) {
                    std::vector<uvw::asset::SkinInfluence> result;
                    const auto begin = bodyOffsets[vertex];
                    const auto end = bodyOffsets[vertex + 1u];
                    result.insert(result.end(), bodyInfluences.begin() + begin, bodyInfluences.begin() + end);
                    std::sort(result.begin(), result.end(), [](const auto& lhs, const auto& rhs) {
                        if (lhs.jointIndex != rhs.jointIndex) return lhs.jointIndex < rhs.jointIndex;
                        return lhs.weight < rhs.weight;
                    });
                    return result;
                };
                const auto reference = sortedInfluences(renderVertices.front());
                for (std::size_t duplicate = 1; duplicate < renderVertices.size(); ++duplicate) {
                    const auto candidate = sortedInfluences(renderVertices[duplicate]);
                    if (candidate.size() != reference.size()) {
                        return fail("MHCLO body source vertex ID " + std::to_string(sourceId) +
                                    " has inconsistent skinning influences across render duplicates.");
                    }
                    for (std::size_t influence = 0; influence < reference.size(); ++influence) {
                        if (reference[influence].jointIndex != candidate[influence].jointIndex ||
                            !std::isfinite(reference[influence].weight) ||
                            !std::isfinite(candidate[influence].weight) ||
                            std::abs(reference[influence].weight - candidate[influence].weight) > 1e-6f) {
                            return fail("MHCLO body source vertex ID " + std::to_string(sourceId) +
                                        " has inconsistent skinning influences across render duplicates.");
                        }
                    }
                }
            }
            uvw::asset::SkinningData clothingSkinning;
            clothingSkinning.meshIndex = clothingMeshIndex;
            clothingSkinning.inverseBindMatrices = bodySkinning->inverseBindMatrices;
            for (const auto& vertexFit : entry.clothingFits.front().vertexFits) {
                std::unordered_map<uvw::avatar::JointIndex, float> accumulated;
                for (std::size_t corner = 0; corner < 3; ++corner) {
                    const float barycentric = vertexFit.weights[corner];
                    if (std::abs(barycentric) <= 1e-8f) continue;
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
                bool hasNegativeInfluence = false;
                for (const auto& [joint, weight] : accumulated) {
                    (void)joint;
                    if (!std::isfinite(weight)) {
                        return fail("MHCLO signed skinning interpolation produced a non-finite joint weight.");
                    }
                    totalWeight += weight;
                    hasNegativeInfluence = hasNegativeInfluence || weight < -1e-8f;
                }
                if (!std::isfinite(totalWeight) || std::abs(totalWeight) <= 1e-8f ||
                    std::abs(totalWeight - 1.0f) > 1e-3f) {
                    return fail("MHCLO affine skinning interpolation does not preserve a normalized total influence.");
                }
                clothingSkinning.allowSignedWeights =
                    clothingSkinning.allowSignedWeights || hasNegativeInfluence;
                std::vector<uvw::asset::SkinInfluence> interpolated;
                interpolated.reserve(accumulated.size());
                for (const auto& [joint, weight] : accumulated) {
                    if (std::abs(weight) > 1e-8f) {
                        interpolated.push_back({joint, weight / totalWeight});
                    }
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
        std::vector<std::uint8_t> removeFromConservativeGroup(bodyMesh.vertexCount(), 0u);
        for (const auto vertex : deletedVertices) hidden[vertex] = 1u;

        // Match MPFB2's conservative mask: any vertex in the delete group that
        // touches a partially covered face is removed from the group entirely.
        // Determine partial faces against the original group before mutating it.
        for (std::size_t t = 0; t + 2 < bodyMesh.indices.size(); t += 3) {
            const std::uint32_t a = bodyMesh.indices[t];
            const std::uint32_t b = bodyMesh.indices[t + 1u];
            const std::uint32_t c = bodyMesh.indices[t + 2u];
            if (hidden[a] && hidden[b] && hidden[c]) continue;
            if (hidden[a]) removeFromConservativeGroup[a] = 1u;
            if (hidden[b]) removeFromConservativeGroup[b] = 1u;
            if (hidden[c]) removeFromConservativeGroup[c] = 1u;
        }
        for (std::size_t v = 0; v < hidden.size(); ++v) {
            if (removeFromConservativeGroup[v]) hidden[v] = 0u;
        }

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
            if (!bodyMesh.sourceTopologyId.empty()) {
                group.targetSourceTopologyId = bodyMesh.sourceTopologyId;
                group.targetSourceTopologyVersion = bodyMesh.sourceTopologyVersion;
            } else {
                group.targetTopologyId = avatar.nativeManifest.topologyStandard;
            }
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
