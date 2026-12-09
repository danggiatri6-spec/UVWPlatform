#include "uvw/import/GlbVrmImporter.hpp"

#include <algorithm>
#include <cctype>
#include <charconv>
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
    [[nodiscard]] bool isBool() const noexcept { return std::holds_alternative<bool>(data); }
    [[nodiscard]] bool asBool(bool def = false) const noexcept {
        if (const auto* value = std::get_if<bool>(&data)) return *value;
        return def;
    }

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
        constexpr double kInt64Min = -9223372036854775808.0;
        constexpr double kInt64MaxExclusive = 9223372036854775808.0;
        if (const auto* n = std::get_if<double>(&data)) {
            if (!std::isfinite(*n) || std::floor(*n) != *n ||
                *n < kInt64Min || *n >= kInt64MaxExclusive) {
                return def;
            }
            return static_cast<std::int64_t>(*n);
        }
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
        // RFC 8259 permits exactly SP, HT, LF, and CR as JSON whitespace.
        while (_pos < _src.size()) {
            const char c = _src[_pos];
            if (c != ' ' && c != '\t' && c != '\n' && c != '\r') break;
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
        // JSON numbers have a stricter grammar than strtod: no leading '+',
        // no leading zeroes (except zero itself), and digits are mandatory on
        // both sides of a decimal point and after an exponent marker.
        const std::size_t numberStart = _pos;
        if (_src[_pos] == '-') ++_pos;
        if (_pos >= _src.size()) return false;
        if (_src[_pos] == '0') {
            ++_pos;
            if (_pos < _src.size() && _src[_pos] >= '0' && _src[_pos] <= '9') return false;
        } else {
            if (_src[_pos] < '1' || _src[_pos] > '9') return false;
            while (_pos < _src.size() && _src[_pos] >= '0' && _src[_pos] <= '9') ++_pos;
        }
        if (_pos < _src.size() && _src[_pos] == '.') {
            ++_pos;
            const std::size_t fractionStart = _pos;
            while (_pos < _src.size() && _src[_pos] >= '0' && _src[_pos] <= '9') ++_pos;
            if (_pos == fractionStart) return false;
        }
        if (_pos < _src.size() && (_src[_pos] == 'e' || _src[_pos] == 'E')) {
            ++_pos;
            if (_pos < _src.size() && (_src[_pos] == '+' || _src[_pos] == '-')) ++_pos;
            const std::size_t exponentStart = _pos;
            while (_pos < _src.size() && _src[_pos] >= '0' && _src[_pos] <= '9') ++_pos;
            if (_pos == exponentStart) return false;
        }

        double val = 0.0;
        const char* begin = _src.data() + numberStart;
        const char* end = _src.data() + _pos;
        const auto conversion = std::from_chars(begin, end, val, std::chars_format::general);
        if (conversion.ec != std::errc{} || conversion.ptr != end || !std::isfinite(val)) return false;
        out.data = val;
        return true;
    }

    static int hexDigit(char c) noexcept {
        if (c >= '0' && c <= '9') return c - '0';
        if (c >= 'a' && c <= 'f') return 10 + (c - 'a');
        if (c >= 'A' && c <= 'F') return 10 + (c - 'A');
        return -1;
    }

    bool parseHexQuad(std::uint32_t& value) noexcept {
        if (_pos + 4 > _src.size()) return false;
        value = 0;
        for (int i = 0; i < 4; ++i) {
            const int digit = hexDigit(_src[_pos++]);
            if (digit < 0) return false;
            value = (value << 4u) | static_cast<std::uint32_t>(digit);
        }
        return true;
    }

    static void appendUtf8(std::string& out, std::uint32_t codePoint) {
        if (codePoint <= 0x7Fu) {
            out.push_back(static_cast<char>(codePoint));
        } else if (codePoint <= 0x7FFu) {
            out.push_back(static_cast<char>(0xC0u | (codePoint >> 6u)));
            out.push_back(static_cast<char>(0x80u | (codePoint & 0x3Fu)));
        } else if (codePoint <= 0xFFFFu) {
            out.push_back(static_cast<char>(0xE0u | (codePoint >> 12u)));
            out.push_back(static_cast<char>(0x80u | ((codePoint >> 6u) & 0x3Fu)));
            out.push_back(static_cast<char>(0x80u | (codePoint & 0x3Fu)));
        } else {
            out.push_back(static_cast<char>(0xF0u | (codePoint >> 18u)));
            out.push_back(static_cast<char>(0x80u | ((codePoint >> 12u) & 0x3Fu)));
            out.push_back(static_cast<char>(0x80u | ((codePoint >> 6u) & 0x3Fu)));
            out.push_back(static_cast<char>(0x80u | (codePoint & 0x3Fu)));
        }
    }

    bool parseString(std::string& out) {
        if (_pos >= _src.size() || _src[_pos] != '"') return false;
        ++_pos;
        out.clear();
        while (_pos < _src.size()) {
            const unsigned char c = static_cast<unsigned char>(_src[_pos++]);
            if (c == '"') return true;
            if (c < 0x20u) return false; // Unescaped control characters are invalid JSON.
            if (c != '\\') {
                if (c < 0x80u) {
                    out += static_cast<char>(c);
                    continue;
                }

                // JSON exchanged as UTF-8 must contain well-formed Unicode
                // scalar values: reject bad continuations, overlong forms,
                // UTF-16 surrogate encodings, and values above U+10FFFF.
                std::uint32_t codePoint = 0;
                std::uint32_t minimum = 0;
                std::size_t continuationCount = 0;
                if (c >= 0xC2u && c <= 0xDFu) {
                    codePoint = c & 0x1Fu;
                    minimum = 0x80u;
                    continuationCount = 1;
                } else if (c >= 0xE0u && c <= 0xEFu) {
                    codePoint = c & 0x0Fu;
                    minimum = 0x800u;
                    continuationCount = 2;
                } else if (c >= 0xF0u && c <= 0xF4u) {
                    codePoint = c & 0x07u;
                    minimum = 0x10000u;
                    continuationCount = 3;
                } else {
                    return false;
                }

                out += static_cast<char>(c);
                for (std::size_t i = 0; i < continuationCount; ++i) {
                    if (_pos >= _src.size()) return false;
                    const auto continuation = static_cast<unsigned char>(_src[_pos++]);
                    if ((continuation & 0xC0u) != 0x80u) return false;
                    codePoint = (codePoint << 6u) | (continuation & 0x3Fu);
                    out += static_cast<char>(continuation);
                }
                if (codePoint < minimum || codePoint > 0x10FFFFu ||
                    (codePoint >= 0xD800u && codePoint <= 0xDFFFu)) {
                    return false;
                }
                continue;
            }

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
            case 'u': {
                std::uint32_t codePoint = 0;
                if (!parseHexQuad(codePoint)) return false;
                if (codePoint >= 0xD800u && codePoint <= 0xDBFFu) {
                    if (_pos + 2 > _src.size() || _src[_pos] != '\\' || _src[_pos + 1] != 'u') return false;
                    _pos += 2;
                    std::uint32_t lowSurrogate = 0;
                    if (!parseHexQuad(lowSurrogate) || lowSurrogate < 0xDC00u || lowSurrogate > 0xDFFFu) return false;
                    codePoint = 0x10000u + ((codePoint - 0xD800u) << 10u) + (lowSurrogate - 0xDC00u);
                } else if (codePoint >= 0xDC00u && codePoint <= 0xDFFFu) {
                    return false; // A low surrogate must follow a high surrogate.
                }
                appendUtf8(out, codePoint);
                break;
            }
            default:
                return false;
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
            if (!obj.emplace(std::move(key), std::move(val)).second) {
                return false; // Duplicate object keys are ambiguous and rejected.
            }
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
    bool normalized = false;
};

std::optional<AccessorSlice> resolveAccessor(
    const JsonNode& root,
    std::span<const std::uint8_t> bin,
    std::int64_t accessorIdx) {
    const auto* accessors = root.get("accessors");
    const auto* views = root.get("bufferViews");
    if (!accessors || !accessors->isArray() || !views || !views->isArray() ||
        accessorIdx < 0) {
        return std::nullopt;
    }

    const auto& accArr = std::get<JsonArray>(accessors->data);
    const auto& viewArr = std::get<JsonArray>(views->data);
    if (static_cast<std::size_t>(accessorIdx) >= accArr.size()) return std::nullopt;

    const auto& acc = accArr[static_cast<std::size_t>(accessorIdx)];
    const auto* viewIndexNode = acc.get("bufferView");
    const auto* countNode = acc.get("count");
    const auto* componentTypeNode = acc.get("componentType");
    const auto* typeNode = acc.get("type");
    if (!viewIndexNode || !viewIndexNode->isNumber() ||
        !countNode || !countNode->isNumber() ||
        !componentTypeNode || !componentTypeNode->isNumber() ||
        !typeNode || !typeNode->isString()) {
        return std::nullopt; // Sparse-only accessors are not supported by this importer.
    }

    const double viewIndexValue = viewIndexNode->asNumber(-1.0);
    const double countValue = countNode->asNumber(0.0);
    const double componentTypeValue = componentTypeNode->asNumber(0.0);
    if (viewIndexValue < 0.0 || std::floor(viewIndexValue) != viewIndexValue ||
        countValue <= 0.0 || std::floor(countValue) != countValue ||
        componentTypeValue < 0.0 || std::floor(componentTypeValue) != componentTypeValue ||
        viewIndexValue >= static_cast<double>(viewArr.size()) ||
        countValue >= static_cast<double>(std::numeric_limits<std::size_t>::max()) ||
        componentTypeValue > 65535.0) {
        return std::nullopt;
    }

    const auto viewIdx = static_cast<std::size_t>(viewIndexValue);
    const auto& bv = viewArr[viewIdx];
    if (!bv.isObject()) return std::nullopt;

    // A bufferView must explicitly identify its buffer. This importer supports
    // only the embedded GLB buffer at index 0; never infer a missing reference.
    const auto* bufferNode = bv.get("buffer");
    if (!bufferNode || !bufferNode->isNumber() ||
        bufferNode->asNumber(-1.0) != 0.0) {
        return std::nullopt;
    }

    const auto readNonNegativeSize = [](const JsonNode* node, std::size_t defaultValue,
                                        bool required, std::size_t& out) -> bool {
        if (!node) {
            if (required) return false;
            out = defaultValue;
            return true;
        }
        if (!node->isNumber()) return false;
        const double value = node->asNumber(-1.0);
        if (!std::isfinite(value) || value < 0.0 || std::floor(value) != value ||
            value >= static_cast<double>(std::numeric_limits<std::size_t>::max())) {
            return false;
        }
        out = static_cast<std::size_t>(value);
        return true;
    };

    const auto* buffers = root.get("buffers");
    if (!buffers || !buffers->isArray() || std::get<JsonArray>(buffers->data).empty()) {
        return std::nullopt;
    }
    const auto& buffer0 = std::get<JsonArray>(buffers->data).front();
    std::size_t declaredBufferLength = 0;
    if (!buffer0.isObject() ||
        !readNonNegativeSize(buffer0.get("byteLength"), 0, true, declaredBufferLength)) {
        return std::nullopt;
    }

    std::size_t viewOffset = 0;
    std::size_t viewLength = 0;
    std::size_t accessorOffset = 0;
    std::size_t count = 0;
    if (!readNonNegativeSize(bv.get("byteOffset"), 0, false, viewOffset) ||
        !readNonNegativeSize(bv.get("byteLength"), 0, true, viewLength) ||
        !readNonNegativeSize(acc.get("byteOffset"), 0, false, accessorOffset) ||
        !readNonNegativeSize(countNode, 0, true, count) ||
        count == 0 || declaredBufferLength > bin.size() ||
        viewOffset > declaredBufferLength ||
        viewLength > declaredBufferLength - viewOffset) {
        return std::nullopt;
    }

    const int componentType = static_cast<int>(componentTypeValue);
    std::size_t componentBytes = 0;
    switch (componentType) {
    case 5120: // BYTE
    case 5121: // UNSIGNED_BYTE
        componentBytes = 1;
        break;
    case 5122: // SHORT
    case 5123: // UNSIGNED_SHORT
        componentBytes = 2;
        break;
    case 5125: // UNSIGNED_INT
    case 5126: // FLOAT
        componentBytes = 4;
        break;
    default:
        return std::nullopt;
    }

    bool normalized = false;
    if (const auto* normalizedNode = acc.get("normalized")) {
        if (!normalizedNode->isBool()) return std::nullopt;
        normalized = normalizedNode->asBool();
    }
    if (normalized && (componentType == 5125 || componentType == 5126)) {
        return std::nullopt;
    }

    const std::string type = typeNode->asString();
    std::size_t componentCount = 0;
    if (type == "SCALAR") componentCount = 1;
    else if (type == "VEC2") componentCount = 2;
    else if (type == "VEC3") componentCount = 3;
    else if (type == "VEC4") componentCount = 4;
    else return std::nullopt; // This importer only consumes scalar and vector attributes.

    const std::size_t elementSize = componentBytes * componentCount;
    std::size_t stride = elementSize;
    if (const auto* strideNode = bv.get("byteStride")) {
        std::size_t declaredStride = 0;
        if (!readNonNegativeSize(strideNode, 0, true, declaredStride) ||
            declaredStride < elementSize || declaredStride > 252 ||
            declaredStride % 4 != 0) {
            return std::nullopt;
        }
        stride = declaredStride;
    }

    // Enforce glTF component alignment and the declared bufferView range, not merely
    // the total BIN chunk range. Subtraction-based checks avoid integer overflow.
    if (viewOffset % componentBytes != 0 || accessorOffset % componentBytes != 0 ||
        viewOffset > bin.size() || viewLength > bin.size() - viewOffset ||
        accessorOffset > viewLength || elementSize > viewLength - accessorOffset) {
        return std::nullopt;
    }
    const std::size_t availableAfterFirst = viewLength - accessorOffset - elementSize;
    if (count - 1 > availableAfterFirst / stride) return std::nullopt;

    AccessorSlice slice;
    slice.ptr = bin.data() + viewOffset + accessorOffset;
    slice.count = count;
    slice.stride = stride;
    slice.componentType = componentType;
    slice.type = type;
    slice.normalized = normalized;
    return slice;
}

float readFloat(const std::uint8_t* p) noexcept {
    float v = 0.0f;
    std::memcpy(&v, p, sizeof(float));
    return v;
}

float readFloatComponent(const std::uint8_t* p, int componentType, bool normalized) noexcept {
    switch (componentType) {
    case 5126:
        return readFloat(p);
    case 5121: {
        const auto value = static_cast<std::uint8_t>(p[0]);
        return normalized ? static_cast<float>(value) / 255.0f : static_cast<float>(value);
    }
    case 5123: {
        const std::uint16_t value = static_cast<std::uint16_t>(p[0]) |
                                    (static_cast<std::uint16_t>(p[1]) << 8u);
        return normalized ? static_cast<float>(value) / 65535.0f : static_cast<float>(value);
    }
    case 5120: {
        const int raw = p[0] < 128u ? static_cast<int>(p[0]) : static_cast<int>(p[0]) - 256;
        return normalized ? static_cast<float>(std::max(raw, -127)) / 127.0f
                          : static_cast<float>(raw);
    }
    case 5122: {
        const std::uint16_t bits = static_cast<std::uint16_t>(p[0]) |
                                   (static_cast<std::uint16_t>(p[1]) << 8u);
        const int raw = bits < 0x8000u ? static_cast<int>(bits) : static_cast<int>(bits) - 65536;
        return normalized ? static_cast<float>(std::max(raw, -32767)) / 32767.0f
                          : static_cast<float>(raw);
    }
    default:
        return 0.0f;
    }
}

bool readMorphVec3Accessor(
    const JsonNode& root,
    std::span<const std::uint8_t> bin,
    const JsonNode* accessorNode,
    std::size_t expectedCount,
    std::vector<glm::vec3>& out) {
    if (!accessorNode || !accessorNode->isNumber()) return false;
    const auto slice = resolveAccessor(root, bin, accessorNode->asInt(-1));
    if (!slice || slice->type != "VEC3" || slice->componentType != 5126 ||
        slice->count != expectedCount || slice->stride < sizeof(float) * 3) {
        return false;
    }

    out.resize(expectedCount);
    for (std::size_t i = 0; i < expectedCount; ++i) {
        const auto* p = slice->ptr + i * slice->stride;
        const glm::vec3 delta{readFloat(p), readFloat(p + 4), readFloat(p + 8)};
        if (!std::isfinite(delta.x) || !std::isfinite(delta.y) || !std::isfinite(delta.z)) {
            out.clear();
            return false;
        }
        out[i] = delta;
    }
    return true;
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

    // This importer currently has no per-instance SkinBinding representation.
    // Reject skinned-scene constructs it cannot preserve instead of flattening them
    // into a plausible but incorrectly bound AvatarAsset.
    if (const auto* skins = root.get("skins"); skins && skins->isArray()) {
        const auto& skinArray = std::get<JsonArray>(skins->data);
        if (skinArray.size() > 1) {
            fail.diagnostics.push_back(ImportDiagnostic{
                DiagnosticSeverity::Error, "GLB-SKIN-09",
                "Multiple glTF skins are not supported until per-instance SkinBinding data is available."
            });
            return fail;
        }
        if (!skinArray.empty() && skinArray.front().get("inverseBindMatrices")) {
            fail.diagnostics.push_back(ImportDiagnostic{
                DiagnosticSeverity::Error, "GLB-SKIN-10",
                "skin.inverseBindMatrices is not yet imported; refusing to discard bind-pose data."
            });
            return fail;
        }
    }
    if (const auto* nodes = root.get("nodes"); nodes && nodes->isArray()) {
        for (const auto& node : std::get<JsonArray>(nodes->data)) {
            if (node.get("skin")) {
                fail.diagnostics.push_back(ImportDiagnostic{
                    DiagnosticSeverity::Error, "GLB-SKIN-11",
                    "Node-to-Skin instance binding is not yet represented by this importer."
                });
                return fail;
            }
        }
    }

    // Node-level morph weights override mesh defaults in glTF. This importer
    // currently has no per-mesh-instance morph state, so reject rather than silently
    // flattening distinct instance weights into shared AvatarAsset defaults.
    if (const auto* nodes = root.get("nodes"); nodes && nodes->isArray()) {
        for (const auto& node : std::get<JsonArray>(nodes->data)) {
            if (node.get("weights")) {
                fail.diagnostics.push_back(ImportDiagnostic{
                    DiagnosticSeverity::Error,
                    "GLB-MORPH-09",
                    "Node-level morph weights are valid glTF instance state but are not yet representable by this importer."
                });
                return fail;
            }
        }
    }

    const bool isVrm = root.get("extensions") &&
        (root.get("extensions")->get("VRM") || root.get("extensions")->get("VRMC_vrm"));

    AvatarAssetBuilder builder;
    builder.setOrigin(uvw::asset::AvatarOrigin::ImportedExternal);
    builder.setIdentity(uvw::asset::AssetIdentity{"00000000-0000-4000-8000-0000000000f2", "1.0.0", "1.0.0", "1.0.0"});
    builder.setMetadata(uvw::asset::AssetMetadata{isVrm ? "ImportedVRM" : "ImportedGLB", "External", "", {isVrm ? "vrm" : "gltf"}});
    builder.setSourceProvenance(uvw::asset::SourceProvenance{isVrm ? "vrm" : "gltf", "2.0", {}});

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
            for (std::size_t jointPos = 0; jointPos < skinJointNodes.size(); ++jointPos) {
                if (std::find(skinJointNodes.begin(),
                              skinJointNodes.begin() + static_cast<std::ptrdiff_t>(jointPos),
                              skinJointNodes[jointPos]) !=
                    skinJointNodes.begin() + static_cast<std::ptrdiff_t>(jointPos)) {
                    fail.diagnostics.push_back(ImportDiagnostic{
                        DiagnosticSeverity::Error, "GLB-SKIN-14",
                        "Skin joints array contains a duplicate node index."
                    });
                    return fail;
                }
            }

            // A non-joint parent contributes to the joint's global transform.
            // Until complete node-chain transforms are represented, reject this
            // hierarchy rather than silently attaching the joint to the skeleton root.
            for (const auto jointNode : skinJointNodes) {
                if (jointNode < 0 || static_cast<std::size_t>(jointNode) >= nodeArr.size()) {
                    fail.diagnostics.push_back(ImportDiagnostic{
                        DiagnosticSeverity::Error, "GLB-SKIN-12",
                        "Skin joint references an out-of-range node index."
                    });
                    return fail;
                }
                const auto parentIt = parentNodeMap.find(jointNode);
                if (parentIt != parentNodeMap.end() &&
                    std::find(skinJointNodes.begin(), skinJointNodes.end(), parentIt->second) == skinJointNodes.end()) {
                    fail.diagnostics.push_back(ImportDiagnostic{
                        DiagnosticSeverity::Error, "GLB-SKIN-13",
                        "A skin joint has a non-joint parent; intermediary node transforms are not yet preserved."
                    });
                    return fail;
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

    // Meshes & Skinning
    if (const auto* meshes = root.get("meshes"); meshes && meshes->isArray()) {
        std::uint32_t meshCounter = 0;
        for (const auto& m : std::get<JsonArray>(meshes->data)) {
            const auto* prims = m.get("primitives");
            if (!prims || !prims->isArray()) continue;
            for (const auto& prim : std::get<JsonArray>(prims->data)) {
                if (const auto* modeNode = prim.get("mode")) {
                    if (!modeNode->isNumber() || modeNode->asInt(-1) != 4) {
                        fail.diagnostics.push_back(ImportDiagnostic{DiagnosticSeverity::Error, "GLB-PRIM-MODE-01",
                            "Only TRIANGLES primitive mode (mode 4) is supported by the current MeshData representation."});
                        return fail;
                    }
                }
                const auto* attrs = prim.get("attributes");
                if (attrs && attrs->isObject()) {
                    for (const auto& [semantic, accessor] : std::get<JsonObject>(attrs->data)) {
                        (void)accessor;
                        const bool knownBaseSemantic =
                            semantic == "POSITION" || semantic == "NORMAL" || semantic == "TEXCOORD_0" ||
                            semantic == "JOINTS_0" || semantic == "WEIGHTS_0";
                        const bool numberedSkinSemantic =
                            semantic.rfind("JOINTS_", 0) == 0 || semantic.rfind("WEIGHTS_", 0) == 0;
                        if (!knownBaseSemantic && !numberedSkinSemantic) {
                            fail.diagnostics.push_back(ImportDiagnostic{DiagnosticSeverity::Error, "GLB-ACC-ATTR-UNSUPPORTED",
                                "Vertex attribute '" + semantic + "' is not supported by this importer; refusing to drop it silently."});
                            return fail;
                        }
                    }
                }
                if (!attrs || !attrs->isObject() || !attrs->get("POSITION")) {
                    fail.diagnostics.push_back(ImportDiagnostic{DiagnosticSeverity::Error, "GLB-ACC-POS-00",
                        "A mesh primitive must provide a POSITION accessor."});
                    return fail;
                }
                const auto* posAccNode = attrs->get("POSITION");

                const auto posSlice = resolveAccessor(root, binChunk, posAccNode->asInt(-1));
                if (!posSlice || posSlice->count == 0 ||
                    posSlice->componentType != 5126 || posSlice->type != "VEC3" ||
                    posSlice->stride < sizeof(float) * 3) {
                    fail.diagnostics.push_back(ImportDiagnostic{DiagnosticSeverity::Error, "GLB-ACC-POS-01",
                        "POSITION must reference a valid FLOAT VEC3 accessor."});
                    return fail;
                }

                uvw::asset::MeshData meshData;
                meshData.name = m.get("name") ? m.get("name")->asString("GlbMesh") : "GlbMesh";
                meshData.positions.resize(posSlice->count);
                for (std::size_t i = 0; i < posSlice->count; ++i) {
                    const auto* p = posSlice->ptr + i * posSlice->stride;
                    meshData.positions[i] = {readFloat(p), readFloat(p + 4), readFloat(p + 8)};
                }

                if (const auto* nNode = attrs->get("NORMAL")) {
                    const auto nSlice = resolveAccessor(root, binChunk, nNode->asInt(-1));
                    if (!nSlice || nSlice->count != posSlice->count ||
                        nSlice->componentType != 5126 || nSlice->type != "VEC3" ||
                        nSlice->stride < sizeof(float) * 3) {
                        fail.diagnostics.push_back(ImportDiagnostic{DiagnosticSeverity::Error, "GLB-ACC-NRM-01",
                            "NORMAL must reference a valid FLOAT VEC3 accessor matching POSITION count."});
                        return fail;
                    }
                    {
                        meshData.normals.resize(nSlice->count);
                        for (std::size_t i = 0; i < nSlice->count; ++i) {
                            const auto* p = nSlice->ptr + i * nSlice->stride;
                            meshData.normals[i] = {readFloat(p), readFloat(p + 4), readFloat(p + 8)};
                        }
                    }
                }
                if (const auto* uvNode = attrs->get("TEXCOORD_0")) {
                    const auto uvSlice = resolveAccessor(root, binChunk, uvNode->asInt(-1));
                    const bool validUvType = uvSlice && uvSlice->type == "VEC2" &&
                        (uvSlice->componentType == 5126 ||
                         ((uvSlice->componentType == 5121 || uvSlice->componentType == 5123) &&
                          uvSlice->normalized));
                    if (!uvSlice || uvSlice->count != posSlice->count || !validUvType ||
                        uvSlice->stride < (uvSlice->componentType == 5121 ? 2u :
                                           (uvSlice->componentType == 5123 ? 4u : sizeof(float) * 2))) {
                        fail.diagnostics.push_back(ImportDiagnostic{DiagnosticSeverity::Error, "GLB-ACC-UV0-01",
                            "TEXCOORD_0 must be FLOAT VEC2 or normalized UNSIGNED_BYTE/UNSIGNED_SHORT VEC2 matching POSITION count."});
                        return fail;
                    }
                    {
                        meshData.texCoords0.resize(uvSlice->count);
                        for (std::size_t i = 0; i < uvSlice->count; ++i) {
                            const auto* p = uvSlice->ptr + i * uvSlice->stride;
                            const std::size_t componentBytes = uvSlice->componentType == 5121 ? 1u :
                                                               (uvSlice->componentType == 5123 ? 2u : 4u);
                            meshData.texCoords0[i] = {
                                readFloatComponent(p, uvSlice->componentType, uvSlice->normalized),
                                readFloatComponent(p + componentBytes, uvSlice->componentType, uvSlice->normalized)};
                        }
                    }
                }

                if (const auto* idxNode = prim.get("indices")) {
                    const auto iSlice = resolveAccessor(root, binChunk, idxNode->asInt(-1));
                    if (!iSlice || iSlice->type != "SCALAR" || iSlice->normalized ||
                        (iSlice->componentType != 5121 && iSlice->componentType != 5123 &&
                         iSlice->componentType != 5125) ||
                        iSlice->stride < (iSlice->componentType == 5121 ? 1u :
                                          (iSlice->componentType == 5123 ? 2u : 4u))) {
                        fail.diagnostics.push_back(ImportDiagnostic{DiagnosticSeverity::Error, "GLB-ACC-IDX-01",
                            "Indices must reference a valid UNSIGNED_BYTE/SHORT/INT SCALAR accessor."});
                        return fail;
                    }
                    {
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
                            const std::uint32_t index = meshData.indices[i];
                            const std::uint32_t reservedMaximum =
                                iSlice->componentType == 5121 ? 0xFFu :
                                (iSlice->componentType == 5123 ? 0xFFFFu : 0xFFFFFFFFu);
                            if (index >= posSlice->count || index == reservedMaximum) {
                                fail.diagnostics.push_back(ImportDiagnostic{DiagnosticSeverity::Error, "GLB-ACC-IDX-02",
                                    "Index value is outside the primitive vertex range or uses the reserved maximum component value."});
                                return fail;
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

                // glTF morph targets are primitive-local and use the primitive's vertex order.
                if (const auto* targetsNode = prim.get("targets")) {
                    if (!targetsNode->isArray()) {
                        fail.diagnostics.push_back(ImportDiagnostic{DiagnosticSeverity::Error, "GLB-MORPH-01", "Primitive morph targets must be an array."});
                        return fail;
                    }
                    const auto& targets = std::get<JsonArray>(targetsNode->data);
                    const JsonArray* targetNames = nullptr;
                    if (const auto* extras = m.get("extras"); extras && extras->isObject()) {
                        if (const auto* names = extras->get("targetNames"); names && names->isArray()) {
                            targetNames = &std::get<JsonArray>(names->data);
                        }
                    }
                    const JsonArray* defaultWeights = nullptr;
                    if (const auto* weights = m.get("weights")) {
                        if (!weights->isArray()) {
                            fail.diagnostics.push_back(ImportDiagnostic{DiagnosticSeverity::Error, "GLB-MORPH-02", "Mesh default weights must be an array."});
                            return fail;
                        }
                        defaultWeights = &std::get<JsonArray>(weights->data);
                    }
                    if (defaultWeights && defaultWeights->size() != targets.size()) {
                        fail.diagnostics.push_back(ImportDiagnostic{DiagnosticSeverity::Error, "GLB-MORPH-02", "Mesh default weights count does not match morph target count."});
                        return fail;
                    }

                    for (std::size_t targetIndex = 0; targetIndex < targets.size(); ++targetIndex) {
                        const auto& targetNode = targets[targetIndex];
                        if (!targetNode.isObject()) {
                            fail.diagnostics.push_back(ImportDiagnostic{DiagnosticSeverity::Error, "GLB-MORPH-03", "Morph target entry must be an object."});
                            return fail;
                        }
                        const auto& targetAttributes = std::get<JsonObject>(targetNode.data);
                        if (targetAttributes.empty()) {
                            fail.diagnostics.push_back(ImportDiagnostic{DiagnosticSeverity::Error, "GLB-MORPH-08", "Morph target object must contain at least one supported attribute."});
                            return fail;
                        }
                        for (const auto& [semantic, accessor] : targetAttributes) {
                            (void)accessor;
                            if (semantic != "POSITION" && semantic != "NORMAL" && semantic != "TANGENT") {
                                fail.diagnostics.push_back(ImportDiagnostic{
                                    DiagnosticSeverity::Error,
                                    "GLB-MORPH-08",
                                    "Morph target attribute '" + semantic + "' is not supported by MorphTargetData; refusing to drop it silently."
                                });
                                return fail;
                            }
                        }

                        uvw::asset::MorphTargetData morph;
                        morph.meshIndex = meshCounter;
                        morph.category = uvw::asset::MorphCategory::Custom;
                        morph.morphId = "gltf.mesh" + std::to_string(meshCounter) +
                            ".target" + std::to_string(targetIndex);
                        if (targetNames && targetIndex < targetNames->size()) {
                            morph.name = (*targetNames)[targetIndex].asString();
                        }
                        if (morph.name.empty()) morph.name = "MorphTarget_" + std::to_string(targetIndex);
                        // glTF defines morph weights as unrestricted finite JSON numbers;
                        // unlike logical expression channels, they are not limited to [0, 1].
                        morph.minWeight = std::numeric_limits<float>::lowest();
                        morph.maxWeight = std::numeric_limits<float>::max();
                        if (defaultWeights && !(*defaultWeights)[targetIndex].isNumber()) {
                            fail.diagnostics.push_back(ImportDiagnostic{DiagnosticSeverity::Error, "GLB-MORPH-04", "Morph target default weight must be a number."});
                            return fail;
                        }
                        morph.defaultWeight = defaultWeights
                            ? static_cast<float>((*defaultWeights)[targetIndex].asNumber())
                            : 0.0f;
                        if (!std::isfinite(morph.defaultWeight)) {
                            fail.diagnostics.push_back(ImportDiagnostic{DiagnosticSeverity::Error, "GLB-MORPH-04", "Morph target default weight must be representable as a finite float."});
                            return fail;
                        }

                        morph.positionDeltas.assign(posSlice->count, glm::vec3(0.0f));
                        if (const auto* positionNode = targetNode.get("POSITION")) {
                            if (!readMorphVec3Accessor(root, binChunk, positionNode, posSlice->count, morph.positionDeltas)) {
                                fail.diagnostics.push_back(ImportDiagnostic{DiagnosticSeverity::Error, "GLB-MORPH-05", "Morph POSITION accessor is invalid or unsupported; expected dense FLOAT VEC3 data matching the base mesh vertex count."});
                                return fail;
                            }
                        }
                        if (const auto* normalNode = targetNode.get("NORMAL")) {
                            if (!readMorphVec3Accessor(root, binChunk, normalNode, posSlice->count, morph.normalDeltas)) {
                                fail.diagnostics.push_back(ImportDiagnostic{DiagnosticSeverity::Error, "GLB-MORPH-06", "Morph NORMAL accessor is invalid or unsupported; expected dense FLOAT VEC3 data matching the base mesh vertex count."});
                                return fail;
                            }
                        }
                        if (const auto* tangentNode = targetNode.get("TANGENT")) {
                            if (!readMorphVec3Accessor(root, binChunk, tangentNode, posSlice->count, morph.tangentDeltas)) {
                                fail.diagnostics.push_back(ImportDiagnostic{DiagnosticSeverity::Error, "GLB-MORPH-07", "Morph TANGENT accessor is invalid or unsupported; expected dense FLOAT VEC3 data matching the base mesh vertex count."});
                                return fail;
                            }
                        }
                        builder.addMorphTarget(std::move(morph));
                    }
                }

                // This importer currently consumes one four-component influence set.
                // Reject additional numbered sets rather than silently dropping weights.
                for (const auto& [semantic, accessor] : std::get<JsonObject>(attrs->data)) {
                    (void)accessor;
                    const bool extraJoints = semantic.rfind("JOINTS_", 0) == 0 && semantic != "JOINTS_0";
                    const bool extraWeights = semantic.rfind("WEIGHTS_", 0) == 0 && semantic != "WEIGHTS_0";
                    if (extraJoints || extraWeights) {
                        fail.diagnostics.push_back(ImportDiagnostic{DiagnosticSeverity::Error, "GLB-ACC-SKIN-07",
                            "Additional JOINTS_n / WEIGHTS_n influence sets are not supported by this importer yet."});
                        return fail;
                    }
                }

                if ((attrs->get("JOINTS_0") || attrs->get("WEIGHTS_0")) && skinJointNodes.empty()) {
                    fail.diagnostics.push_back(ImportDiagnostic{DiagnosticSeverity::Error, "GLB-ACC-SKIN-08",
                        "Skinned vertex attributes require a valid non-empty skin joint list."});
                    return fail;
                }

                // Skinning (JOINTS_0 + WEIGHTS_0)
                if (!skinJointNodes.empty()) {
                    const auto* jNode = attrs->get("JOINTS_0");
                    const auto* wNode = attrs->get("WEIGHTS_0");
                    if ((jNode == nullptr) != (wNode == nullptr)) {
                        fail.diagnostics.push_back(ImportDiagnostic{DiagnosticSeverity::Error, "GLB-ACC-SKIN-01",
                            "JOINTS_0 and WEIGHTS_0 must be supplied together."});
                        return fail;
                    }
                    if (jNode && wNode) {
                        const auto jSlice = resolveAccessor(root, binChunk, jNode->asInt(-1));
                        const auto wSlice = resolveAccessor(root, binChunk, wNode->asInt(-1));
                        if (!jSlice || !wSlice ||
                            jSlice->count != posSlice->count || wSlice->count != posSlice->count ||
                            jSlice->type != "VEC4" ||
                            (jSlice->componentType != 5121 && jSlice->componentType != 5123) ||
                            wSlice->type != "VEC4" ||
                            !(wSlice->componentType == 5126 ||
                              ((wSlice->componentType == 5121 || wSlice->componentType == 5123) &&
                               wSlice->normalized)) ||
                            jSlice->normalized ||
                            jSlice->stride < (jSlice->componentType == 5121 ? 4u : 8u) ||
                            wSlice->stride < (wSlice->componentType == 5121 ? 4u :
                                              (wSlice->componentType == 5123 ? 8u : sizeof(float) * 4))) {
                            fail.diagnostics.push_back(ImportDiagnostic{DiagnosticSeverity::Error, "GLB-ACC-SKIN-02",
                                "JOINTS_0 must be unnormalized UNSIGNED_BYTE/SHORT VEC4 and WEIGHTS_0 must be FLOAT VEC4 or normalized UNSIGNED_BYTE/SHORT VEC4, both matching POSITION count."});
                            return fail;
                        }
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
                                else if (jSlice->componentType == 5123) {
                                    rawJ = static_cast<std::uint32_t>(jp[k * 2]) |
                                           (static_cast<std::uint32_t>(jp[k * 2 + 1]) << 8u);
                                }
                                const std::size_t weightComponentBytes = wSlice->componentType == 5121 ? 1u :
                                                                          (wSlice->componentType == 5123 ? 2u : 4u);
                                const float w = readFloatComponent(
                                    wp + static_cast<std::size_t>(k) * weightComponentBytes,
                                    wSlice->componentType, wSlice->normalized);
                                if (!std::isfinite(w) || w < 0.0f) {
                                    fail.diagnostics.push_back(ImportDiagnostic{DiagnosticSeverity::Error, "GLB-ACC-SKIN-03",
                                        "WEIGHTS_0 contains a non-finite or negative influence weight."});
                                    return fail;
                                }
                                if (w <= 1e-5f) continue;
                                if (rawJ >= skinJointNodes.size()) {
                                    fail.diagnostics.push_back(ImportDiagnostic{DiagnosticSeverity::Error, "GLB-ACC-SKIN-04",
                                        "JOINTS_0 references an index outside the selected skin's joints array."});
                                    return fail;
                                }
                                const auto jt = nodeToJoint.find(skinJointNodes[rawJ]);
                                if (jt == nodeToJoint.end()) {
                                    fail.diagnostics.push_back(ImportDiagnostic{DiagnosticSeverity::Error, "GLB-ACC-SKIN-05",
                                        "A weighted skin joint could not be resolved into the imported skeleton."});
                                    return fail;
                                }
                                infs[count++] = uvw::asset::SkinInfluence{jt->second, w};
                                sum += w;
                            }
                            if (count == 0 || !std::isfinite(sum) || sum <= 1e-5f) {
                                fail.diagnostics.push_back(ImportDiagnostic{DiagnosticSeverity::Error, "GLB-ACC-SKIN-06",
                                    "Each skinned vertex must have at least one valid positive joint influence."});
                                return fail;
                            }
                            for (std::size_t c = 0; c < count; ++c) infs[c].weight /= sum;
                            skin.addVertexInfluences(std::span<const uvw::asset::SkinInfluence>(infs, count));
                        }
                        builder.addSkinning(std::move(skin));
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
