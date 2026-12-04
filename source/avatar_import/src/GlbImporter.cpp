#define GLM_ENABLE_EXPERIMENTAL
#include "uvw/import/GlbImporter.hpp"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <functional>
#include <limits>
#include <map>
#include <optional>
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <variant>
#include <vector>

#include "uvw/import/AvatarAssetBuilder.hpp"
#include "uvw/import/CanonicalBoneMapper.hpp"
#include <glm/gtx/matrix_decompose.hpp>
#include "GlbAnimationDecoder.hpp"

namespace uvw::import {

namespace {

std::uint32_t readU32LE(const std::uint8_t* p) noexcept {
    return static_cast<std::uint32_t>(p[0]) |
           (static_cast<std::uint32_t>(p[1]) << 8u) |
           (static_cast<std::uint32_t>(p[2]) << 16u) |
           (static_cast<std::uint32_t>(p[3]) << 24u);
}

struct JsonNode;
using JsonArray = std::vector<JsonNode>;
using JsonObject = std::map<std::string, JsonNode>;

struct JsonNode {
    std::variant<std::nullptr_t, bool, double, std::string, JsonArray, JsonObject> data{nullptr};

    [[nodiscard]] bool isObject() const noexcept { return std::holds_alternative<JsonObject>(data); }
    [[nodiscard]] bool isArray() const noexcept { return std::holds_alternative<JsonArray>(data); }
    [[nodiscard]] bool isString() const noexcept { return std::holds_alternative<std::string>(data); }
    [[nodiscard]] bool isNumber() const noexcept { return std::holds_alternative<double>(data); }

    [[nodiscard]] const JsonNode* get(std::string_view k) const noexcept {
        if (const auto* obj = std::get_if<JsonObject>(&data)) {
            if (auto it = obj->find(std::string(k)); it != obj->end()) {
                return &it->second;
            }
        }
        return nullptr;
    }

    [[nodiscard]] std::string asString(std::string_view def = {}) const {
        if (const auto* s = std::get_if<std::string>(&data)) return *s;
        return std::string(def);
    }

    [[nodiscard]] double asNumber(double def = 0.0) const noexcept {
        if (const auto* n = std::get_if<double>(&data)) return *n;
        return def;
    }

    [[nodiscard]] std::int64_t asInt(std::int64_t def = 0) const noexcept {
        if (const auto* n = std::get_if<double>(&data)) return static_cast<std::int64_t>(*n);
        return def;
    }
};

class MiniJsonParser {
public:
    explicit MiniJsonParser(std::string_view src) noexcept : _src(src) {}

    bool parse(JsonNode& out) {
        skipWs();
        if (!parseValue(out)) return false;
        skipWs();
        return _pos == _src.size();
    }

private:
    void skipWs() noexcept {
        while (_pos < _src.size() && std::isspace(static_cast<unsigned char>(_src[_pos]))) {
            ++_pos;
        }
    }

    bool parseValue(JsonNode& out) {
        skipWs();
        if (_pos >= _src.size()) return false;
        const char c = _src[_pos];
        if (c == '{') return parseObject(out);
        if (c == '[') return parseArray(out);
        if (c == '"') {
            std::string s;
            if (!parseString(s)) return false;
            out.data = std::move(s);
            return true;
        }
        if (c == 't' && _src.substr(_pos, 4) == "true") {
            _pos += 4;
            out.data = true;
            return true;
        }
        if (c == 'f' && _src.substr(_pos, 5) == "false") {
            _pos += 5;
            out.data = false;
            return true;
        }
        if (c == 'n' && _src.substr(_pos, 4) == "null") {
            _pos += 4;
            out.data = nullptr;
            return true;
        }
        const std::string sub(_src.substr(_pos));
        char* endPtr = nullptr;
        const double val = std::strtod(sub.c_str(), &endPtr);
        if (endPtr == sub.c_str() || !std::isfinite(val)) return false;
        _pos += static_cast<std::size_t>(endPtr - sub.c_str());
        out.data = val;
        return true;
    }

    bool parseString(std::string& out) {
        if (_pos >= _src.size() || _src[_pos] != '"') return false;
        ++_pos;
        out.clear();
        while (_pos < _src.size()) {
            const char c = _src[_pos++];
            if (c == '"') return true;
            if (c == '\\') {
                if (_pos >= _src.size()) return false;
                const char esc = _src[_pos++];
                switch (esc) {
                case '"': out += '"'; break;
                case '\\': out += '\\'; break;
                case '/': out += '/'; break;
                case 'b': out += '\b'; break;
                case 'f': out += '\f'; break;
                case 'n': out += '\n'; break;
                case 'r': out += '\r'; break;
                case 't': out += '\t'; break;
                default: out += esc; break;
                }
            } else {
                out += c;
            }
        }
        return false;
    }

