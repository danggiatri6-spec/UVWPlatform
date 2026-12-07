#include "uvw/import/GlbVrmImporter.hpp"

#include <algorithm>
#include <array>
#include <cctype>
#include <cmath>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <map>
#include <limits>
#include <optional>
#include <string>
#include <unordered_map>
#include <variant>
#include <vector>

#include "uvw/import/AvatarAssetBuilder.hpp"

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
    bool normalized = false;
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
    const auto viewIdx = acc.get("bufferView") ? acc.get("bufferView")->asInt(-1) : -1;
    if (viewIdx < 0 || static_cast<std::size_t>(viewIdx) >= viewArr.size()) return std::nullopt;

    const auto& bv = viewArr[static_cast<std::size_t>(viewIdx)];
    const auto bufferIndex = bv.get("buffer") ? bv.get("buffer")->asInt(0) : 0;
    const auto bvOffsetValue = bv.get("byteOffset") ? bv.get("byteOffset")->asInt(0) : 0;
    const auto bvLengthValue = bv.get("byteLength") ? bv.get("byteLength")->asInt(-1) : -1;
    const auto accOffsetValue = acc.get("byteOffset") ? acc.get("byteOffset")->asInt(0) : 0;
    const auto countValue = acc.get("count") ? acc.get("count")->asInt(0) : 0;
    const auto strideValue = bv.get("byteStride") ? bv.get("byteStride")->asInt(0) : 0;
    if (bufferIndex != 0 || bvOffsetValue < 0 || bvLengthValue <= 0 ||
        accOffsetValue < 0 || countValue <= 0 || strideValue < 0) {
        return std::nullopt;
    }

    const std::uint64_t bvOffset = static_cast<std::uint64_t>(bvOffsetValue);
    const std::uint64_t bvLength = static_cast<std::uint64_t>(bvLengthValue);
    const std::uint64_t accOffset = static_cast<std::uint64_t>(accOffsetValue);
    if (bvOffset > bin.size() || bvLength > bin.size() - bvOffset || accOffset > bvLength) {
        return std::nullopt;
    }

    AccessorSlice slice;
    slice.count = static_cast<std::size_t>(countValue);
    slice.componentType = static_cast<int>(acc.get("componentType") ? acc.get("componentType")->asInt(0) : 0);
    if (const auto* normalized = acc.get("normalized")) {
        if (const auto* value = std::get_if<bool>(&normalized->data)) slice.normalized = *value;
    }
    slice.type = acc.get("type") ? acc.get("type")->asString() : "";

    std::size_t compBytes = 0;
    if (slice.componentType == 5120 || slice.componentType == 5121) compBytes = 1;
    else if (slice.componentType == 5122 || slice.componentType == 5123) compBytes = 2;
    else if (slice.componentType == 5125 || slice.componentType == 5126) compBytes = 4;
    else return std::nullopt;

    std::size_t numComps = 0;
    if (slice.type == "SCALAR") numComps = 1;
    else if (slice.type == "VEC2") numComps = 2;
    else if (slice.type == "VEC3") numComps = 3;
    else if (slice.type == "VEC4") numComps = 4;
    else if (slice.type == "MAT4") numComps = 16;
    else return std::nullopt;

    const std::uint64_t elemSize = compBytes * numComps;
    const std::uint64_t stride = (strideValue > 0) ? static_cast<std::uint64_t>(strideValue) : elemSize;
    if (stride < elemSize || stride % compBytes != 0 ||
        accOffset > bvLength || elemSize > bvLength - accOffset) {
        return std::nullopt;
    }
    const std::uint64_t availableAfterFirst = bvLength - accOffset - elemSize;
    if (slice.count > 1 && static_cast<std::uint64_t>(slice.count - 1) > availableAfterFirst / stride) {
        return std::nullopt;
    }

    const std::uint64_t totalOffset = bvOffset + accOffset;
    slice.ptr = bin.data() + static_cast<std::size_t>(totalOffset);
    slice.stride = static_cast<std::size_t>(stride);
    return slice;
}

std::optional<std::uint32_t> readUnsignedScalar(
    const std::uint8_t* p, int componentType) noexcept {
    if (componentType == 5121) return static_cast<std::uint32_t>(p[0]);
    if (componentType == 5123) {
        return static_cast<std::uint32_t>(p[0]) |
            (static_cast<std::uint32_t>(p[1]) << 8u);
    }
    if (componentType == 5125) return readU32LE(p);
    return std::nullopt;
}

const JsonNode* firstMetadataValue(
    const JsonNode* primitiveExtras,
    const JsonNode* meshExtras,
    const JsonNode* assetExtras,
    std::string_view key) noexcept {
    if (primitiveExtras) {
        if (const auto* value = primitiveExtras->get(key)) return value;
    }
    if (meshExtras) {
        if (const auto* value = meshExtras->get(key)) return value;
    }
    if (assetExtras) {
        if (const auto* value = assetExtras->get(key)) return value;
    }
    return nullptr;
}

float readFloat(const std::uint8_t* p) noexcept {
    float v = 0.0f;
    std::memcpy(&v, p, sizeof(float));
    return v;
}

std::uint16_t readU16LE(const std::uint8_t* p) noexcept {
    return static_cast<std::uint16_t>(p[0]) |
           static_cast<std::uint16_t>(static_cast<std::uint16_t>(p[1]) << 8u);
}

std::optional<float> readNormalizedFloatComponent(
    const std::uint8_t* p,
    const AccessorSlice& slice) noexcept {
    if (slice.componentType == 5126) return readFloat(p);
    if (slice.componentType == 5121 && slice.normalized) return static_cast<float>(p[0]) / 255.0f;
    if (slice.componentType == 5123 && slice.normalized) return static_cast<float>(readU16LE(p)) / 65535.0f;
    return std::nullopt;
}

std::optional<std::uint32_t> readJointIndex(const std::uint8_t* p, int componentType) noexcept {
    if (componentType == 5121) return static_cast<std::uint32_t>(p[0]);
    if (componentType == 5123) return static_cast<std::uint32_t>(readU16LE(p));
    return std::nullopt;
}

std::optional<float> readSkinWeight(const std::uint8_t* p, const AccessorSlice& slice) noexcept {
    if (slice.componentType == 5126) return readFloat(p);
    if (slice.componentType == 5121 && slice.normalized) return static_cast<float>(p[0]) / 255.0f;
    if (slice.componentType == 5123 && slice.normalized) return static_cast<float>(readU16LE(p)) / 65535.0f;
    return std::nullopt;
}

std::optional<std::vector<std::uint8_t>> decodeBase64DataUri(
    std::string_view uri,
    std::string& mediaType) {
    if (!uri.starts_with("data:")) return std::nullopt;
    const std::size_t comma = uri.find(',');
    if (comma == std::string_view::npos) return std::nullopt;
    const std::string_view header = uri.substr(5, comma - 5);
    if (header.find(";base64") == std::string_view::npos) return std::nullopt;
    const std::size_t semicolon = header.find(';');
    mediaType = std::string(header.substr(0, semicolon));

    static const std::string alphabet =
        "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
    std::array<int, 256> decode{};
    decode.fill(-1);
    for (std::size_t i = 0; i < alphabet.size(); ++i) {
        decode[static_cast<unsigned char>(alphabet[i])] = static_cast<int>(i);
    }

    std::vector<std::uint8_t> bytes;
    std::uint32_t accumulator = 0;
    int bits = -8;
    for (const unsigned char c : uri.substr(comma + 1)) {
        if (c == '=') break;
        const int value = decode[c];
        if (value < 0) return std::nullopt;
        accumulator = (accumulator << 6) | value;
        bits += 6;
        if (bits >= 0) {
            bytes.push_back(static_cast<std::uint8_t>((accumulator >> bits) & 0xFF));
            bits -= 8;
        }
    }
    return bytes;
}

