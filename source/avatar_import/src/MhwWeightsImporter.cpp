#include "uvw/import/MhwWeightsImporter.hpp"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <limits>
#include <string>
#include <unordered_set>
#include <utility>
#include <vector>

namespace uvw::import {
namespace {

struct WeightEntry {
    std::uint32_t vertex = 0;
    float weight = 0.0f;
};

struct WeightGroup {
    std::string name;
    std::vector<WeightEntry> entries;
};

class MhwJsonParser {
public:
    explicit MhwJsonParser(std::string_view source) : _source(source) {}

    bool parse(std::vector<WeightGroup>& groups, std::string& error) {
        skipWhitespace();
        if (!consume('{')) return fail(error, "MHW root must be a JSON object.");

        bool foundWeights = false;
        skipWhitespace();
        if (consume('}')) return fail(error, "MHW weights object is missing.");

        for (;;) {
            std::string key;
            if (!parseString(key) || !consume(':')) {
                return fail(error, "Malformed MHW root object.");
            }
            if (key == "weights") {
                if (foundWeights) return fail(error, "Duplicate MHW weights key.");
                foundWeights = true;
                if (!parseWeights(groups, error)) return false;
            } else if (!skipValue(0)) {
                return fail(error, "Malformed MHW metadata value.");
            }

            if (consume('}')) break;
            if (!consume(',')) return fail(error, "Malformed MHW root separator.");
        }

        skipWhitespace();
        if (_position != _source.size()) return fail(error, "Trailing data after MHW JSON.");
        if (!foundWeights) return fail(error, "MHW weights object is missing.");
        return true;
    }

private:
    static bool fail(std::string& error, std::string message) {
        error = std::move(message);
        return false;
    }

    void skipWhitespace() {
        while (_position < _source.size()) {
            const char c = _source[_position];
            if (c != ' ' && c != '\t' && c != '\r' && c != '\n') break;
            ++_position;
        }
    }

    bool consume(char expected) {
        skipWhitespace();
        if (_position >= _source.size() || _source[_position] != expected) return false;
        ++_position;
        return true;
    }

    bool parseString(std::string& out) {
        skipWhitespace();
        if (_position >= _source.size() || _source[_position++] != '"') return false;
        out.clear();

        while (_position < _source.size()) {
            const char c = _source[_position++];
            if (c == '"') return true;
            if (static_cast<unsigned char>(c) < 0x20u) return false;
            if (c != '\\') {
                out.push_back(c);
                continue;
            }
            if (_position >= _source.size()) return false;

            const char escaped = _source[_position++];
            switch (escaped) {
                case '"': case '\\': case '/': out.push_back(escaped); break;
                case 'b': out.push_back('\b'); break;
                case 'f': out.push_back('\f'); break;
                case 'n': out.push_back('\n'); break;
                case 'r': out.push_back('\r'); break;
                case 't': out.push_back('\t'); break;
                case 'u': {
                    if (_position + 4 > _source.size()) return false;
                    unsigned value = 0;
                    for (int i = 0; i < 4; ++i) {
                        const char hex = _source[_position++];
                        value <<= 4u;
                        if (hex >= '0' && hex <= '9') value |= static_cast<unsigned>(hex - '0');
                        else if (hex >= 'a' && hex <= 'f') value |= static_cast<unsigned>(hex - 'a' + 10);
                        else if (hex >= 'A' && hex <= 'F') value |= static_cast<unsigned>(hex - 'A' + 10);
                        else return false;
                    }
                    // Supported MPFB bone/group identifiers are ASCII. Reject unsupported
                    // escapes rather than silently resolving a different skeleton name.
                    if (value > 0x7fu) return false;
                    out.push_back(static_cast<char>(value));
                    break;
                }
                default: return false;
            }
        }
        return false;
    }

    bool skipString() {
        skipWhitespace();
        if (_position >= _source.size() || _source[_position++] != '"') return false;
        while (_position < _source.size()) {
            const char c = _source[_position++];
            if (c == '"') return true;
            if (static_cast<unsigned char>(c) < 0x20u) return false;
            if (c != '\\') continue;
            if (_position >= _source.size()) return false;
            const char escaped = _source[_position++];
            if (escaped == '"' || escaped == '\\' || escaped == '/' ||
                escaped == 'b' || escaped == 'f' || escaped == 'n' ||
                escaped == 'r' || escaped == 't') continue;
            if (escaped != 'u' || _position + 4 > _source.size()) return false;
            for (int i = 0; i < 4; ++i) {
                const char hex = _source[_position++];
                if (!((hex >= '0' && hex <= '9') ||
                      (hex >= 'a' && hex <= 'f') ||
                      (hex >= 'A' && hex <= 'F'))) return false;
            }
        }
        return false;
    }

