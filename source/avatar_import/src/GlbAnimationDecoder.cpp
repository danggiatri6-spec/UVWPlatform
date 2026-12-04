#include "GlbAnimationDecoder.hpp"

#include <algorithm>
#include <cmath>
#include <cctype>
#include <cstring>
#include <limits>
#include <map>
#include <string>
#include <string_view>
#include <unordered_map>
#include <variant>

#include <glm/gtc/quaternion.hpp>
#include <uvw/avatar/CanonicalBoneRegistry.hpp>
#include "uvw/runtime/avatar/AnimationClip.hpp"

namespace uvw::import::detail {
namespace {

std::uint32_t readU32(const std::uint8_t* p) noexcept {
    return static_cast<std::uint32_t>(p[0]) |
        (static_cast<std::uint32_t>(p[1]) << 8u) |
        (static_cast<std::uint32_t>(p[2]) << 16u) |
        (static_cast<std::uint32_t>(p[3]) << 24u);
}

struct Json;
using Array = std::vector<Json>;
using Object = std::map<std::string, Json>;
struct Json {
    std::variant<std::nullptr_t, bool, double, std::string, Array, Object> value{nullptr};
    const Json* get(std::string_view key) const {
        const auto* o = std::get_if<Object>(&value);
        if (!o) return nullptr;
        const auto it = o->find(std::string(key));
        return it == o->end() ? nullptr : &it->second;
    }
    bool isArray() const { return std::holds_alternative<Array>(value); }
    bool isObject() const { return std::holds_alternative<Object>(value); }
    bool isString() const { return std::holds_alternative<std::string>(value); }
    std::string string(std::string fallback = {}) const {
        if (const auto* s = std::get_if<std::string>(&value)) return *s;
        return fallback;
    }
    double number(double fallback = 0.0) const {
        if (const auto* n = std::get_if<double>(&value)) return *n;
        return fallback;
    }
    std::int64_t integer(std::int64_t fallback = -1) const {
        const double n = number(static_cast<double>(fallback));
        if (!std::isfinite(n) || n < static_cast<double>(std::numeric_limits<std::int64_t>::min()) ||
            n > static_cast<double>(std::numeric_limits<std::int64_t>::max()) || std::floor(n) != n) return fallback;
        return static_cast<std::int64_t>(n);
    }
};

class Parser {
public:
    explicit Parser(std::string_view text) : text_(text) {}
    bool parse(Json& out) { skip(); if (!value(out)) return false; skip(); return pos_ == text_.size(); }
private:
    void skip() { while (pos_ < text_.size() && (text_[pos_] == ' ' || text_[pos_] == '\n' || text_[pos_] == '\r' || text_[pos_] == '\t')) ++pos_; }
    bool string(std::string& out) {
        if (pos_ >= text_.size() || text_[pos_++] != '"') return false;
        while (pos_ < text_.size()) {
            char c = text_[pos_++];
            if (c == '"') return true;
            if (c == '\\') {
                if (pos_ >= text_.size()) return false;
                const char e = text_[pos_++];
                switch (e) {
                case '"': out += '"'; break; case '\\': out += '\\'; break; case '/': out += '/'; break;
                case 'b': out += '\b'; break; case 'f': out += '\f'; break; case 'n': out += '\n'; break;
                case 'r': out += '\r'; break; case 't': out += '\t'; break;
                default: return false;
                }
            } else { if (static_cast<unsigned char>(c) < 0x20) return false; out += c; }
        }
        return false;
    }
    bool value(Json& out) {
        skip(); if (pos_ >= text_.size()) return false;
        const char c = text_[pos_];
        if (c == '{') {
            ++pos_; Object o; skip(); if (pos_ < text_.size() && text_[pos_] == '}') { ++pos_; out.value = std::move(o); return true; }
            while (true) { skip(); std::string k; if (!string(k)) return false; skip(); if (pos_ >= text_.size() || text_[pos_++] != ':') return false; Json v; if (!value(v)) return false; o.insert_or_assign(std::move(k), std::move(v)); skip(); if (pos_ < text_.size() && text_[pos_] == '}') { ++pos_; out.value = std::move(o); return true; } if (pos_ >= text_.size() || text_[pos_++] != ',') return false; }
        }
        if (c == '[') {
            ++pos_; Array a; skip(); if (pos_ < text_.size() && text_[pos_] == ']') { ++pos_; out.value = std::move(a); return true; }
            while (true) { Json v; if (!value(v)) return false; a.push_back(std::move(v)); skip(); if (pos_ < text_.size() && text_[pos_] == ']') { ++pos_; out.value = std::move(a); return true; } if (pos_ >= text_.size() || text_[pos_++] != ',') return false; }
        }
        if (c == '"') { std::string s; if (!string(s)) return false; out.value = std::move(s); return true; }
        if (text_.substr(pos_, 4) == "true") { pos_ += 4; out.value = true; return true; }
        if (text_.substr(pos_, 5) == "false") { pos_ += 5; out.value = false; return true; }
        if (text_.substr(pos_, 4) == "null") { pos_ += 4; out.value = nullptr; return true; }
        const std::size_t start = pos_;
        while (pos_ < text_.size() && (text_[pos_] == '-' || text_[pos_] == '+' || text_[pos_] == '.' ||
               (text_[pos_] >= '0' && text_[pos_] <= '9') || text_[pos_] == 'e' || text_[pos_] == 'E')) ++pos_;
        if (start == pos_) return false;
        try { const std::string token(text_.substr(start, pos_ - start)); std::size_t used = 0; const double n = std::stod(token, &used); if (used != token.size() || !std::isfinite(n)) return false; out.value = n; return true; }
        catch (...) { return false; }
    }
    std::string_view text_; std::size_t pos_ = 0;
};

std::string lower(std::string_view value) {
    std::string result(value);
    for (char& c : result) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    return result;
}
uvw::avatar::BoneID canonicalBone(std::string name) {
    const auto key = lower(std::move(name));
    for (const auto& bone : uvw::avatar::CanonicalBoneRegistry::allBones()) {
        if (lower(bone.name) == key) return bone.id;
    }
    return uvw::avatar::kInvalidBoneID;
}

struct GlbChunks { std::string_view json; std::span<const std::uint8_t> bin; };
bool chunks(std::span<const std::uint8_t> bytes, GlbChunks& out) {
    if (bytes.size() < 20 || readU32(bytes.data()) != 0x46546C67u || readU32(bytes.data()+4) != 2u) return false;
    const std::size_t total = readU32(bytes.data()+8);
    if (total < 20 || total > bytes.size()) return false;
    std::size_t offset = 12;
    while (offset <= total && total - offset >= 8) {
        const std::size_t length = readU32(bytes.data()+offset);
        const auto type = readU32(bytes.data()+offset+4); offset += 8;
        if (length > total - offset) return false;
        if (type == 0x4E4F534Au) out.json = {reinterpret_cast<const char*>(bytes.data()+offset), length};
        if (type == 0x004E4942u) out.bin = bytes.subspan(offset, length);
        offset += length;
    }
    return !out.json.empty();
}

struct Accessor {
    const std::uint8_t* data = nullptr;
    std::size_t count = 0, stride = 0, elementSize = 0;
    std::string type;
};
bool accessor(const Json& root, std::span<const std::uint8_t> bin, std::int64_t index,
              std::string_view expectedType, Accessor& out, std::string& reason) {
    const Json* accessors = root.get("accessors"); const Json* views = root.get("bufferViews");
    if (!accessors || !accessors->isArray() || !views || !views->isArray()) { reason = "missing accessors or bufferViews"; return false; }
    const auto& aa = std::get<Array>(accessors->value); const auto& vv = std::get<Array>(views->value);
    if (index < 0 || static_cast<std::size_t>(index) >= aa.size()) { reason = "accessor index out of range"; return false; }
    const Json& a = aa[static_cast<std::size_t>(index)];
    if (a.get("sparse")) { reason = "sparse accessors are not supported"; return false; }
    const auto vi = a.get("bufferView") ? a.get("bufferView")->integer() : -1;
    if (vi < 0 || static_cast<std::size_t>(vi) >= vv.size()) { reason = "missing or invalid bufferView"; return false; }
    const Json& v = vv[static_cast<std::size_t>(vi)];
    if (v.get("buffer") && v.get("buffer")->integer(0) != 0) { reason = "animation accessor is not in the embedded GLB BIN buffer"; return false; }
    const auto component = a.get("componentType") ? a.get("componentType")->integer() : -1;
    if (component != 5126) { reason = "animation accessor componentType must be FLOAT"; return false; }
    out.type = a.get("type") ? a.get("type")->string() : "";
    if (out.type != expectedType) { reason = "animation accessor has unexpected type"; return false; }
    const std::size_t components = expectedType == "SCALAR" ? 1u : (expectedType == "VEC3" ? 3u : 4u);
    out.elementSize = components * sizeof(float);
    const auto count = a.get("count") ? a.get("count")->integer(0) : 0;
    if (count <= 0) { reason = "animation accessor count must be positive"; return false; }
    out.count = static_cast<std::size_t>(count);
    const auto viewOffset = v.get("byteOffset") ? v.get("byteOffset")->integer(0) : 0;
    const auto accessorOffset = a.get("byteOffset") ? a.get("byteOffset")->integer(0) : 0;
    const auto viewLength = v.get("byteLength") ? v.get("byteLength")->integer(-1) : -1;
    if (viewOffset < 0 || accessorOffset < 0 || viewLength < 0) { reason = "negative or missing bufferView bounds"; return false; }
    const auto vo = static_cast<std::size_t>(viewOffset), ao = static_cast<std::size_t>(accessorOffset), vl = static_cast<std::size_t>(viewLength);
    if (vo > bin.size() || vl > bin.size() - vo || ao > vl) { reason = "bufferView is outside BIN chunk"; return false; }
    const auto strideRaw = v.get("byteStride") ? v.get("byteStride")->integer(0) : 0;
    if (strideRaw < 0) { reason = "negative byteStride"; return false; }
    out.stride = strideRaw == 0 ? out.elementSize : static_cast<std::size_t>(strideRaw);
    if (out.stride < out.elementSize || out.stride % sizeof(float) != 0 || ao % sizeof(float) != 0) { reason = "invalid animation accessor byteStride/alignment"; return false; }
    if (out.count - 1 > (std::numeric_limits<std::size_t>::max() - out.elementSize) / out.stride) { reason = "animation accessor size overflow"; return false; }
    const std::size_t required = (out.count - 1) * out.stride + out.elementSize;
    if (required > vl - ao) { reason = "animation accessor exceeds bufferView"; return false; }
    out.data = bin.data() + vo + ao;
    return true;
}
float f32(const std::uint8_t* p) { float v; std::memcpy(&v, p, sizeof(v)); return v; }
void diagnostic(GlbAnimationDecodeResult& out, DiagnosticSeverity severity, std::string code, std::string message) {
    out.diagnostics.push_back({severity, std::move(code), std::move(message)});
}

} // namespace

GlbAnimationDecodeResult decodeGlbAnimations(std::span<const std::uint8_t> bytes) {
    GlbAnimationDecodeResult out;
    GlbChunks glb;
    if (!chunks(bytes, glb)) { diagnostic(out, DiagnosticSeverity::Error, "GLB-ANIM-CONTAINER", "Could not read GLB v2 JSON/BIN chunks for animation import."); return out; }
    Json root;
    if (!Parser(glb.json).parse(root) || !root.isObject()) { diagnostic(out, DiagnosticSeverity::Error, "GLB-ANIM-JSON", "Could not parse GLB JSON for animation import."); return out; }
    const Json* animations = root.get("animations");
    if (!animations) return out;
    if (!animations->isArray()) { diagnostic(out, DiagnosticSeverity::Error, "GLB-ANIM-ARRAY", "Top-level animations must be an array."); return out; }
    const Json* nodes = root.get("nodes");
    if (!nodes || !nodes->isArray()) { diagnostic(out, DiagnosticSeverity::Warning, "GLB-ANIM-NODES", "Animations were present but no node array exists."); return out; }
    const auto& nodeArray = std::get<Array>(nodes->value);
    std::unordered_map<std::int64_t, uvw::avatar::BoneID> nodeBones;
    for (std::size_t i = 0; i < nodeArray.size(); ++i) {
        const Json* name = nodeArray[i].get("name");
        if (name && name->isString()) {
            const auto id = canonicalBone(name->string());
            if (id != uvw::avatar::kInvalidBoneID) nodeBones.emplace(static_cast<std::int64_t>(i), id);
        }
    }

    const auto& animationArray = std::get<Array>(animations->value);
    for (std::size_t ai = 0; ai < animationArray.size(); ++ai) {
        const Json& animation = animationArray[ai];
        const Json* samplersNode = animation.get("samplers");
        const Json* channelsNode = animation.get("channels");
        if (!samplersNode || !samplersNode->isArray() || !channelsNode || !channelsNode->isArray()) {
            diagnostic(out, DiagnosticSeverity::Warning, "GLB-ANIM-SHAPE", "Animation " + std::to_string(ai) + " has missing samplers or channels and was skipped.");
            continue;
        }
        const auto& samplers = std::get<Array>(samplersNode->value);
        const auto& channels = std::get<Array>(channelsNode->value);
        uvw::runtime::avatar::AnimationClip clip;
        clip.clipId = "gltf_animation_" + std::to_string(ai);
        clip.displayName = animation.get("name") ? animation.get("name")->string(clip.clipId) : clip.clipId;
        std::map<uvw::avatar::BoneID, std::size_t> trackByBone;
        bool hadUnsupported = false;
        for (std::size_t ci = 0; ci < channels.size(); ++ci) {
            const Json& channel = channels[ci];
            const Json* target = channel.get("target");
            const Json* samplerIndexNode = channel.get("sampler");
            if (!target || !samplerIndexNode) { diagnostic(out, DiagnosticSeverity::Warning, "GLB-ANIM-CHANNEL", "Animation channel is missing target or sampler."); continue; }
            const auto samplerIndex = samplerIndexNode->integer();
            if (samplerIndex < 0 || static_cast<std::size_t>(samplerIndex) >= samplers.size()) { diagnostic(out, DiagnosticSeverity::Warning, "GLB-ANIM-SAMPLER-INDEX", "Animation channel references an invalid sampler."); continue; }
            const auto nodeIndex = target->get("node") ? target->get("node")->integer() : -1;
            const std::string path = target->get("path") ? target->get("path")->string() : "";
            if (path == "weights") { diagnostic(out, DiagnosticSeverity::Warning, "GLB-ANIM-MORPH-DEFERRED", "Morph-weight animation is not supported in this increment."); hadUnsupported = true; continue; }
            if (path != "translation" && path != "rotation" && path != "scale") { diagnostic(out, DiagnosticSeverity::Warning, "GLB-ANIM-PATH", "Unsupported animation target path: " + path); continue; }
            const auto boneIt = nodeBones.find(nodeIndex);
            if (boneIt == nodeBones.end()) { diagnostic(out, DiagnosticSeverity::Warning, "GLB-ANIM-NONCANONICAL", "Animation target node " + std::to_string(nodeIndex) + " has no exact canonical BoneID mapping; channel skipped."); continue; }
            const Json& sampler = samplers[static_cast<std::size_t>(samplerIndex)];
            const std::string interpolation = sampler.get("interpolation") ? sampler.get("interpolation")->string("LINEAR") : "LINEAR";
            if (interpolation != "LINEAR") { diagnostic(out, DiagnosticSeverity::Warning, "GLB-ANIM-INTERPOLATION", "Interpolation " + interpolation + " is not supported; channel skipped."); hadUnsupported = true; continue; }
            const auto inputIndex = sampler.get("input") ? sampler.get("input")->integer() : -1;
            const auto outputIndex = sampler.get("output") ? sampler.get("output")->integer() : -1;
            Accessor input, values; std::string why;
            if (!accessor(root, glb.bin, inputIndex, "SCALAR", input, why)) { diagnostic(out, DiagnosticSeverity::Warning, "GLB-ANIM-INPUT", "Channel input accessor rejected: " + why); continue; }
            if (!accessor(root, glb.bin, outputIndex, path == "rotation" ? "VEC4" : "VEC3", values, why)) { diagnostic(out, DiagnosticSeverity::Warning, "GLB-ANIM-OUTPUT", "Channel output accessor rejected: " + why); continue; }
            if (input.count != values.count) { diagnostic(out, DiagnosticSeverity::Warning, "GLB-ANIM-COUNT", "Animation input/output accessor counts do not match."); continue; }
            std::vector<float> times; times.reserve(input.count);
            bool validTimes = true;
            for (std::size_t k = 0; k < input.count; ++k) {
                const float t = f32(input.data + k * input.stride);
                if (!std::isfinite(t) || t < 0.0f || (!times.empty() && t <= times.back())) { validTimes = false; break; }
                times.push_back(t);
            }
            if (!validTimes) { diagnostic(out, DiagnosticSeverity::Warning, "GLB-ANIM-TIMES", "Animation input times must be finite, non-negative, and strictly increasing."); continue; }
            auto [trackIt, inserted] = trackByBone.emplace(boneIt->second, clip.tracks.size());
            if (inserted) { uvw::runtime::avatar::BoneTrack track; track.targetBoneId = boneIt->second; clip.tracks.push_back(std::move(track)); }
            auto& track = clip.tracks[trackIt->second];
            bool validValues = true;
            if (path == "translation" || path == "scale") {
                auto& destination = path == "translation" ? track.translations : track.scales;
                for (std::size_t k = 0; k < values.count; ++k) {
                    const auto* p = values.data + k * values.stride;
                    glm::vec3 v(f32(p), f32(p+4), f32(p+8));
                    if (!std::isfinite(v.x) || !std::isfinite(v.y) || !std::isfinite(v.z)) { validValues = false; break; }
                    destination.push_back({times[k], v});
                }
                if (!validValues) destination.clear();
            } else {
                for (std::size_t k = 0; k < values.count; ++k) {
                    const auto* p = values.data + k * values.stride;
                    glm::quat q(f32(p+12), f32(p), f32(p+4), f32(p+8)); // glTF XYZW -> GLM WXYZ
                    const float len2 = glm::dot(q, q);
                    if (!std::isfinite(len2) || len2 <= 1.0e-12f) { validValues = false; break; }
                    track.rotations.push_back({times[k], glm::normalize(q)});
                }
                if (!validValues) track.rotations.clear();
            }
            if (!validValues) { diagnostic(out, DiagnosticSeverity::Warning, "GLB-ANIM-VALUES", "Animation channel contains non-finite values or a zero-length quaternion."); continue; }
            clip.durationSeconds = std::max(clip.durationSeconds, times.back());
        }
        clip.tracks.erase(
            std::remove_if(clip.tracks.begin(), clip.tracks.end(), [](const auto& track) {
                return track.translations.empty() && track.rotations.empty() && track.scales.empty();
            }),
            clip.tracks.end());
        if (!clip.tracks.empty() && uvw::runtime::avatar::validateAnimationClip(clip)) {
            out.clips.push_back(std::move(clip));
        } else if (!clip.tracks.empty()) {
            diagnostic(out, DiagnosticSeverity::Warning, "GLB-ANIM-VALIDATION", "Decoded animation clip failed canonical runtime validation and was discarded.");
        } else if (hadUnsupported) {
            diagnostic(out, DiagnosticSeverity::Warning, "GLB-ANIM-EMPTY", "Animation contained no supported canonical bone channels.");
        }
    }
    return out;
}

} // namespace uvw::import::detail