std::string toLowerAscii(std::string_view s) {
    std::string out(s);
    for (char& c : out) {
        c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    }
    return out;
}

bool readExplicitMaterialSemanticRole(
    const JsonNode& material,
    uvw::asset::MaterialSemanticRole& role) {
    using uvw::asset::MaterialSemanticRole;
    role = MaterialSemanticRole::Generic;

    const auto* extras = material.get("extras");
    if (!extras || !extras->isObject()) return true;
    const auto* semantic = extras->get("uvwSemanticRole");
    if (!semantic) return true;
    if (!semantic->isString()) return false;

    const std::string value = semantic->asString();
    if (value == "Generic") role = MaterialSemanticRole::Generic;
    else if (value == "HeadSkin") role = MaterialSemanticRole::HeadSkin;
    else if (value == "BodySkin") role = MaterialSemanticRole::BodySkin;
    else if (value == "Eyes") role = MaterialSemanticRole::Eyes;
    else if (value == "Eyelashes") role = MaterialSemanticRole::Eyelashes;
    else if (value == "Eyebrows") role = MaterialSemanticRole::Eyebrows;
    else if (value == "Teeth") role = MaterialSemanticRole::Teeth;
    else if (value == "Tongue") role = MaterialSemanticRole::Tongue;
    else if (value == "Hair") role = MaterialSemanticRole::Hair;
    else if (value == "Clothing") role = MaterialSemanticRole::Clothing;
    else if (value == "Accessory") role = MaterialSemanticRole::Accessory;
    else return false;
    return true;
}


uvw::avatar::BoneID matchCanonicalBoneByName(std::string_view rawName) noexcept {
    const std::string lower = toLowerAscii(rawName);
    for (const auto& b : uvw::avatar::CanonicalBoneRegistry::allBones()) {
        if (toLowerAscii(b.name) == lower) {
            return b.id;
        }
    }

    // MPFB2 game_engine rig aliases. These are import-time names only:
    // the runtime remains bound to UVW Canonical BoneIDs.
    static const std::unordered_map<std::string, uvw::avatar::BoneID> kMpfb2Aliases{
        {"pelvis", uvw::avatar::CanonicalBones::Hips},
        {"spine_01", uvw::avatar::CanonicalBones::Spine},
        {"spine_02", uvw::avatar::CanonicalBones::Chest},
        {"spine_03", uvw::avatar::CanonicalBones::UpperChest},
        {"neck_01", uvw::avatar::CanonicalBones::Neck},
        {"head", uvw::avatar::CanonicalBones::Head},
        {"clavicle_l", uvw::avatar::CanonicalBones::LeftShoulder},
        {"upperarm_l", uvw::avatar::CanonicalBones::LeftUpperArm},
        {"lowerarm_l", uvw::avatar::CanonicalBones::LeftLowerArm},
        {"hand_l", uvw::avatar::CanonicalBones::LeftHand},
        {"clavicle_r", uvw::avatar::CanonicalBones::RightShoulder},
        {"upperarm_r", uvw::avatar::CanonicalBones::RightUpperArm},
        {"lowerarm_r", uvw::avatar::CanonicalBones::RightLowerArm},
        {"hand_r", uvw::avatar::CanonicalBones::RightHand},
        {"thigh_l", uvw::avatar::CanonicalBones::LeftUpperLeg},
        {"calf_l", uvw::avatar::CanonicalBones::LeftLowerLeg},
        {"foot_l", uvw::avatar::CanonicalBones::LeftFoot},
        {"ball_l", uvw::avatar::CanonicalBones::LeftToes},
        {"thigh_r", uvw::avatar::CanonicalBones::RightUpperLeg},
        {"calf_r", uvw::avatar::CanonicalBones::RightLowerLeg},
        {"foot_r", uvw::avatar::CanonicalBones::RightFoot},
        {"ball_r", uvw::avatar::CanonicalBones::RightToes},
        {"thumb_01_l", uvw::avatar::CanonicalBones::LeftThumbProximal},
        {"thumb_02_l", uvw::avatar::CanonicalBones::LeftThumbIntermediate},
        {"thumb_03_l", uvw::avatar::CanonicalBones::LeftThumbDistal},
        {"index_01_l", uvw::avatar::CanonicalBones::LeftIndexProximal},
        {"index_02_l", uvw::avatar::CanonicalBones::LeftIndexIntermediate},
        {"index_03_l", uvw::avatar::CanonicalBones::LeftIndexDistal},
        {"middle_01_l", uvw::avatar::CanonicalBones::LeftMiddleProximal},
        {"middle_02_l", uvw::avatar::CanonicalBones::LeftMiddleIntermediate},
        {"middle_03_l", uvw::avatar::CanonicalBones::LeftMiddleDistal},
        {"ring_01_l", uvw::avatar::CanonicalBones::LeftRingProximal},
        {"ring_02_l", uvw::avatar::CanonicalBones::LeftRingIntermediate},
        {"ring_03_l", uvw::avatar::CanonicalBones::LeftRingDistal},
        {"pinky_01_l", uvw::avatar::CanonicalBones::LeftLittleProximal},
        {"pinky_02_l", uvw::avatar::CanonicalBones::LeftLittleIntermediate},
        {"pinky_03_l", uvw::avatar::CanonicalBones::LeftLittleDistal},
        {"thumb_01_r", uvw::avatar::CanonicalBones::RightThumbProximal},
        {"thumb_02_r", uvw::avatar::CanonicalBones::RightThumbIntermediate},
        {"thumb_03_r", uvw::avatar::CanonicalBones::RightThumbDistal},
        {"index_01_r", uvw::avatar::CanonicalBones::RightIndexProximal},
        {"index_02_r", uvw::avatar::CanonicalBones::RightIndexIntermediate},
        {"index_03_r", uvw::avatar::CanonicalBones::RightIndexDistal},
        {"middle_01_r", uvw::avatar::CanonicalBones::RightMiddleProximal},
        {"middle_02_r", uvw::avatar::CanonicalBones::RightMiddleIntermediate},
        {"middle_03_r", uvw::avatar::CanonicalBones::RightMiddleDistal},
        {"ring_01_r", uvw::avatar::CanonicalBones::RightRingProximal},
        {"ring_02_r", uvw::avatar::CanonicalBones::RightRingIntermediate},
        {"ring_03_r", uvw::avatar::CanonicalBones::RightRingDistal},
        {"pinky_01_r", uvw::avatar::CanonicalBones::RightLittleProximal},
        {"pinky_02_r", uvw::avatar::CanonicalBones::RightLittleIntermediate},
        {"pinky_03_r", uvw::avatar::CanonicalBones::RightLittleDistal},
    };
    if (const auto it = kMpfb2Aliases.find(lower); it != kMpfb2Aliases.end()) {
        return it->second;
    }
    return uvw::avatar::kInvalidBoneID;
}