    bool parseNumber(double& value) {
        skipWhitespace();
        const std::size_t begin = _position;
        if (_position < _source.size() && _source[_position] == '-') ++_position;

        if (_position >= _source.size()) return false;
        if (_source[_position] == '0') {
            ++_position;
            if (_position < _source.size() && _source[_position] >= '0' && _source[_position] <= '9') {
                return false;
            }
        } else {
            const std::size_t integerBegin = _position;
            while (_position < _source.size() &&
                   _source[_position] >= '0' && _source[_position] <= '9') ++_position;
            if (_position == integerBegin) return false;
        }

        if (_position < _source.size() && _source[_position] == '.') {
            ++_position;
            const std::size_t fractionBegin = _position;
            while (_position < _source.size() &&
                   _source[_position] >= '0' && _source[_position] <= '9') ++_position;
            if (_position == fractionBegin) return false;
        }

        if (_position < _source.size() && (_source[_position] == 'e' || _source[_position] == 'E')) {
            ++_position;
            if (_position < _source.size() && (_source[_position] == '+' || _source[_position] == '-')) ++_position;
            const std::size_t exponentBegin = _position;
            while (_position < _source.size() &&
                   _source[_position] >= '0' && _source[_position] <= '9') ++_position;
            if (_position == exponentBegin) return false;
        }

        const std::string token(_source.substr(begin, _position - begin));
        char* end = nullptr;
        value = std::strtod(token.c_str(), &end);
        return end == token.c_str() + token.size() && std::isfinite(value);
    }

    bool parseWeights(std::vector<WeightGroup>& groups, std::string& error) {
        if (!consume('{')) return fail(error, "MHW weights must be an object.");
        if (consume('}')) return true;

        std::unordered_set<std::string> groupNames;
        for (;;) {
            WeightGroup group;
            if (!parseString(group.name) || !consume(':') || !consume('[')) {
                return fail(error, "Malformed MHW weight group.");
            }
            if (!groupNames.insert(group.name).second) {
                return fail(error, "Duplicate MHW weight group name: " + group.name);
            }

            if (!consume(']')) {
                for (;;) {
                    if (!consume('[')) return fail(error, "MHW entry must be [vertex, weight].");
                    double vertexValue = 0.0;
                    double weightValue = 0.0;
                    if (!parseNumber(vertexValue) || !consume(',') ||
                        !parseNumber(weightValue) || !consume(']')) {
                        return fail(error, "Malformed MHW [vertex, weight] entry.");
                    }
                    if (vertexValue < 0.0 ||
                        vertexValue > std::numeric_limits<std::uint32_t>::max() ||
                        std::floor(vertexValue) != vertexValue ||
                        weightValue < 0.0 || weightValue > 1.0) {
                        return fail(error, "MHW vertex index or weight is outside its valid range.");
                    }
                    group.entries.push_back({
                        static_cast<std::uint32_t>(vertexValue),
                        static_cast<float>(weightValue),
                    });

                    if (consume(']')) break;
                    if (!consume(',')) return fail(error, "Malformed MHW entries separator.");
                }
            }

            groups.push_back(std::move(group));
            if (consume('}')) return true;
            if (!consume(',')) return fail(error, "Malformed MHW group separator.");
        }
    }

    bool skipValue(unsigned depth) {
        if (depth > 64) return false;
        skipWhitespace();
        if (_position >= _source.size()) return false;

        if (_source[_position] == '"') return skipString();
        if (_source[_position] == '{') {
            ++_position;
            if (consume('}')) return true;
            for (;;) {
                if (!skipString() || !consume(':') || !skipValue(depth + 1)) return false;
                if (consume('}')) return true;
                if (!consume(',')) return false;
            }
        }
        if (_source[_position] == '[') {
            ++_position;
            if (consume(']')) return true;
            for (;;) {
                if (!skipValue(depth + 1)) return false;
                if (consume(']')) return true;
                if (!consume(',')) return false;
            }
        }
        for (const std::string_view literal : {"true", "false", "null"}) {
            if (_source.substr(_position, literal.size()) == literal) {
                _position += literal.size();
                return true;
            }
        }
        double ignored = 0.0;
        return parseNumber(ignored);
    }