    bool parseArray(JsonNode& out) {
        ++_pos; // '['
        JsonArray arr;
        skipWs();
        if (_pos < _src.size() && _src[_pos] == ']') {
            ++_pos;
            out.data = std::move(arr);
            return true;
        }
        while (true) {
            JsonNode elem;
            if (!parseValue(elem)) return false;
            arr.push_back(std::move(elem));
            skipWs();
            if (_pos < _src.size() && _src[_pos] == ']') {
                ++_pos;
                out.data = std::move(arr);
                return true;
            }
            if (_pos >= _src.size() || _src[_pos] != ',') return false;
            ++_pos;
        }
    }

    bool parseObject(JsonNode& out) {
        ++_pos; // '{'
        JsonObject obj;
        skipWs();
        if (_pos < _src.size() && _src[_pos] == '}') {
            ++_pos;
            out.data = std::move(obj);
            return true;
        }
        while (true) {
            skipWs();
            std::string key;
            if (!parseString(key)) return false;
            skipWs();
            if (_pos >= _src.size() || _src[_pos] != ':') return false;
            ++_pos;
            JsonNode val;
            if (!parseValue(val)) return false;
            obj.emplace(std::move(key), std::move(val));
            skipWs();
            if (_pos < _src.size() && _src[_pos] == '}') {
                ++_pos;
                out.data = std::move(obj);
                return true;
            }
            if (_pos >= _src.size() || _src[_pos] != ',') return false;
            ++_pos;
        }
    }