bool isIdentityNodeTransform(const JsonNode& node) {
    const auto* matrix = node.get("matrix");
    const bool hasTranslation = node.get("translation") != nullptr;
    const bool hasRotation = node.get("rotation") != nullptr;
    const bool hasScale = node.get("scale") != nullptr;
    if (matrix && (hasTranslation || hasRotation || hasScale)) return false;

    constexpr double epsilon = 1.0e-6;
    if (matrix) {
        if (!matrix->isArray()) return false;
        const auto& values = std::get<JsonArray>(matrix->data);
        if (values.size() != 16) return false;
        for (std::size_t column = 0; column < 4; ++column) {
            for (std::size_t row = 0; row < 4; ++row) {
                const auto& value = values[column * 4 + row];
                if (!value.isNumber()) return false;
                const double expected = column == row ? 1.0 : 0.0;
                if (std::abs(value.asNumber() - expected) > epsilon) return false;
            }
        }
        return true;
    }

    if (const auto* translation = node.get("translation")) {
        if (!translation->isArray()) return false;
        const auto& values = std::get<JsonArray>(translation->data);
        if (values.size() != 3) return false;
        for (const auto& value : values)
            if (!value.isNumber() || std::abs(value.asNumber()) > epsilon) return false;
    }
    if (const auto* rotation = node.get("rotation")) {
        if (!rotation->isArray()) return false;
        const auto& values = std::get<JsonArray>(rotation->data);
        if (values.size() != 4) return false;
        for (const auto& value : values) if (!value.isNumber()) return false;
        if (std::abs(values[0].asNumber()) > epsilon ||
            std::abs(values[1].asNumber()) > epsilon ||
            std::abs(values[2].asNumber()) > epsilon ||
            std::abs(std::abs(values[3].asNumber()) - 1.0) > epsilon) return false;
    }
    if (const auto* scale = node.get("scale")) {
        if (!scale->isArray()) return false;
        const auto& values = std::get<JsonArray>(scale->data);
        if (values.size() != 3) return false;
        for (const auto& value : values)
            if (!value.isNumber() || std::abs(value.asNumber() - 1.0) > epsilon) return false;
    }
    return true;
}

bool validateMeshNodeTransforms(
    const JsonNode& root,
    std::vector<ImportDiagnostic>& diagnostics) {
    const auto* nodesNode = root.get("nodes");
    const auto* meshesNode = root.get("meshes");
    if (!nodesNode) return true;
    if (!nodesNode->isArray()) {
        diagnostics.push_back({DiagnosticSeverity::Error, "GLB-NODE-TRANSFORM-01",
            "The glTF nodes member must be an array."});
        return false;
    }

    const auto& nodes = std::get<JsonArray>(nodesNode->data);
    if (!meshesNode || !meshesNode->isArray()) {
        for (const auto& node : nodes) {
            if (node.get("mesh")) {
                diagnostics.push_back({DiagnosticSeverity::Error, "GLB-NODE-TRANSFORM-01",
                    "A node references a mesh but the glTF meshes member is missing or invalid."});
                return false;
            }
        }
        return true;
    }
    const auto& meshes = std::get<JsonArray>(meshesNode->data);
    std::vector<std::int64_t> parent(nodes.size(), -1);
    std::vector<std::uint32_t> meshInstanceCount(meshes.size(), 0u);

    for (std::size_t parentIndex = 0; parentIndex < nodes.size(); ++parentIndex) {
        const auto* children = nodes[parentIndex].get("children");
        if (!children) continue;
        if (!children->isArray()) {
            diagnostics.push_back({DiagnosticSeverity::Error, "GLB-NODE-TRANSFORM-01",
                "Node children must be an array."});
            return false;
        }
        for (const auto& childNode : std::get<JsonArray>(children->data)) {
            if (!childNode.isNumber()) {
                diagnostics.push_back({DiagnosticSeverity::Error, "GLB-NODE-TRANSFORM-01",
                    "Node child index must be an integer."});
                return false;
            }
            const auto child = childNode.asInt(-1);
            if (child < 0 || static_cast<std::size_t>(child) >= nodes.size() ||
                static_cast<double>(child) != childNode.asNumber() ||
                parent[static_cast<std::size_t>(child)] != -1) {
                diagnostics.push_back({DiagnosticSeverity::Error, "GLB-NODE-TRANSFORM-01",
                    "Node hierarchy contains an invalid child index or multiple parents."});
                return false;
            }
            parent[static_cast<std::size_t>(child)] = static_cast<std::int64_t>(parentIndex);
        }
    }

    for (std::size_t nodeIndex = 0; nodeIndex < nodes.size(); ++nodeIndex) {
        const auto* meshNode = nodes[nodeIndex].get("mesh");
        if (!meshNode) continue;
        if (!meshNode->isNumber()) {
            diagnostics.push_back({DiagnosticSeverity::Error, "GLB-NODE-TRANSFORM-01",
                "Node mesh index must be an integer."});
            return false;
        }
        const auto meshIndex = meshNode->asInt(-1);
        if (meshIndex < 0 || static_cast<std::size_t>(meshIndex) >= meshes.size() ||
            static_cast<double>(meshIndex) != meshNode->asNumber()) {
            diagnostics.push_back({DiagnosticSeverity::Error, "GLB-NODE-TRANSFORM-01",
                "Node references an invalid mesh index."});
            return false;
        }
        if (++meshInstanceCount[static_cast<std::size_t>(meshIndex)] > 1u) {
            diagnostics.push_back({DiagnosticSeverity::Error, "GLB-NODE-TRANSFORM-02",
                "A glTF mesh referenced by multiple nodes is unsupported by the current one-mesh-per-source-primitive AvatarAsset importer."});
            return false;
        }

        std::vector<bool> visited(nodes.size(), false);
        std::int64_t current = static_cast<std::int64_t>(nodeIndex);
        while (current >= 0) {
            const auto index = static_cast<std::size_t>(current);
            if (visited[index]) {
                diagnostics.push_back({DiagnosticSeverity::Error, "GLB-NODE-TRANSFORM-01",
                    "Node hierarchy contains a cycle."});
                return false;
            }
            visited[index] = true;
            if (!isIdentityNodeTransform(nodes[index])) {
                diagnostics.push_back({DiagnosticSeverity::Error, "GLB-NODE-TRANSFORM-03",
                    "Non-identity transform found on a mesh node or its ancestor. Mesh node transforms are not baked into AvatarAsset geometry; apply transforms before export."});
                return false;
            }
            current = parent[index];
        }
    }
    return true;
}

} // namespace

ImportResult GlbVrmImporter::importFromMemory(std::string_view glbBytes) const {
    return importFromBytes(std::span<const std::uint8_t>(
        reinterpret_cast<const std::uint8_t*>(glbBytes.data()), glbBytes.size()));
}