    std::string_view _source;
    std::size_t _position = 0;
};

uvw::avatar::JointIndex resolveJoint(
    std::string_view groupName,
    const uvw::avatar::SkeletonDefinition& skeleton,
    const uvw::avatar::CanonicalRigBinding& canonicalRig) {
    auto joint = skeleton.findJoint(groupName);
    if (joint != uvw::avatar::kInvalidJointIndex) return joint;

    if (groupName.starts_with("DEF-")) {
        joint = skeleton.findJoint(groupName.substr(4));
    } else {
        std::string defName = "DEF-";
        defName.append(groupName);
        joint = skeleton.findJoint(defName);
    }
    if (joint != uvw::avatar::kInvalidJointIndex) return joint;

    if (const auto* bone = uvw::avatar::CanonicalBoneRegistry::findByName(groupName)) {
        return canonicalRig.findJoint(bone->id);
    }
    return uvw::avatar::kInvalidJointIndex;
}

constexpr std::string_view kMhwExtensionKey = "MPFB_mhw";

bool preserveUnmappedGroups(
    const std::vector<WeightGroup>& groups,
    uvw::asset::AssetExtensions& extensions,
    std::string& error) {
    if (groups.empty()) return true;
    using namespace uvw::asset;
    ExtensionValue::Object root;
    if (const auto existing = extensions.find(std::string(kMhwExtensionKey)); existing != extensions.end()) {
        const auto* object = std::get_if<ExtensionValue::Object>(&existing->second.data);
        if (!object) {
            error = "SkinningData MPFB_mhw extension must be an object.";
            return false;
        }
        root = *object;
    }

    ExtensionValue::Object preserved;
    if (const auto existing = root.find("groups"); existing != root.end()) {
        const auto* object = std::get_if<ExtensionValue::Object>(&existing->second.data);
        if (!object) {
            error = "SkinningData MPFB_mhw.groups extension must be an object.";
            return false;
        }
        preserved = *object;
    }

    for (const auto& group : groups) {
        ExtensionValue::Array entries;
        entries.reserve(group.entries.size());
        for (const auto& entry : group.entries) {
            entries.emplace_back(ExtensionValue::Array{
                ExtensionValue(static_cast<std::int64_t>(entry.vertex)),
                ExtensionValue(static_cast<double>(entry.weight)),
            });
        }
        preserved[group.name] = ExtensionValue(std::move(entries));
    }
    root["groups"] = ExtensionValue(std::move(preserved));
    extensions[std::string(kMhwExtensionKey)] = ExtensionValue(std::move(root));
    return true;
}

bool hasValidCsrLayout(const uvw::asset::SkinningData& skinning, std::size_t meshVertexCount) {
    const auto& offsets = skinning.vertexInfluenceOffsets;
    if (offsets.size() != meshVertexCount + 1 || offsets.empty() ||
        offsets.front() != 0 || offsets.back() != skinning.influences.size()) {
        return false;
    }
    for (std::size_t vertex = 0; vertex < meshVertexCount; ++vertex) {
        if (offsets[vertex] > offsets[vertex + 1] ||
            offsets[vertex + 1] > skinning.influences.size()) {
            return false;
        }
    }
    return true;
}

} // namespace

bool MhwWeightsImporter::applyOverrides(
    std::string_view mhwJson,
    std::size_t meshVertexCount,
    const uvw::avatar::SkeletonDefinition& skeleton,
    const uvw::avatar::CanonicalRigBinding& canonicalRig,
    uvw::asset::SkinningData& inOutSkinning,
    MhwImportStats* statsOut,
    std::string* errorOut,
    std::span<const std::uint32_t> sourceVertexIndices,
    std::size_t sourceVertexCount) {
    const auto fail = [&](std::string message) {
        if (errorOut) *errorOut = std::move(message);
        return false;
    };

    if (meshVertexCount == 0 || inOutSkinning.vertexCount() != meshVertexCount) {
        return fail("MHW target SkinningData does not match the clothing mesh vertex count.");
    }
    if (!hasValidCsrLayout(inOutSkinning, meshVertexCount)) {
        return fail("MHW target SkinningData has malformed CSR influence offsets.");
    }
    if (!sourceVertexIndices.empty() && sourceVertexIndices.size() != meshVertexCount) {
        return fail("MHW target clothing sourceVertexIndices size does not match vertex count.");
    }

    std::unordered_map<std::uint32_t, std::vector<std::uint32_t>> sourceToRenderVertices;
    std::size_t sourceVertexDomain = meshVertexCount;
    if (!sourceVertexIndices.empty()) {
        std::uint32_t maxSourceId = 0;
        for (std::uint32_t rv = 0; rv < meshVertexCount; ++rv) {
            const std::uint32_t sv = sourceVertexIndices[rv];
            if (sourceVertexCount != 0 && static_cast<std::size_t>(sv) >= sourceVertexCount) {
                return fail("MHW target sourceVertexIndices contains an ID outside the source vertex domain.");
            }
            sourceToRenderVertices[sv].push_back(rv);
            maxSourceId = std::max(maxSourceId, sv);
        }
        sourceVertexDomain = sourceVertexCount != 0
            ? sourceVertexCount
            : static_cast<std::size_t>(maxSourceId) + 1u;
    }

    std::vector<WeightGroup> groups;
    std::string parseError;
    MhwJsonParser parser(mhwJson);
    if (!parser.parse(groups, parseError)) return fail(std::move(parseError));

    std::vector<std::vector<uvw::asset::SkinInfluence>> perVertex(meshVertexCount);
    for (std::size_t vertex = 0; vertex < meshVertexCount; ++vertex) {
        const auto influences = inOutSkinning.vertexInfluences(vertex);
        // A preceding sidecar can temporarily clear a vertex; a later MPFB2 layer may restore it.
        perVertex[vertex].assign(influences.begin(), influences.end());
    }

    MhwImportStats stats;
    std::vector<WeightGroup> unmappedGroups;
    std::unordered_map<uvw::avatar::JointIndex, std::unordered_map<std::uint32_t, float>> weightsByJoint;
    for (const auto& group : groups) {
        for (const auto& entry : group.entries) {
            if (static_cast<std::size_t>(entry.vertex) >= sourceVertexDomain) {
                return fail("MHW vertex index exceeds the clothing source vertex count.");
            }
        }
        const auto joint = group.name.starts_with("mhmask-")
            ? uvw::avatar::kInvalidJointIndex
            : resolveJoint(group.name, skeleton, canonicalRig);
        if (joint == uvw::avatar::kInvalidJointIndex) {
            // Preserve non-bone MHW groups (including MPFB2 mhmask-* groups)
            // instead of silently dropping data that UVW does not yet execute.
            unmappedGroups.push_back(group);
            ++stats.ignoredGroups;
            continue;
        }

        // MPFB2 permits multiple source group names to map to the same bone.
        // Its importer clears that target group once, then adds every mapped
        // source group's entries; aggregate by resolved joint to match that.
        auto& jointWeights = weightsByJoint[joint];
        for (const auto& entry : group.entries) {
            float& accumulated = jointWeights[entry.vertex];
            accumulated += entry.weight;
            if (!std::isfinite(accumulated)) {
                return fail("MHW duplicate vertex assignments overflow the accumulated weight.");
            }
        }
        ++stats.appliedGroups;
    }

    for (const auto& [joint, jointWeights] : weightsByJoint) {
        // MPFB2 replacement is group-local: clear this joint on every vertex,
        // then apply assignments from every source group mapped to this bone.
        for (auto& influences : perVertex) {
            std::erase_if(influences, [joint](const auto& influence) {
                return influence.jointIndex == joint;
            });
        }
        for (const auto& [vertex, weight] : jointWeights) {
            if (weight <= 0.0f) continue;
            if (sourceVertexIndices.empty()) {
                perVertex[vertex].push_back({joint, weight});
                ++stats.assignedVertices;
            } else if (const auto mapped = sourceToRenderVertices.find(vertex);
                       mapped != sourceToRenderVertices.end()) {
                // Valid source vertices that are not referenced by any OBJ face
                // have no render vertex and therefore require no skin assignment.
                for (const std::uint32_t renderVertex : mapped->second) {
                    perVertex[renderVertex].push_back({joint, weight});
                    ++stats.assignedVertices;
                }
            }
        }
    }

    for (const auto& influences : perVertex) {
        float totalWeight = 0.0f;
        for (const auto& influence : influences) {
            if (influence.jointIndex < 0 ||
                static_cast<std::size_t>(influence.jointIndex) >= skeleton.jointCount() ||
                !std::isfinite(influence.weight) ||
                (!inOutSkinning.allowSignedWeights && influence.weight < 0.0f)) {
                return fail("MHW result contains an invalid UVW joint influence.");
            }
            totalWeight += influence.weight;
        }
        if (!std::isfinite(totalWeight)) {
            return fail("MHW result contains a non-finite total garment weight.");
        }
    }

    uvw::asset::SkinningData result;
    result.meshIndex = inOutSkinning.meshIndex;
    result.resourceId = inOutSkinning.resourceId;
    result.inverseBindMatrices = inOutSkinning.inverseBindMatrices;
    result.allowSignedWeights = inOutSkinning.allowSignedWeights;
    result.extensions = inOutSkinning.extensions;
    if (!preserveUnmappedGroups(unmappedGroups, result.extensions, parseError)) {
        return fail(std::move(parseError));
    }
    for (auto& influences : perVertex) {
        std::sort(influences.begin(), influences.end(),
            [](const auto& lhs, const auto& rhs) { return lhs.jointIndex < rhs.jointIndex; });
        result.addVertexInfluences(
            std::span<const uvw::asset::SkinInfluence>(influences.data(), influences.size()));
    }

    inOutSkinning = std::move(result);
    if (statsOut) *statsOut = stats;
    if (errorOut) errorOut->clear();
    return true;
}


bool MhwWeightsImporter::normalizeFinalWeights(
    std::size_t meshVertexCount,
    uvw::asset::SkinningData& inOutSkinning,
    std::string* errorOut) {
    const auto fail = [&](std::string message) {
        if (errorOut) *errorOut = std::move(message);
        return false;
    };
    if (meshVertexCount == 0 || inOutSkinning.vertexCount() != meshVertexCount) {
        return fail("MHW final normalization target does not match the garment mesh vertex count.");
    }
    if (!hasValidCsrLayout(inOutSkinning, meshVertexCount)) {
        return fail("MHW final normalization target has malformed CSR influence offsets.");
    }
    std::vector<std::vector<uvw::asset::SkinInfluence>> perVertex(meshVertexCount);
    for (std::size_t vertex = 0; vertex < meshVertexCount; ++vertex) {
        const auto source = inOutSkinning.vertexInfluences(vertex);
        if (source.empty()) return fail("MHW final normalization found an empty vertex influence range.");
        auto& influences = perVertex[vertex];
        influences.assign(source.begin(), source.end());
        float total = 0.0f;
        for (const auto& influence : influences) {
            if (influence.jointIndex < 0 || !std::isfinite(influence.weight) ||
                (!inOutSkinning.allowSignedWeights && influence.weight < 0.0f)) {
                return fail("MHW final normalization found an invalid influence.");
            }
            total += influence.weight;
        }
        if (!std::isfinite(total) || std::abs(total) <= 1.0e-8f) {
            return fail("MHW final normalization found a zero-total-weight garment vertex.");
        }
        for (auto& influence : influences) influence.weight /= total;
    }
    uvw::asset::SkinningData normalized;
    normalized.meshIndex = inOutSkinning.meshIndex;
    normalized.resourceId = inOutSkinning.resourceId;
    normalized.inverseBindMatrices = inOutSkinning.inverseBindMatrices;
    normalized.allowSignedWeights = inOutSkinning.allowSignedWeights;
    normalized.extensions = inOutSkinning.extensions;
    for (auto& influences : perVertex) {
        std::sort(influences.begin(), influences.end(),
            [](const auto& lhs, const auto& rhs) { return lhs.jointIndex < rhs.jointIndex; });
        normalized.addVertexInfluences(
            std::span<const uvw::asset::SkinInfluence>(influences.data(), influences.size()));
    }
    inOutSkinning = std::move(normalized);
    if (errorOut) errorOut->clear();
    return true;
}

} // namespace uvw::import