    std::string_view _src;
    std::size_t _pos = 0;
};

struct AccessorSlice {
    const std::uint8_t* ptr = nullptr;
    std::size_t count = 0;
    std::size_t stride = 0;
    int componentType = 0;
    std::string type;
};

std::optional<AccessorSlice> resolveAccessor(
    const JsonNode& root,
    std::span<const std::uint8_t> bin,
    std::int64_t accessorIdx) {
    const auto* accessors = root.get("accessors");
    const auto* views = root.get("bufferViews");
    if (!accessors || !accessors->isArray() || !views || !views->isArray()) return std::nullopt;
    const auto& accArr = std::get<JsonArray>(accessors->data);
    const auto& viewArr = std::get<JsonArray>(views->data);
    if (accessorIdx < 0 || static_cast<std::size_t>(accessorIdx) >= accArr.size()) return std::nullopt;

    const auto& acc = accArr[static_cast<std::size_t>(accessorIdx)];
    if (acc.get("sparse")) return std::nullopt;
    const auto viewIdx = acc.get("bufferView") ? acc.get("bufferView")->asInt(-1) : -1;
    if (viewIdx < 0 || static_cast<std::size_t>(viewIdx) >= viewArr.size()) return std::nullopt;

    const auto& bv = viewArr[static_cast<std::size_t>(viewIdx)];
    if (bv.get("buffer") && bv.get("buffer")->asInt(0) != 0) return std::nullopt;
    const auto viewOffsetRaw = bv.get("byteOffset") ? bv.get("byteOffset")->asInt(0) : 0;
    const auto viewLengthRaw = bv.get("byteLength") ? bv.get("byteLength")->asInt(-1) : -1;
    const auto accessorOffsetRaw = acc.get("byteOffset") ? acc.get("byteOffset")->asInt(0) : 0;
    const auto countRaw = acc.get("count") ? acc.get("count")->asInt(0) : 0;
    const auto strideRaw = bv.get("byteStride") ? bv.get("byteStride")->asInt(0) : 0;
    if (viewOffsetRaw < 0 || viewLengthRaw < 0 || accessorOffsetRaw < 0 ||
        countRaw <= 0 || strideRaw < 0) return std::nullopt;

    AccessorSlice slice;
    slice.count = static_cast<std::size_t>(countRaw);
    slice.componentType = static_cast<int>(acc.get("componentType") ? acc.get("componentType")->asInt(0) : 0);
    slice.type = acc.get("type") ? acc.get("type")->asString() : "";

    std::size_t componentBytes = 0;
    if (slice.componentType == 5121) componentBytes = 1;
    else if (slice.componentType == 5123) componentBytes = 2;
    else if (slice.componentType == 5125 || slice.componentType == 5126) componentBytes = 4;
    else return std::nullopt;

    std::size_t componentCount = 1;
    if (slice.type == "VEC2") componentCount = 2;
    else if (slice.type == "VEC3") componentCount = 3;
    else if (slice.type == "VEC4") componentCount = 4;
    else if (slice.type == "MAT4") componentCount = 16;
    else if (slice.type != "SCALAR") return std::nullopt;
    const std::size_t elementSize = componentBytes * componentCount;

    const std::size_t viewOffset = static_cast<std::size_t>(viewOffsetRaw);
    const std::size_t viewLength = static_cast<std::size_t>(viewLengthRaw);
    const std::size_t accessorOffset = static_cast<std::size_t>(accessorOffsetRaw);
    if (viewOffset > bin.size() || viewLength > bin.size() - viewOffset ||
        accessorOffset > viewLength) return std::nullopt;

    slice.stride = strideRaw == 0 ? elementSize : static_cast<std::size_t>(strideRaw);
    if (slice.stride < elementSize || slice.stride % componentBytes != 0 ||
        accessorOffset % componentBytes != 0) return std::nullopt;
    if (slice.count - 1 > (std::numeric_limits<std::size_t>::max() - elementSize) / slice.stride)
        return std::nullopt;
    const std::size_t required = (slice.count - 1) * slice.stride + elementSize;
    if (required > viewLength - accessorOffset) return std::nullopt;

    slice.ptr = bin.data() + viewOffset + accessorOffset;
    return slice;
}

float readFloat(const std::uint8_t* p) noexcept {
    float v = 0.0f;
    std::memcpy(&v, p, sizeof(float));
    return v;
}

std::string toLowerAscii(std::string_view s) {
    std::string out(s);
    for (char& c : out) {
        c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    }
    return out;
}

uvw::avatar::BoneID matchCanonicalBoneByName(std::string_view rawName) noexcept {
    const std::string lower = toLowerAscii(rawName);
    for (const auto& b : uvw::avatar::CanonicalBoneRegistry::allBones()) {
        if (toLowerAscii(b.name) == lower) {
            return b.id;
        }
    }
    return uvw::avatar::kInvalidBoneID;
}

} // namespace

ImportResult GlbImporter::importFromMemory(std::string_view glbBytes) const {
    return importFromBytes(std::span<const std::uint8_t>(
        reinterpret_cast<const std::uint8_t*>(glbBytes.data()), glbBytes.size()));
}

ImportResult GlbImporter::importFromBytes(std::span<const std::uint8_t> glbBytes) const {
    ImportResult fail;
    if (glbBytes.size() < 20) {
        fail.diagnostics.push_back(ImportDiagnostic{DiagnosticSeverity::Error, "GLB-HDR-01", "GLB buffer too small."});
        return fail;
    }
    const std::uint32_t magic = readU32LE(glbBytes.data());
    const std::uint32_t version = readU32LE(glbBytes.data() + 4);
    const std::uint32_t totalLen = readU32LE(glbBytes.data() + 8);
    if (magic != 0x46546C67u || version != 2u || totalLen > glbBytes.size()) {
        fail.diagnostics.push_back(ImportDiagnostic{DiagnosticSeverity::Error, "GLB-HDR-02", "Invalid GLB header or version."});
        return fail;
    }

    std::string_view jsonChunk;
    std::span<const std::uint8_t> binChunk;
    std::size_t offset = 12;
    while (offset + 8 <= totalLen) {
        const std::uint32_t chunkLen = readU32LE(glbBytes.data() + offset);
        const std::uint32_t chunkType = readU32LE(glbBytes.data() + offset + 4);
        offset += 8;
        if (offset + chunkLen > totalLen) {
            fail.diagnostics.push_back(ImportDiagnostic{DiagnosticSeverity::Error, "GLB-CHUNK-01", "Truncated GLB chunk."});
            return fail;
        }
        if (chunkType == 0x4E4F534Au) { // JSON
            jsonChunk = std::string_view(reinterpret_cast<const char*>(glbBytes.data() + offset), chunkLen);
        } else if (chunkType == 0x004E4942u) { // BIN
            binChunk = glbBytes.subspan(offset, chunkLen);
        }
        offset += chunkLen;
    }

    JsonNode root;
    if (jsonChunk.empty() || !MiniJsonParser(jsonChunk).parse(root) || !root.isObject()) {
        fail.diagnostics.push_back(ImportDiagnostic{DiagnosticSeverity::Error, "GLB-JSON-01", "Failed to parse GLB JSON chunk."});
        return fail;
    }

    AvatarAssetBuilder builder;
    builder.setOrigin(uvw::asset::AvatarOrigin::ImportedExternal);
    builder.setIdentity(uvw::asset::AssetIdentity{"00000000-0000-4000-8000-0000000000f2", "1.0.0", "1.0.0", "1.0.0"});
    builder.setMetadata(uvw::asset::AssetMetadata{"ImportedGLB", "External", "", {"gltf"}});
    builder.setSourceProvenance(uvw::asset::SourceProvenance{"gltf", "2.0", {}});

    // Materials
    if (const auto* mats = root.get("materials"); mats && mats->isArray()) {
        for (const auto& m : std::get<JsonArray>(mats->data)) {
            uvw::asset::MaterialData mat;
            mat.name = m.get("name") ? m.get("name")->asString("GlbMaterial") : "GlbMaterial";
            if (const auto* pbr = m.get("pbrMetallicRoughness")) {
                if (const auto* bcf = pbr->get("baseColorFactor"); bcf && bcf->isArray()) {
                    const auto& arr = std::get<JsonArray>(bcf->data);
                    if (arr.size() >= 4) {
                        mat.baseColorFactor = glm::vec4(
                            static_cast<float>(arr[0].asNumber(1.0)),
                            static_cast<float>(arr[1].asNumber(1.0)),
                            static_cast<float>(arr[2].asNumber(1.0)),
                            static_cast<float>(arr[3].asNumber(1.0)));
                    }
                }
                if (const auto* mf = pbr->get("metallicFactor")) mat.metallicFactor = static_cast<float>(mf->asNumber(0.0));
                if (const auto* rf = pbr->get("roughnessFactor")) mat.roughnessFactor = static_cast<float>(rf->asNumber(0.8));
            }
            builder.addMaterial(std::move(mat));
        }
    } else {
        uvw::asset::MaterialData defMat;
        defMat.name = "DefaultGlbMaterial";
        builder.addMaterial(std::move(defMat));
    }

    // Skeleton (from skins[0] if present)
    std::unordered_map<std::int64_t, uvw::avatar::JointIndex> nodeToJoint;
    std::vector<std::int64_t> skinJointNodes;
    const JsonNode* firstSkin = nullptr;
    if (const auto* skins = root.get("skins"); skins && skins->isArray() && !std::get<JsonArray>(skins->data).empty()) {
        firstSkin = &std::get<JsonArray>(skins->data)[0];
        if (const auto* jointsNode = firstSkin->get("joints"); jointsNode && jointsNode->isArray()) {
            for (const auto& jn : std::get<JsonArray>(jointsNode->data)) skinJointNodes.push_back(jn.asInt(-1));
        }
    }

    std::optional<SourceSkeletonProfile> sourceSkeleton;
    std::vector<ImportDiagnostic> sourceProfileDiagnostics;
    if (!skinJointNodes.empty()) {
        if (const auto* nodes = root.get("nodes"); nodes && nodes->isArray()) {
            const auto& nodeArr = std::get<JsonArray>(nodes->data);
            std::unordered_map<std::int64_t, std::int64_t> parentNodeMap;
            bool hierarchyValid = true;
            for (std::size_t ni = 0; ni < nodeArr.size(); ++ni) {
                if (const auto* children = nodeArr[ni].get("children"); children && children->isArray()) {
                    for (const auto& child : std::get<JsonArray>(children->data)) {
                        const auto childIndex = child.asInt(-1);
                        if (childIndex < 0 || static_cast<std::size_t>(childIndex) >= nodeArr.size() ||
                            !parentNodeMap.emplace(childIndex, static_cast<std::int64_t>(ni)).second) {
                            hierarchyValid = false;
                        }
                    }
                }
            }

            std::unordered_set<std::int64_t> skinJointSet;
            std::unordered_set<std::int64_t> requiredNodes;
            for (const auto nodeIndex : skinJointNodes) {
                if (nodeIndex < 0 || static_cast<std::size_t>(nodeIndex) >= nodeArr.size() ||
                    !skinJointSet.insert(nodeIndex).second) {
                    hierarchyValid = false;
                    continue;
                }
                std::int64_t cursor = nodeIndex;
                std::unordered_set<std::int64_t> chain;
                while (true) {
                    if (!chain.insert(cursor).second) { hierarchyValid = false; break; }
                    requiredNodes.insert(cursor);
                    const auto parent = parentNodeMap.find(cursor);
                    if (parent == parentNodeMap.end()) break;
                    cursor = parent->second;
                }
            }

            if (!hierarchyValid) {
                sourceProfileDiagnostics.push_back({DiagnosticSeverity::Warning, "GLB-SOURCE-HIERARCHY",
                    "The first skin contains invalid, multiply-parented, duplicate, or cyclic node hierarchy references; source skeleton profile was omitted."});
            } else {
                // Build a parent-before-child list containing every skin joint and every intermediary ancestor.
                std::vector<std::int64_t> orderedNodes;
                std::unordered_set<std::int64_t> visited;
                std::function<void(std::int64_t)> visit = [&](std::int64_t nodeIndex) {
                    if (visited.contains(nodeIndex)) return;
                    const auto parent = parentNodeMap.find(nodeIndex);
                    if (parent != parentNodeMap.end() && requiredNodes.contains(parent->second)) visit(parent->second);
                    if (visited.insert(nodeIndex).second) orderedNodes.push_back(nodeIndex);
                };
                for (const auto nodeIndex : skinJointNodes) visit(nodeIndex);

                SourceSkeletonProfile profile;
                profile.sourceFormat = SourceSkeletonFormat::Gltf;
                profile.coordinateSystem = SourceCoordinateSystem::Gltf;
                profile.translationUnitToMeters = 1.0f;
                std::unordered_map<std::int64_t, std::int32_t> nodeToProfileIndex;
                profile.joints.reserve(orderedNodes.size());

                for (const auto nodeIndex : orderedNodes) {
                    const auto& node = nodeArr[static_cast<std::size_t>(nodeIndex)];
                    uvw::avatar::Transform local;
                    bool transformValid = true;
                    if (const auto* matrixNode = node.get("matrix"); matrixNode && matrixNode->isArray()) {
                        const auto& values = std::get<JsonArray>(matrixNode->data);
                        if (values.size() != 16) {
                            transformValid = false;
                        } else {
                            glm::mat4 matrix(1.0f);
                            for (std::size_t k = 0; k < 16; ++k) {
                                const float value = static_cast<float>(values[k].asNumber(
                                    std::numeric_limits<double>::quiet_NaN()));
                                if (!std::isfinite(value)) transformValid = false;
                                matrix[static_cast<int>(k / 4)][static_cast<int>(k % 4)] = value;
                            }
                            glm::vec3 skew;
                            glm::vec4 perspective;
                            if (transformValid && !glm::decompose(
                                    matrix, local.scale, local.rotation, local.translation, skew, perspective)) {
                                transformValid = false;
                            }
                            const float rotationLength = glm::dot(local.rotation, local.rotation);
                            if (!std::isfinite(rotationLength) || rotationLength <= 1.0e-12f) transformValid = false;
                            else local.rotation = glm::normalize(local.rotation);
                            if (glm::length(skew) > 1.0e-4f ||
                                glm::length(glm::vec3(perspective)) > 1.0e-4f ||
                                std::abs(perspective.w - 1.0f) > 1.0e-4f) transformValid = false;
                        }
                    } else {
                        if (const auto* translation = node.get("translation"); translation && translation->isArray()) {
                            const auto& values = std::get<JsonArray>(translation->data);
                            if (values.size() != 3) transformValid = false;
                            else local.translation = {static_cast<float>(values[0].asNumber()),
                                static_cast<float>(values[1].asNumber()), static_cast<float>(values[2].asNumber())};
                        }
                        if (const auto* rotation = node.get("rotation"); rotation && rotation->isArray()) {
                            const auto& values = std::get<JsonArray>(rotation->data);
                            if (values.size() != 4) transformValid = false;
                            else {
                                const glm::quat q(static_cast<float>(values[3].asNumber()),
                                    static_cast<float>(values[0].asNumber()), static_cast<float>(values[1].asNumber()),
                                    static_cast<float>(values[2].asNumber()));
                                if (!std::isfinite(glm::dot(q, q)) || glm::dot(q, q) <= 1.0e-12f) transformValid = false;
                                else local.rotation = glm::normalize(q);
                            }
                        }
                        if (const auto* scale = node.get("scale"); scale && scale->isArray()) {
                            const auto& values = std::get<JsonArray>(scale->data);
                            if (values.size() != 3) transformValid = false;
                            else local.scale = {static_cast<float>(values[0].asNumber()),
                                static_cast<float>(values[1].asNumber()), static_cast<float>(values[2].asNumber())};
                        }
                    }
                    if (!transformValid || !local.isFinite() || !local.hasValidScale() || !local.isValidRotation()) {
                        hierarchyValid = false;
                        break;
                    }

                    SkeletonProfileJoint joint;
                    joint.sourceIndex = static_cast<std::int32_t>(nodeIndex);
                    joint.name = node.get("name")
                        ? node.get("name")->asString("Node_" + std::to_string(nodeIndex))
                        : "Node_" + std::to_string(nodeIndex);
                    const auto parent = parentNodeMap.find(nodeIndex);
                    if (parent != parentNodeMap.end() && nodeToProfileIndex.contains(parent->second)) {
                        joint.parentIndex = nodeToProfileIndex.at(parent->second);
                    }
                    joint.restLocal = local;
                    joint.restModel = joint.parentIndex < 0
                        ? local
                        : uvw::avatar::Transform::compose(profile.joints[static_cast<std::size_t>(joint.parentIndex)].restModel, local);
                    joint.hasRestModel = true;
                    joint.canonicalBoneId = CanonicalBoneMapper::map(joint.name).boneId;
                    joint.hasDeformationRole = true;
                    joint.isDeforming = skinJointSet.contains(nodeIndex);
                    joint.isHelper = !joint.isDeforming;
                    std::int32_t ancestor = joint.parentIndex;
                    while (ancestor >= 0 &&
                           profile.joints[static_cast<std::size_t>(ancestor)].canonicalBoneId == uvw::avatar::kInvalidBoneID) {
                        ancestor = profile.joints[static_cast<std::size_t>(ancestor)].parentIndex;
                    }
                    joint.segmentLengthMeters = ancestor < 0 ? 0.0f :
                        glm::length(joint.restModel.translation -
                            profile.joints[static_cast<std::size_t>(ancestor)].restModel.translation);
                    nodeToProfileIndex.emplace(nodeIndex, static_cast<std::int32_t>(profile.joints.size()));
                    profile.joints.push_back(std::move(joint));
                }

                if (!hierarchyValid) {
                    sourceProfileDiagnostics.push_back({DiagnosticSeverity::Warning, "GLB-SOURCE-TRANSFORM",
                        "A source node has an invalid matrix/TRS transform; source skeleton profile was omitted."});
                } else {
                    // glTF inverseBindMatrices are FLOAT MAT4 values in column-major order, indexed by skin.joints.
                    if (const auto* inverseNode = firstSkin ? firstSkin->get("inverseBindMatrices") : nullptr) {
                        const auto accessorIndex = inverseNode->asInt(-1);
                        const auto slice = resolveAccessor(root, binChunk, accessorIndex);
                        bool inverseValid = slice && slice->componentType == 5126 &&
                            slice->type == "MAT4" && slice->count == skinJointNodes.size() &&
                            slice->stride >= sizeof(float) * 16;
                        if (inverseValid) {
                            for (std::size_t i = 0; i < skinJointNodes.size(); ++i) {
                                const auto profileIndex = nodeToProfileIndex.find(skinJointNodes[i]);
                                if (profileIndex == nodeToProfileIndex.end()) { inverseValid = false; break; }
                                glm::mat4 inverseBind(1.0f);
                                const auto* bytes = slice->ptr + i * slice->stride;
                                for (int column = 0; column < 4; ++column)
                                    for (int row = 0; row < 4; ++row)
                                        inverseBind[column][row] = readFloat(bytes + (column * 4 + row) * sizeof(float));
                                auto& joint = profile.joints[static_cast<std::size_t>(profileIndex->second)];
                                joint.inverseBindMatrix = inverseBind;
                                joint.hasInverseBindMatrix = true;
                            }
                        }
                        if (!inverseValid) {
                            sourceProfileDiagnostics.push_back({DiagnosticSeverity::Warning, "GLB-SOURCE-INVERSE-BIND",
                                "The skin inverseBindMatrices accessor is not a valid FLOAT MAT4 array matching skin.joints; matrices were omitted."});
                        }
                    }
                    if (profile.validate()) sourceSkeleton = std::move(profile);
                    else sourceProfileDiagnostics.push_back({DiagnosticSeverity::Warning, "GLB-SOURCE-PROFILE",
                        "The parsed GLB source skeleton profile failed validation and was omitted."});
                }
            }

            if (sourceSkeleton.has_value()) {
                // Keep helper nodes in the actual AvatarAsset hierarchy too. Skin JOINTS
                // still index skinJointNodes; nodeToJoint maps those nodes to their
                // corresponding asset joints regardless of helper nodes between them.
                std::vector<uvw::avatar::JointIndex> profileToAssetJoint;
                profileToAssetJoint.reserve(sourceSkeleton->joints.size());
                for (const auto& sourceJoint : sourceSkeleton->joints) {
                    const auto parentJoint = sourceJoint.parentIndex < 0
                        ? uvw::avatar::kInvalidJointIndex
                        : profileToAssetJoint[static_cast<std::size_t>(sourceJoint.parentIndex)];
                    const auto assetJoint = builder.addJoint(
                        sourceJoint.name, parentJoint, sourceJoint.restLocal);
                    profileToAssetJoint.push_back(assetJoint);
                    nodeToJoint[sourceJoint.sourceIndex] = assetJoint;
                    if (sourceJoint.canonicalBoneId != uvw::avatar::kInvalidBoneID) {
                        builder.bindCanonicalBone(sourceJoint.canonicalBoneId, assetJoint);
                    }
                }
            } else {
                // Fallback for malformed source hierarchies: retain the legacy skin-joint import.
                std::vector<std::int64_t> remaining = skinJointNodes;
                while (!remaining.empty()) {
                    bool progressed = false;
                    std::vector<std::int64_t> nextRemaining;
                    for (const auto nodeIdx : remaining) {
                        if (nodeIdx < 0 || static_cast<std::size_t>(nodeIdx) >= nodeArr.size()) continue;
                        const auto pIt = parentNodeMap.find(nodeIdx);
                        const bool parentIsSkinJoint = pIt != parentNodeMap.end() && skinJointSet.contains(pIt->second);
                        uvw::avatar::JointIndex parentJoint = uvw::avatar::kInvalidJointIndex;
                        if (parentIsSkinJoint) {
                            const auto jIt = nodeToJoint.find(pIt->second);
                            if (jIt == nodeToJoint.end()) { nextRemaining.push_back(nodeIdx); continue; }
                            parentJoint = jIt->second;
                        }
                        const auto& nObj = nodeArr[static_cast<std::size_t>(nodeIdx)];
                        uvw::avatar::Transform tx;
                        if (const auto* tr = nObj.get("translation"); tr && tr->isArray()) {
                            const auto& values = std::get<JsonArray>(tr->data);
                            if (values.size() >= 3) tx.translation = {static_cast<float>(values[0].asNumber()),
                                static_cast<float>(values[1].asNumber()), static_cast<float>(values[2].asNumber())};
                        }
                        if (const auto* rt = nObj.get("rotation"); rt && rt->isArray()) {
                            const auto& values = std::get<JsonArray>(rt->data);
                            if (values.size() >= 4) tx.rotation = glm::normalize(glm::quat(
                                static_cast<float>(values[3].asNumber(1.0)), static_cast<float>(values[0].asNumber()),
                                static_cast<float>(values[1].asNumber()), static_cast<float>(values[2].asNumber())));
                        }
                        if (const auto* sc = nObj.get("scale"); sc && sc->isArray()) {
                            const auto& values = std::get<JsonArray>(sc->data);
                            if (values.size() >= 3) tx.scale = {static_cast<float>(values[0].asNumber(1.0)),
                                static_cast<float>(values[1].asNumber(1.0)), static_cast<float>(values[2].asNumber(1.0))};
                        }
                        const std::string jName = nObj.get("name")
                            ? nObj.get("name")->asString("Joint_" + std::to_string(nodeIdx))
                            : "Joint_" + std::to_string(nodeIdx);
                        const auto jIdx = builder.addJoint(jName, parentJoint, tx);
                        nodeToJoint[nodeIdx] = jIdx;
                        if (const auto bid = matchCanonicalBoneByName(jName); bid != uvw::avatar::kInvalidBoneID)
                            builder.bindCanonicalBone(bid, jIdx);
                        progressed = true;
                    }
                    if (!progressed) break;
                    remaining = std::move(nextRemaining);
                }
            }
        }
    }

    // Meshes & Skinning
    if (const auto* meshes = root.get("meshes"); meshes && meshes->isArray()) {
        std::uint32_t meshCounter = 0;
        for (const auto& m : std::get<JsonArray>(meshes->data)) {
            const auto* prims = m.get("primitives");
            if (!prims || !prims->isArray()) continue;
            for (const auto& prim : std::get<JsonArray>(prims->data)) {
                const auto* attrs = prim.get("attributes");
                if (!attrs || !attrs->isObject()) continue;
                const auto* posAccNode = attrs->get("POSITION");
                if (!posAccNode) continue;

                const auto posSlice = resolveAccessor(root, binChunk, posAccNode->asInt(-1));
                if (!posSlice || posSlice->count == 0) continue;

                uvw::asset::MeshData meshData;
                meshData.name = m.get("name") ? m.get("name")->asString("GlbMesh") : "GlbMesh";
                meshData.positions.resize(posSlice->count);
                for (std::size_t i = 0; i < posSlice->count; ++i) {
                    const auto* p = posSlice->ptr + i * posSlice->stride;
                    meshData.positions[i] = {readFloat(p), readFloat(p + 4), readFloat(p + 8)};
                }

                if (const auto* nNode = attrs->get("NORMAL")) {
                    if (const auto nSlice = resolveAccessor(root, binChunk, nNode->asInt(-1));
                        nSlice && nSlice->count == posSlice->count) {
                        meshData.normals.resize(nSlice->count);
                        for (std::size_t i = 0; i < nSlice->count; ++i) {
                            const auto* p = nSlice->ptr + i * nSlice->stride;
                            meshData.normals[i] = {readFloat(p), readFloat(p + 4), readFloat(p + 8)};
                        }
                    }
                }
                if (const auto* uvNode = attrs->get("TEXCOORD_0")) {
                    if (const auto uvSlice = resolveAccessor(root, binChunk, uvNode->asInt(-1));
                        uvSlice && uvSlice->count == posSlice->count) {
                        meshData.texCoords0.resize(uvSlice->count);
                        for (std::size_t i = 0; i < uvSlice->count; ++i) {
                            const auto* p = uvSlice->ptr + i * uvSlice->stride;
                            meshData.texCoords0[i] = {readFloat(p), readFloat(p + 4)};
                        }
                    }
                }

                if (const auto* idxNode = prim.get("indices")) {
                    if (const auto iSlice = resolveAccessor(root, binChunk, idxNode->asInt(-1))) {
                        meshData.indices.resize(iSlice->count);
                        for (std::size_t i = 0; i < iSlice->count; ++i) {
                            const auto* p = iSlice->ptr + i * iSlice->stride;
                            if (iSlice->componentType == 5123) {
                                meshData.indices[i] = static_cast<std::uint32_t>(p[0]) | (static_cast<std::uint32_t>(p[1]) << 8u);
                            } else if (iSlice->componentType == 5125) {
                                meshData.indices[i] = readU32LE(p);
                            } else if (iSlice->componentType == 5121) {
                                meshData.indices[i] = p[0];
                            }
                        }
                    }
                } else {
                    meshData.indices.resize(posSlice->count);
                    for (std::size_t i = 0; i < posSlice->count; ++i) {
                        meshData.indices[i] = static_cast<std::uint32_t>(i);
                    }
                }

                const auto matIdx = static_cast<std::uint32_t>(prim.get("material") ? prim.get("material")->asInt(0) : 0);
                meshData.submeshes.push_back(uvw::asset::SubmeshRange{0, static_cast<std::uint32_t>(meshData.indices.size()), matIdx});

                // Skinning (JOINTS_0 + WEIGHTS_0)
                if (!skinJointNodes.empty()) {
                    const auto* jNode = attrs->get("JOINTS_0");
                    const auto* wNode = attrs->get("WEIGHTS_0");
                    if (jNode && wNode) {
                        const auto jSlice = resolveAccessor(root, binChunk, jNode->asInt(-1));
                        const auto wSlice = resolveAccessor(root, binChunk, wNode->asInt(-1));
                        if (jSlice && wSlice && jSlice->count == posSlice->count && wSlice->count == posSlice->count) {
                            uvw::asset::SkinningData skin;
                            skin.meshIndex = meshCounter;
                            for (std::size_t v = 0; v < posSlice->count; ++v) {
                                const auto* jp = jSlice->ptr + v * jSlice->stride;
                                const auto* wp = wSlice->ptr + v * wSlice->stride;
                                uvw::asset::SkinInfluence infs[4]{};
                                std::size_t count = 0;
                                float sum = 0.0f;
                                for (int k = 0; k < 4; ++k) {
                                    std::uint32_t rawJ = 0;
                                    if (jSlice->componentType == 5121) rawJ = jp[k];
                                    else if (jSlice->componentType == 5123) rawJ = static_cast<std::uint32_t>(jp[k * 2]) | (static_cast<std::uint32_t>(jp[k * 2 + 1]) << 8u);
                                    const float w = readFloat(wp + k * 4);
                                    if (w > 1e-5f && rawJ < skinJointNodes.size()) {
                                        if (auto jt = nodeToJoint.find(skinJointNodes[rawJ]); jt != nodeToJoint.end()) {
                                            infs[count++] = uvw::asset::SkinInfluence{jt->second, w};
                                            sum += w;
                                        }
                                    }
                                }
                                if (count > 0 && sum > 1e-5f) {
                                    for (std::size_t c = 0; c < count; ++c) infs[c].weight /= sum;
                                    skin.addVertexInfluences(std::span<const uvw::asset::SkinInfluence>(infs, count));
                                } else {
                                    const uvw::asset::SkinInfluence fallback[1] = {{0, 1.0f}};
                                    skin.addVertexInfluences(fallback);
                                }
                            }
                            builder.addSkinning(std::move(skin));
                        }
                    }
                }

                builder.addMesh(std::move(meshData));
                ++meshCounter;
            }
        }
    }

    ImportResult result = builder.build();
    result.diagnostics.insert(result.diagnostics.end(),
        std::make_move_iterator(sourceProfileDiagnostics.begin()),
        std::make_move_iterator(sourceProfileDiagnostics.end()));
    if (result.success) {
        result.sourceSkeleton = std::move(sourceSkeleton);
        auto animationResult = detail::decodeGlbAnimations(glbBytes);
        result.animations = std::move(animationResult.clips);
        result.diagnostics.insert(
            result.diagnostics.end(),
            std::make_move_iterator(animationResult.diagnostics.begin()),
            std::make_move_iterator(animationResult.diagnostics.end()));
    }
    return result;
}

ImportResult GlbImporter::importFromFile(const std::filesystem::path& filePath) const {
    std::ifstream ifs(filePath, std::ios::binary);
    if (!ifs.is_open()) {
        ImportResult fail;
        fail.diagnostics.push_back(ImportDiagnostic{DiagnosticSeverity::Error, "GLB-OPEN-FAIL", "Failed to open GLB file: " + filePath.string()});
        return fail;
    }
    const std::vector<std::uint8_t> bytes((std::istreambuf_iterator<char>(ifs)), std::istreambuf_iterator<char>());
    return importFromBytes(bytes);
}

} // namespace uvw::import