ImportResult GlbVrmImporter::importFromBytes(std::span<const std::uint8_t> glbBytes) const {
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

    const bool isVrm = root.get("extensions") &&
        (root.get("extensions")->get("VRM") || root.get("extensions")->get("VRMC_vrm"));

    if (!validateMeshNodeTransforms(root, fail.diagnostics)) return fail;

    AvatarAssetBuilder builder;
    builder.setOrigin(uvw::asset::AvatarOrigin::ImportedExternal);
    builder.setIdentity(uvw::asset::AssetIdentity{"00000000-0000-4000-8000-0000000000f2", "1.0.0", "1.0.0", "1.0.0"});
    builder.setMetadata(uvw::asset::AssetMetadata{isVrm ? "ImportedVRM" : "ImportedGLB", "External", "", {isVrm ? "vrm" : "gltf"}});
    builder.setSourceProvenance(uvw::asset::SourceProvenance{isVrm ? "vrm" : "gltf", "2.0", {}});

    // Import embedded and external image resources before materials so texture references
    // can be resolved to stable AvatarAsset resource IDs.
    std::vector<std::string> imageResourceIds;
    if (const auto* images = root.get("images"); images && images->isArray()) {
        const auto* bufferViews = root.get("bufferViews");
        const JsonArray* viewArray = (bufferViews && bufferViews->isArray())
            ? &std::get<JsonArray>(bufferViews->data) : nullptr;
        const auto& imageArray = std::get<JsonArray>(images->data);
        imageResourceIds.resize(imageArray.size());
        for (std::size_t imageIndex = 0; imageIndex < imageArray.size(); ++imageIndex) {
            const auto& imageNode = imageArray[imageIndex];
            uvw::asset::ResourceRef resource;
            resource.resourceId = "glb.image." + std::to_string(imageIndex);
            resource.uri = "embedded://glb/image/" + std::to_string(imageIndex);
            if (const auto* mime = imageNode.get("mimeType")) {
                resource.mediaType = mime->asString();
            }

            bool usable = false;
            if (const auto* viewNode = imageNode.get("bufferView");
                viewNode && viewArray) {
                const auto viewIndex = viewNode->asInt(-1);
                if (viewIndex >= 0 && static_cast<std::size_t>(viewIndex) < viewArray->size()) {
                    const auto& view = (*viewArray)[static_cast<std::size_t>(viewIndex)];
                    const auto bufferIndex = view.get("buffer") ? view.get("buffer")->asInt(0) : 0;
                    const auto byteOffset = view.get("byteOffset") ? view.get("byteOffset")->asInt(0) : 0;
                    const auto byteLength = view.get("byteLength") ? view.get("byteLength")->asInt(0) : 0;
                    if (bufferIndex == 0 && byteOffset >= 0 && byteLength > 0 &&
                        static_cast<std::uint64_t>(byteOffset) + static_cast<std::uint64_t>(byteLength) <= binChunk.size()) {
                        const auto begin = binChunk.begin() + byteOffset;
                        resource.embeddedData.assign(begin, begin + byteLength);
                        resource.byteLength = resource.embeddedData.size();
                        usable = true;
                    }
                }
            } else if (const auto* uriNode = imageNode.get("uri")) {
                const std::string uri = uriNode->asString();
                std::string dataMediaType;
                if (auto decoded = decodeBase64DataUri(uri, dataMediaType)) {
                    resource.embeddedData = std::move(*decoded);
                    resource.byteLength = resource.embeddedData.size();
                    if (!dataMediaType.empty()) resource.mediaType = std::move(dataMediaType);
                    usable = !resource.embeddedData.empty();
                } else {
                    // Keep external URIs (and unsupported non-base64 data URIs) intact for
                    // resolution by the asset resource layer.
                    resource.uri = uri;
                    usable = !uri.empty();
                }
            }
            if (usable) {
                imageResourceIds[imageIndex] = resource.resourceId;
                builder.addResource(std::move(resource));
            }
        }
    }

    std::vector<std::int64_t> textureImageSources;
    if (const auto* textures = root.get("textures"); textures && textures->isArray()) {
        const auto& textureArray = std::get<JsonArray>(textures->data);
        textureImageSources.reserve(textureArray.size());
        for (const auto& texture : textureArray) {
            const auto* source = texture.get("source");
            textureImageSources.push_back(source ? source->asInt(-1) : -1);
        }
    }

    const auto bindTexture = [&](const JsonNode* textureInfo, uvw::asset::TextureRef& target) {
        if (!textureInfo || !textureInfo->isObject()) return;
        const auto* indexNode = textureInfo->get("index");
        if (!indexNode) return;
        const auto textureIndex = indexNode->asInt(-1);
        if (textureIndex < 0 || static_cast<std::size_t>(textureIndex) >= textureImageSources.size()) return;
        const auto imageIndex = textureImageSources[static_cast<std::size_t>(textureIndex)];
        if (imageIndex < 0 || static_cast<std::size_t>(imageIndex) >= imageResourceIds.size()) return;
        const auto& resourceId = imageResourceIds[static_cast<std::size_t>(imageIndex)];
        if (resourceId.empty()) return;
        target.resourceId = resourceId;
        if (const auto* texCoord = textureInfo->get("texCoord")) {
            const auto set = texCoord->asInt(0);
            if (set >= 0) target.texCoordSet = static_cast<std::uint32_t>(set);
        }
    };

    // Materials
    if (const auto* mats = root.get("materials"); mats && mats->isArray()) {
        for (const auto& m : std::get<JsonArray>(mats->data)) {
            uvw::asset::MaterialData mat;
            mat.name = m.get("name") ? m.get("name")->asString("GlbMaterial") : "GlbMaterial";
            if (!readExplicitMaterialSemanticRole(m, mat.semanticRole)) {
                fail.diagnostics.push_back(ImportDiagnostic{DiagnosticSeverity::Error,
                    "GLB-MATERIAL-SEMANTIC-01",
                    "material.extras.uvwSemanticRole must be a supported UVW semantic-role string."});
                return fail;
            }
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
                bindTexture(pbr->get("baseColorTexture"), mat.baseColorTexture);
                bindTexture(pbr->get("metallicRoughnessTexture"), mat.metallicRoughnessTexture);
            }
            if (const auto* emissive = m.get("emissiveFactor"); emissive && emissive->isArray()) {
                const auto& values = std::get<JsonArray>(emissive->data);
                if (values.size() >= 3) {
                    mat.emissiveFactor = glm::vec3(
                        static_cast<float>(values[0].asNumber()),
                        static_cast<float>(values[1].asNumber()),
                        static_cast<float>(values[2].asNumber()));
                }
            }
            bindTexture(m.get("normalTexture"), mat.normalTexture);
            bindTexture(m.get("occlusionTexture"), mat.occlusionTexture);
            bindTexture(m.get("emissiveTexture"), mat.emissiveTexture);
            if (const auto* normal = m.get("normalTexture"); normal && normal->get("scale")) {
                mat.normalScale = static_cast<float>(normal->get("scale")->asNumber(1.0));
            }
            if (const auto* occlusion = m.get("occlusionTexture"); occlusion && occlusion->get("strength")) {
                mat.occlusionStrength = static_cast<float>(occlusion->get("strength")->asNumber(1.0));
            }
            if (const auto* alpha = m.get("alphaMode")) {
                const std::string mode = alpha->asString("OPAQUE");
                if (mode == "MASK") mat.alphaMode = uvw::asset::AlphaMode::Mask;
                else if (mode == "BLEND") mat.alphaMode = uvw::asset::AlphaMode::Blend;
            }
            if (const auto* cutoff = m.get("alphaCutoff")) mat.alphaCutoff = static_cast<float>(cutoff->asNumber(0.5));
            if (const auto* sided = m.get("doubleSided")) {
                if (const auto* value = std::get_if<bool>(&sided->data)) mat.doubleSided = *value;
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
    if (const auto* skins = root.get("skins"); skins && skins->isArray() && !std::get<JsonArray>(skins->data).empty()) {
        const auto& skin0 = std::get<JsonArray>(skins->data)[0];
        if (const auto* jointsNode = skin0.get("joints"); jointsNode && jointsNode->isArray()) {
            for (const auto& jn : std::get<JsonArray>(jointsNode->data)) {
                skinJointNodes.push_back(jn.asInt(-1));
            }
        }
    }

    if (!skinJointNodes.empty()) {
        if (const auto* nodes = root.get("nodes"); nodes && nodes->isArray()) {
            const auto& nodeArr = std::get<JsonArray>(nodes->data);
            std::unordered_map<std::int64_t, std::int64_t> parentNodeMap;
            for (std::size_t ni = 0; ni < nodeArr.size(); ++ni) {
                if (const auto* ch = nodeArr[ni].get("children"); ch && ch->isArray()) {
                    for (const auto& c : std::get<JsonArray>(ch->data)) {
                        parentNodeMap[c.asInt(-1)] = static_cast<std::int64_t>(ni);
                    }
                }
            }
            // Add joints in topological order (parents before children)
            std::vector<std::int64_t> remaining = skinJointNodes;
            while (!remaining.empty()) {
                bool progressed = false;
                std::vector<std::int64_t> nextRemaining;
                for (const auto nodeIdx : remaining) {
                    if (nodeIdx < 0 || static_cast<std::size_t>(nodeIdx) >= nodeArr.size()) continue;
                    const auto pIt = parentNodeMap.find(nodeIdx);
                    const bool parentIsSkinJoint = (pIt != parentNodeMap.end()) &&
                        (std::find(skinJointNodes.begin(), skinJointNodes.end(), pIt->second) != skinJointNodes.end());
                    uvw::avatar::JointIndex parentJoint = uvw::avatar::kInvalidJointIndex;
                    if (parentIsSkinJoint) {
                        auto jIt = nodeToJoint.find(pIt->second);
                        if (jIt == nodeToJoint.end()) {
                            nextRemaining.push_back(nodeIdx);
                            continue;
                        }
                        parentJoint = jIt->second;
                    }

                    const auto& nObj = nodeArr[static_cast<std::size_t>(nodeIdx)];
                    uvw::avatar::Transform tx;
                    if (const auto* tr = nObj.get("translation"); tr && tr->isArray()) {
                        const auto& a = std::get<JsonArray>(tr->data);
                        if (a.size() >= 3) tx.translation = {static_cast<float>(a[0].asNumber()), static_cast<float>(a[1].asNumber()), static_cast<float>(a[2].asNumber())};
                    }
                    if (const auto* rt = nObj.get("rotation"); rt && rt->isArray()) {
                        const auto& a = std::get<JsonArray>(rt->data);
                        if (a.size() >= 4) tx.rotation = glm::normalize(glm::quat(static_cast<float>(a[3].asNumber(1.0)), static_cast<float>(a[0].asNumber()), static_cast<float>(a[1].asNumber()), static_cast<float>(a[2].asNumber())));
                    }
                    if (const auto* sc = nObj.get("scale"); sc && sc->isArray()) {
                        const auto& a = std::get<JsonArray>(sc->data);
                        if (a.size() >= 3) tx.scale = {static_cast<float>(a[0].asNumber(1.0)), static_cast<float>(a[1].asNumber(1.0)), static_cast<float>(a[2].asNumber(1.0))};
                    }
                    const std::string jName = nObj.get("name") ? nObj.get("name")->asString("Joint_" + std::to_string(nodeIdx)) : ("Joint_" + std::to_string(nodeIdx));
                    const uvw::avatar::JointIndex jIdx = builder.addJoint(jName, parentJoint, tx);
                    nodeToJoint[nodeIdx] = jIdx;
                    if (const auto bid = matchCanonicalBoneByName(jName); bid != uvw::avatar::kInvalidBoneID) {
                        builder.bindCanonicalBone(bid, jIdx);
                    }
                    progressed = true;
                }
                if (!progressed) break;
                remaining = std::move(nextRemaining);
            }
        }
    }

    // Preserve the glTF skin's inverse bind matrices in UVW JointIndex order.
    // They are skin-specific and must not be conflated with the canonical reference pose.
    std::vector<glm::mat4> skinInverseBindMatrices;
    if (!skinJointNodes.empty()) {
        if (const auto* skins = root.get("skins"); skins && skins->isArray() && !std::get<JsonArray>(skins->data).empty()) {
            const auto& skin0 = std::get<JsonArray>(skins->data)[0];
            if (const auto* ibmNode = skin0.get("inverseBindMatrices")) {
                const auto ibmSlice = resolveAccessor(root, binChunk, ibmNode->asInt(-1));
                if (ibmSlice && ibmSlice->componentType == 5126 && ibmSlice->type == "MAT4" &&
                    ibmSlice->count == skinJointNodes.size() && nodeToJoint.size() == skinJointNodes.size()) {
                    skinInverseBindMatrices.assign(nodeToJoint.size(), glm::mat4(1.0f));
                    bool complete = true;
                    for (std::size_t sourceJoint = 0; sourceJoint < skinJointNodes.size(); ++sourceJoint) {
                        const auto jointIt = nodeToJoint.find(skinJointNodes[sourceJoint]);
                        if (jointIt == nodeToJoint.end() || jointIt->second < 0 ||
                            static_cast<std::size_t>(jointIt->second) >= skinInverseBindMatrices.size()) {
                            complete = false;
                            break;
                        }
                        const auto* matrixBytes = ibmSlice->ptr + sourceJoint * ibmSlice->stride;
                        glm::mat4 matrix(1.0f);
                        for (int col = 0; col < 4; ++col) {
                            for (int row = 0; row < 4; ++row) {
                                matrix[col][row] = readFloat(matrixBytes + (col * 4 + row) * sizeof(float));
                            }
                        }
                        skinInverseBindMatrices[static_cast<std::size_t>(jointIt->second)] = matrix;
                    }
                    if (!complete) skinInverseBindMatrices.clear();
                }
            }
        }
    }
    if (!skinInverseBindMatrices.empty()) {
        builder.setInverseBindMatrices(skinInverseBindMatrices);
    }

    // Meshes & Skinning
    if (const auto* meshes = root.get("meshes"); meshes && meshes->isArray()) {
        std::uint32_t meshCounter = 0;
        std::size_t sourceMeshIndex = 0;
        for (const auto& m : std::get<JsonArray>(meshes->data)) {
            const std::size_t currentSourceMeshIndex = sourceMeshIndex++;
            const auto* prims = m.get("primitives");
            if (!prims || !prims->isArray()) continue;
            for (const auto& prim : std::get<JsonArray>(prims->data)) {
                const auto* attrs = prim.get("attributes");
                if (!attrs || !attrs->isObject()) continue;
                const auto* posAccNode = attrs->get("POSITION");
                if (!posAccNode) continue;

                const auto posSlice = resolveAccessor(root, binChunk, posAccNode->asInt(-1));
                if (!posSlice || posSlice->count == 0 || posSlice->componentType != 5126 || posSlice->type != "VEC3") continue;

                uvw::asset::MeshData meshData;
                meshData.name = m.get("name") ? m.get("name")->asString("GlbMesh") : "GlbMesh";

                // UVW source topology metadata is deliberately separate from the imported
                // primitive's local index topology and from the runtime topology fingerprint.
                const JsonNode* primitiveExtras = prim.get("extras");
                const JsonNode* meshExtras = m.get("extras");
                const JsonNode* assetNode = root.get("asset");
                const JsonNode* assetExtras = assetNode ? assetNode->get("extras") : nullptr;
                if (const auto* topology = firstMetadataValue(
                        primitiveExtras, meshExtras, assetExtras, "uvwSourceTopology")) {
                    meshData.sourceTopologyId = topology->asString();
                }
                if (const auto* topologyVersion = firstMetadataValue(
                        primitiveExtras, meshExtras, assetExtras, "uvwSourceTopologyVersion")) {
                    meshData.sourceTopologyVersion = topologyVersion->asString();
                }
                if (const auto* sourceCount = firstMetadataValue(
                        primitiveExtras, meshExtras, assetExtras, "uvwSourceVertexCount")) {
                    const double rawCount = sourceCount->asNumber(-1.0);
                    const auto count = sourceCount->asInt(0);
                    if (!sourceCount->isNumber() || rawCount != static_cast<double>(count) ||
                        count <= 0 || count > static_cast<std::int64_t>(std::numeric_limits<std::uint32_t>::max())) {
                        fail.diagnostics.push_back(ImportDiagnostic{DiagnosticSeverity::Error, "GLB-UVW-TOPO-01",
                            "Invalid uvwSourceVertexCount metadata."});
                        return fail;
                    }
                    meshData.sourceVertexCount = static_cast<std::uint32_t>(count);
                }
                if (const auto* sourceIdNode = attrs->get("_UVW_SOURCE_VERTEX_ID")) {
                    const auto sourceIdSlice = resolveAccessor(root, binChunk, sourceIdNode->asInt(-1));
                    if (!sourceIdSlice || sourceIdSlice->count != posSlice->count ||
                        sourceIdSlice->type != "SCALAR" || sourceIdSlice->normalized ||
                        (sourceIdSlice->componentType != 5121 &&
                         sourceIdSlice->componentType != 5123 &&
                         sourceIdSlice->componentType != 5125)) {
                        fail.diagnostics.push_back(ImportDiagnostic{DiagnosticSeverity::Error, "GLB-UVW-TOPO-02",
                            "_UVW_SOURCE_VERTEX_ID must be an unnormalized unsigned-integer SCALAR accessor matching POSITION count."});
                        return fail;
                    }
                    meshData.sourceVertexIndices.reserve(sourceIdSlice->count);
                    for (std::size_t vertex = 0; vertex < sourceIdSlice->count; ++vertex) {
                        const auto sourceId = readUnsignedScalar(
                            sourceIdSlice->ptr + vertex * sourceIdSlice->stride,
                            sourceIdSlice->componentType);
                        if (!sourceId) {
                            fail.diagnostics.push_back(ImportDiagnostic{DiagnosticSeverity::Error, "GLB-UVW-TOPO-03",
                                "Failed to decode _UVW_SOURCE_VERTEX_ID."});
                            return fail;
                        }
                        meshData.sourceVertexIndices.push_back(*sourceId);
                    }
                    for (const auto sourceId : meshData.sourceVertexIndices) {
                        if (sourceId >= meshData.sourceVertexCount) {
                            fail.diagnostics.push_back(ImportDiagnostic{DiagnosticSeverity::Error, "GLB-UVW-TOPO-04",
                                "_UVW_SOURCE_VERTEX_ID contains an index outside uvwSourceVertexCount."});
                            return fail;
                        }
                    }
                } else if (!meshData.sourceTopologyId.empty()) {
                    // Topology identity without the vertex correspondence is insufficient
                    // for source-indexed clothing fitting; keep identity but do not guess.
                }
                meshData.positions.resize(posSlice->count);
                for (std::size_t i = 0; i < posSlice->count; ++i) {
                    const auto* p = posSlice->ptr + i * posSlice->stride;
                    meshData.positions[i] = {readFloat(p), readFloat(p + 4), readFloat(p + 8)};
                }

                if (const auto* nNode = attrs->get("NORMAL")) {
                    if (const auto nSlice = resolveAccessor(root, binChunk, nNode->asInt(-1));
                        nSlice && nSlice->count == posSlice->count && nSlice->componentType == 5126 && nSlice->type == "VEC3") {
                        meshData.normals.resize(nSlice->count);
                        for (std::size_t i = 0; i < nSlice->count; ++i) {
                            const auto* p = nSlice->ptr + i * nSlice->stride;
                            meshData.normals[i] = {readFloat(p), readFloat(p + 4), readFloat(p + 8)};
                        }
                    }
                }
                if (const auto* tangentNode = attrs->get("TANGENT")) {
                    if (const auto tangentSlice = resolveAccessor(root, binChunk, tangentNode->asInt(-1));
                        tangentSlice && tangentSlice->count == posSlice->count &&
                        tangentSlice->componentType == 5126 && tangentSlice->type == "VEC4") {
                        meshData.tangents.resize(tangentSlice->count);
                        for (std::size_t i = 0; i < tangentSlice->count; ++i) {
                            const auto* p = tangentSlice->ptr + i * tangentSlice->stride;
                            meshData.tangents[i] = {readFloat(p), readFloat(p + 4), readFloat(p + 8), readFloat(p + 12)};
                        }
                    }
                }

                if (const auto* uvNode = attrs->get("TEXCOORD_0")) {
                    if (const auto uvSlice = resolveAccessor(root, binChunk, uvNode->asInt(-1));
                        uvSlice && uvSlice->count == posSlice->count && uvSlice->type == "VEC2") {
                        meshData.texCoords0.resize(uvSlice->count);
                        const std::size_t componentBytes = (uvSlice->componentType == 5121) ? 1u :
                            ((uvSlice->componentType == 5123) ? 2u : 4u);
                        bool validUv = true;
                        for (std::size_t i = 0; i < uvSlice->count; ++i) {
                            const auto* p = uvSlice->ptr + i * uvSlice->stride;
                            const auto u = readNormalizedFloatComponent(p, *uvSlice);
                            const auto v = readNormalizedFloatComponent(p + componentBytes, *uvSlice);
                            if (!u || !v) { validUv = false; break; }
                            meshData.texCoords0[i] = {*u, *v};
                        }
                        if (!validUv) meshData.texCoords0.clear();
                    }
                }
                if (const auto* uvNode = attrs->get("TEXCOORD_1")) {
                    if (const auto uvSlice = resolveAccessor(root, binChunk, uvNode->asInt(-1));
                        uvSlice && uvSlice->count == posSlice->count && uvSlice->type == "VEC2") {
                        meshData.texCoords1.resize(uvSlice->count);
                        const std::size_t componentBytes = (uvSlice->componentType == 5121) ? 1u :
                            ((uvSlice->componentType == 5123) ? 2u : 4u);
                        bool validUv = true;
                        for (std::size_t i = 0; i < uvSlice->count; ++i) {
                            const auto* p = uvSlice->ptr + i * uvSlice->stride;
                            const auto u = readNormalizedFloatComponent(p, *uvSlice);
                            const auto v = readNormalizedFloatComponent(p + componentBytes, *uvSlice);
                            if (!u || !v) { validUv = false; break; }
                            meshData.texCoords1[i] = {*u, *v};
                        }
                        if (!validUv) meshData.texCoords1.clear();
                    }
                }
                if (const auto* uvNode = attrs->get("TEXCOORD_2")) {
                    if (const auto uvSlice = resolveAccessor(root, binChunk, uvNode->asInt(-1));
                        uvSlice && uvSlice->count == posSlice->count && uvSlice->type == "VEC2") {
                        meshData.texCoords2.resize(uvSlice->count);
                        const std::size_t componentBytes = (uvSlice->componentType == 5121) ? 1u :
                            ((uvSlice->componentType == 5123) ? 2u : 4u);
                        bool validUv = true;
                        for (std::size_t i = 0; i < uvSlice->count; ++i) {
                            const auto* p = uvSlice->ptr + i * uvSlice->stride;
                            const auto u = readNormalizedFloatComponent(p, *uvSlice);
                            const auto v = readNormalizedFloatComponent(p + componentBytes, *uvSlice);
                            if (!u || !v) { validUv = false; break; }
                            meshData.texCoords2[i] = {*u, *v};
                        }
                        if (!validUv) meshData.texCoords2.clear();
                    }
                }

                if (const auto* idxNode = prim.get("indices")) {
                    if (const auto iSlice = resolveAccessor(root, binChunk, idxNode->asInt(-1));
                        iSlice && iSlice->type == "SCALAR" &&
                        (iSlice->componentType == 5121 || iSlice->componentType == 5123 || iSlice->componentType == 5125)) {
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

                // glTF permits two VEC4 joint/weight sets (up to eight influences per vertex).
                if (!skinJointNodes.empty()) {
                    std::array<std::optional<AccessorSlice>, 2> jointSlices;
                    std::array<std::optional<AccessorSlice>, 2> weightSlices;
                    bool hasUsableSet = false;
                    for (int set = 0; set < 2; ++set) {
                        const std::string jointSemantic = "JOINTS_" + std::to_string(set);
                        const std::string weightSemantic = "WEIGHTS_" + std::to_string(set);
                        const auto* jointNode = attrs->get(jointSemantic);
                        const auto* weightNode = attrs->get(weightSemantic);
                        if (!jointNode || !weightNode) continue;
                        jointSlices[set] = resolveAccessor(root, binChunk, jointNode->asInt(-1));
                        weightSlices[set] = resolveAccessor(root, binChunk, weightNode->asInt(-1));
                        if (!jointSlices[set] || !weightSlices[set]) continue;
                        const auto& js = *jointSlices[set];
                        const auto& ws = *weightSlices[set];
                        const bool jointTypeValid = (js.componentType == 5121 || js.componentType == 5123) &&
                            js.type == "VEC4" && !js.normalized;
                        const bool weightTypeValid = (ws.componentType == 5126 ||
                            ((ws.componentType == 5121 || ws.componentType == 5123) && ws.normalized)) &&
                            ws.type == "VEC4";
                        if (js.count != posSlice->count || ws.count != posSlice->count ||
                            !jointTypeValid || !weightTypeValid) {
                            jointSlices[set].reset();
                            weightSlices[set].reset();
                            continue;
                        }
                        hasUsableSet = true;
                    }
                    if (hasUsableSet) {
                        uvw::asset::SkinningData skin;
                        skin.meshIndex = meshCounter;
                        skin.inverseBindMatrices = skinInverseBindMatrices;
                        for (std::size_t v = 0; v < posSlice->count; ++v) {
                            std::vector<uvw::asset::SkinInfluence> influences;
                            influences.reserve(8);
                            float sum = 0.0f;
                            for (int set = 0; set < 2; ++set) {
                                if (!jointSlices[set] || !weightSlices[set]) continue;
                                const auto& js = *jointSlices[set];
                                const auto& ws = *weightSlices[set];
                                const auto* jointBytes = js.ptr + v * js.stride;
                                const auto* weightBytes = ws.ptr + v * ws.stride;
                                const std::size_t jointComponentBytes = (js.componentType == 5121) ? 1u : 2u;
                                const std::size_t weightComponentBytes = (ws.componentType == 5126) ? 4u :
                                    ((ws.componentType == 5121) ? 1u : 2u);
                                for (std::size_t component = 0; component < 4; ++component) {
                                    const auto rawJoint = readJointIndex(
                                        jointBytes + component * jointComponentBytes, js.componentType);
                                    const auto weight = readSkinWeight(
                                        weightBytes + component * weightComponentBytes, ws);
                                    if (!rawJoint || !weight || !std::isfinite(*weight) ||
                                        *weight <= 1e-5f || *rawJoint >= skinJointNodes.size()) {
                                        continue;
                                    }
                                    const auto jointIt = nodeToJoint.find(skinJointNodes[*rawJoint]);
                                    if (jointIt == nodeToJoint.end()) continue;
                                    influences.push_back(uvw::asset::SkinInfluence{jointIt->second, *weight});
                                    sum += *weight;
                                }
                            }
                            if (!influences.empty() && sum > 1e-5f) {
                                for (auto& influence : influences) influence.weight /= sum;
                                skin.addVertexInfluences(influences);
                            } else {
                                const uvw::asset::SkinInfluence fallback[1] = {{0, 1.0f}};
                                skin.addVertexInfluences(fallback);
                            }
                        }
                        builder.addSkinning(std::move(skin));
                    }
                }

                // glTF morph targets are primitive-local and preserve the primitive's vertex order.
                // Import POSITION/NORMAL/TANGENT deltas into UVW's mesh-bound MorphTargetData.
                if (const auto* targets = prim.get("targets"); targets && targets->isArray()) {
                    const JsonNode* meshWeights = m.get("weights");
                    const JsonNode* nodeWeightsOverride = nullptr;
                    // A glTF node may override its referenced mesh's default morph weights.
                    // The current AvatarAsset mesh model stores one mesh per primitive rather
                    // than multiple node instances, so use the first node instance's override.
                    if (const auto* nodes = root.get("nodes"); nodes && nodes->isArray()) {
                        for (const auto& node : std::get<JsonArray>(nodes->data)) {
                            const auto* nodeMesh = node.get("mesh");
                            if (nodeMesh && nodeMesh->asInt(-1) == static_cast<std::int64_t>(currentSourceMeshIndex)) {
                                if (const auto* nodeWeights = node.get("weights"); nodeWeights && nodeWeights->isArray()) {
                                    nodeWeightsOverride = nodeWeights;
                                }
                                break;
                            }
                        }
                    }
                    const auto* extras = m.get("extras");
                    const auto* targetNames = extras ? extras->get("targetNames") : nullptr;
                    const auto* targetMetadata = extras ? extras->get("uvwMorphTargets") : nullptr;
                    const auto& targetArray = std::get<JsonArray>(targets->data);
                    if (targetNames && (!targetNames->isArray() ||
                        std::get<JsonArray>(targetNames->data).size() != targetArray.size())) {
                        fail.diagnostics.push_back(ImportDiagnostic{DiagnosticSeverity::Error,"GLB-UVW-MORPH-11",
                            "targetNames count must match glTF morph target count."});
                        return fail;
                    }
                    if (targetNames) {
                        for (const auto& name : std::get<JsonArray>(targetNames->data)) {
                            if (!name.isString() || name.asString().empty()) {
                                fail.diagnostics.push_back(ImportDiagnostic{DiagnosticSeverity::Error,"GLB-UVW-MORPH-14",
                                    "targetNames must contain non-empty strings."});
                                return fail;
                            }
                        }
                    }
                    if (meshWeights && (!meshWeights->isArray() ||
                        std::get<JsonArray>(meshWeights->data).size() != targetArray.size())) {
                        fail.diagnostics.push_back(ImportDiagnostic{DiagnosticSeverity::Error,"GLB-UVW-MORPH-12",
                            "Mesh default morph weights count must match morph target count."});
                        return fail;
                    }
                    if (nodeWeightsOverride && (!nodeWeightsOverride->isArray() ||
                        std::get<JsonArray>(nodeWeightsOverride->data).size() != targetArray.size())) {
                        fail.diagnostics.push_back(ImportDiagnostic{DiagnosticSeverity::Error,"GLB-UVW-MORPH-13",
                            "Node morph weight override count must match morph target count."});
                        return fail;
                    }
                    if (targetMetadata && (!targetMetadata->isArray() ||
                        std::get<JsonArray>(targetMetadata->data).size() != targetArray.size())) {
                        fail.diagnostics.push_back(ImportDiagnostic{DiagnosticSeverity::Error,"GLB-UVW-MORPH-01","uvwMorphTargets count must match glTF morph target count."});
                        return fail;
                    }
                    for (std::size_t targetIdx=0; targetIdx<targetArray.size(); ++targetIdx) {
                        const auto& targetNode=targetArray[targetIdx];
                        if (!targetNode.isObject()) {
                            fail.diagnostics.push_back(ImportDiagnostic{DiagnosticSeverity::Error,"GLB-MORPH-01","Morph target entry must be an object."});
                            return fail;
                        }
                        uvw::asset::MorphTargetData morph;
                        const std::string meshName=meshData.name.empty()?("GlbMesh_"+std::to_string(meshCounter)):meshData.name;
                        std::string targetName="Morph_"+std::to_string(targetIdx);
                        if (targetNames && targetNames->isArray()) {
                            const auto& names=std::get<JsonArray>(targetNames->data);
                            if (targetIdx<names.size() && names[targetIdx].isString()) targetName=names[targetIdx].asString(targetName);
                        }
                        morph.name=targetName;
                        morph.morphId=meshName+"::"+targetName+"::"+std::to_string(meshCounter);
                        morph.category=uvw::asset::MorphCategory::Custom;
                        morph.meshIndex=meshCounter;
                        const JsonNode* selectedWeights=meshWeights;
                        if (nodeWeightsOverride && nodeWeightsOverride->isArray() && targetIdx<std::get<JsonArray>(nodeWeightsOverride->data).size()) selectedWeights=nodeWeightsOverride;
                        if (selectedWeights && selectedWeights->isArray()) {
                            const auto& weights=std::get<JsonArray>(selectedWeights->data);
                            if (targetIdx<weights.size()) {
                                morph.defaultWeight=static_cast<float>(weights[targetIdx].asNumber(0.0));
                                morph.minWeight=std::min(0.0f,morph.defaultWeight);
                                morph.maxWeight=std::max(1.0f,morph.defaultWeight);
                            }
                        }
                        if (targetMetadata) {
                            morph.extensions["uvw.semanticMapping"] = true;
                            const auto& record=std::get<JsonArray>(targetMetadata->data)[targetIdx];
                            if (!record.isObject()) {
                                fail.diagnostics.push_back(ImportDiagnostic{DiagnosticSeverity::Error,"GLB-UVW-MORPH-02","Morph metadata entry must be an object."});
                                return fail;
                            }
                            if (const auto* value=record.get("name")) {
                                if (!value->isString() || value->asString().empty()) {
                                    fail.diagnostics.push_back(ImportDiagnostic{DiagnosticSeverity::Error,"GLB-UVW-MORPH-03","Morph name must be non-empty."});
                                    return fail;
                                }
                                if (targetNames && std::get<JsonArray>(targetNames->data)[targetIdx].asString() != value->asString()) {
                                    fail.diagnostics.push_back(ImportDiagnostic{DiagnosticSeverity::Error,"GLB-UVW-MORPH-15",
                                        "Morph metadata name does not match targetNames ordering."});
                                    return fail;
                                }
                                morph.name=value->asString();
                            }
                            if (const auto* value=record.get("morphId")) {
                                if (!value->isString() || value->asString().empty()) {
                                    fail.diagnostics.push_back(ImportDiagnostic{DiagnosticSeverity::Error,"GLB-UVW-MORPH-04","Morph ID must be non-empty."});
                                    return fail;
                                }
                                morph.morphId=value->asString();
                            }
                            if (const auto* value=record.get("category")) {
                                if (!value->isString()) {
                                    fail.diagnostics.push_back(ImportDiagnostic{DiagnosticSeverity::Error,"GLB-UVW-MORPH-05","Morph category must be a string."});
                                    return fail;
                                }
                                const std::string category=value->asString();
                                if (category=="Body") morph.category=uvw::asset::MorphCategory::Body;
                                else if (category=="Face") morph.category=uvw::asset::MorphCategory::Face;
                                else if (category=="Expression") morph.category=uvw::asset::MorphCategory::Expression;
                                else if (category=="Muscle") morph.category=uvw::asset::MorphCategory::Muscle;
                                else if (category=="Custom") morph.category=uvw::asset::MorphCategory::Custom;
                                else {
                                    fail.diagnostics.push_back(ImportDiagnostic{DiagnosticSeverity::Error,"GLB-UVW-MORPH-06","Unsupported UVW morph category: "+category});
                                    return fail;
                                }
                            }
                            const auto readWeight=[&](const char* field,float& output) {
                                const auto* value=record.get(field);
                                if (!value) return true;
                                if (!value->isNumber() || !std::isfinite(value->asNumber())) return false;
                                output=static_cast<float>(value->asNumber());
                                return std::isfinite(output);
                            };
                            if (!readWeight("defaultWeight",morph.defaultWeight) || !readWeight("minWeight",morph.minWeight) || !readWeight("maxWeight",morph.maxWeight)) {
                                fail.diagnostics.push_back(ImportDiagnostic{DiagnosticSeverity::Error,"GLB-UVW-MORPH-07","Morph weights must be finite numbers."});
                                return fail;
                            }
                            if (const auto* tags=record.get("expressionTags")) {
                                if (!tags->isArray()) {
                                    fail.diagnostics.push_back(ImportDiagnostic{DiagnosticSeverity::Error,"GLB-UVW-MORPH-08","Morph expressionTags must be an array."});
                                    return fail;
                                }
                                for (const auto& tag:std::get<JsonArray>(tags->data)) {
                                    if (!tag.isString() || tag.asString().empty()) {
                                        fail.diagnostics.push_back(ImportDiagnostic{DiagnosticSeverity::Error,"GLB-UVW-MORPH-09","Morph expressionTags must contain non-empty strings."});
                                        return fail;
                                    }
                                    morph.expressionTags.push_back(tag.asString());
                                }
                            }
                        }
                        const auto readDelta=[&](const char* semantic,std::vector<glm::vec3>& output) {
                            const auto* accessorNode=targetNode.get(semantic);
                            if (!accessorNode) return true;
                            const auto slice=resolveAccessor(root,binChunk,accessorNode->asInt(-1));
                            if (!slice || slice->count!=posSlice->count || slice->componentType!=5126 || slice->type!="VEC3") return false;
                            output.resize(slice->count);
                            for (std::size_t vertex=0;vertex<slice->count;++vertex) {
                                const auto* p=slice->ptr+vertex*slice->stride;
                                output[vertex]={readFloat(p),readFloat(p+4),readFloat(p+8)};
                            }
                            return true;
                        };
                        if (!targetNode.get("POSITION") || !readDelta("POSITION",morph.positionDeltas) ||
                            !readDelta("NORMAL",morph.normalDeltas) || !readDelta("TANGENT",morph.tangentDeltas) ||
                            !morph.hasValidWeightRange()) {
                            fail.diagnostics.push_back(ImportDiagnostic{DiagnosticSeverity::Error,"GLB-UVW-MORPH-10","Morph target has invalid delta accessors or weight range."});
                            return fail;
                        }
                        builder.addMorphTarget(std::move(morph));
                    }
                }

                builder.addMesh(std::move(meshData));
                ++meshCounter;
            }
        }
    }

    return builder.build();
}

ImportResult GlbVrmImporter::importFromFile(const std::filesystem::path& filePath) const {
    std::ifstream ifs(filePath, std::ios::binary);
    if (!ifs.is_open()) {
        ImportResult fail;
        fail.diagnostics.push_back(ImportDiagnostic{DiagnosticSeverity::Error, "GLB-OPEN-FAIL", "Failed to open GLB/VRM file: " + filePath.string()});
        return fail;
    }
    const std::vector<std::uint8_t> bytes((std::istreambuf_iterator<char>(ifs)), std::istreambuf_iterator<char>());
    return importFromBytes(bytes);
}

} // namespace uvw::import
