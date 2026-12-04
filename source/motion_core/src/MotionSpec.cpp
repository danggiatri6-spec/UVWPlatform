#include "uvw/motion/MotionSpec.hpp"

#include <cmath>
#include <iomanip>
#include <limits>
#include <map>
#include <sstream>
#include <unordered_set>
#include <utility>
#include <variant>

#include <uvw/avatar/CanonicalBoneRegistry.hpp>

namespace uvw::motion {
namespace {

constexpr const char* kSupportedSpecVersion = "1.0.0";
constexpr const char* kSupportedRigId = "uvw.canonical.humanoid";
constexpr float kMinQuaternionLengthSq = 1.0e-12f;

struct JsonValue;
using JsonArray = std::vector<JsonValue>;
using JsonObject = std::map<std::string, JsonValue>;

struct JsonValue {
    std::variant<std::nullptr_t, bool, double, std::string, JsonArray, JsonObject> data{nullptr};

    [[nodiscard]] bool isObject() const noexcept { return std::holds_alternative<JsonObject>(data); }
    [[nodiscard]] bool isArray() const noexcept { return std::holds_alternative<JsonArray>(data); }
    [[nodiscard]] bool isString() const noexcept { return std::holds_alternative<std::string>(data); }
    [[nodiscard]] bool isBool() const noexcept { return std::holds_alternative<bool>(data); }
    [[nodiscard]] bool isNumber() const noexcept { return std::holds_alternative<double>(data); }

    [[nodiscard]] const JsonValue* get(std::string_view key) const {
        const auto* obj = std::get_if<JsonObject>(&data);
        if (!obj) {
            return nullptr;
        }
        const auto it = obj->find(std::string(key));
        return it == obj->end() ? nullptr : &it->second;
    }
};

class JsonParser {
public:
    explicit JsonParser(std::string_view text) : _text(text) {}

    bool parse(JsonValue& out) {
        skipWs();
        if (!parseValue(out)) {
            return false;
        }
        skipWs();
        return _pos == _text.size();
    }

private:
    void skipWs() noexcept {
        while (_pos < _text.size()) {
            const char c = _text[_pos];
            if (c == ' ' || c == '\n' || c == '\r' || c == '\t') {
                ++_pos;
            } else {
                break;
            }
        }
    }

    bool parseString(std::string& out) {
        if (_pos >= _text.size() || _text[_pos++] != '"') {
            return false;
        }
        out.clear();
        while (_pos < _text.size()) {
            const char c = _text[_pos++];
            if (c == '"') {
                return true;
            }
            if (c == '\\') {
                if (_pos >= _text.size()) {
                    return false;
                }
                const char esc = _text[_pos++];
                switch (esc) {
                case '"': out.push_back('"'); break;
                case '\\': out.push_back('\\'); break;
                case '/': out.push_back('/'); break;
                case 'b': out.push_back('\b'); break;
                case 'f': out.push_back('\f'); break;
                case 'n': out.push_back('\n'); break;
                case 'r': out.push_back('\r'); break;
                case 't': out.push_back('\t'); break;
                default: return false;
                }
            } else {
                if (static_cast<unsigned char>(c) < 0x20u) {
                    return false;
                }
                out.push_back(c);
            }
        }
        return false;
    }

    bool parseValue(JsonValue& out) {
        skipWs();
        if (_pos >= _text.size()) {
            return false;
        }
        const char c = _text[_pos];
        if (c == '{') {
            ++_pos;
            JsonObject obj;
            skipWs();
            if (_pos < _text.size() && _text[_pos] == '}') {
                ++_pos;
                out.data = std::move(obj);
                return true;
            }
            while (true) {
                skipWs();
                std::string key;
                if (!parseString(key)) {
                    return false;
                }
                skipWs();
                if (_pos >= _text.size() || _text[_pos++] != ':') {
                    return false;
                }
                JsonValue val;
                if (!parseValue(val)) {
                    return false;
                }
                obj.insert_or_assign(std::move(key), std::move(val));
                skipWs();
                if (_pos < _text.size() && _text[_pos] == '}') {
                    ++_pos;
                    out.data = std::move(obj);
                    return true;
                }
                if (_pos >= _text.size() || _text[_pos++] != ',') {
                    return false;
                }
            }
        }
        if (c == '[') {
            ++_pos;
            JsonArray arr;
            skipWs();
            if (_pos < _text.size() && _text[_pos] == ']') {
                ++_pos;
                out.data = std::move(arr);
                return true;
            }
            while (true) {
                JsonValue val;
                if (!parseValue(val)) {
                    return false;
                }
                arr.push_back(std::move(val));
                skipWs();
                if (_pos < _text.size() && _text[_pos] == ']') {
                    ++_pos;
                    out.data = std::move(arr);
                    return true;
                }
                if (_pos >= _text.size() || _text[_pos++] != ',') {
                    return false;
                }
            }
        }
        if (c == '"') {
            std::string s;
            if (!parseString(s)) {
                return false;
            }
            out.data = std::move(s);
            return true;
        }
        if (_text.substr(_pos, 4) == "true") {
            _pos += 4;
            out.data = true;
            return true;
        }
        if (_text.substr(_pos, 5) == "false") {
            _pos += 5;
            out.data = false;
            return true;
        }
        if (_text.substr(_pos, 4) == "null") {
            _pos += 4;
            out.data = nullptr;
            return true;
        }

        const std::size_t start = _pos;
        while (_pos < _text.size()) {
            const char n = _text[_pos];
            if (n == '-' || n == '+' || n == '.' ||
                (n >= '0' && n <= '9') || n == 'e' || n == 'E') {
                ++_pos;
            } else {
                break;
            }
        }
        if (start == _pos) {
            return false;
        }
        try {
            const std::string token(_text.substr(start, _pos - start));
            std::size_t used = 0;
            const double d = std::stod(token, &used);
            if (used != token.size() || !std::isfinite(d)) {
                return false;
            }
            out.data = d;
            return true;
        } catch (...) {
            return false;
        }
    }

    std::string_view _text;
    std::size_t _pos = 0;
};

void addDiag(
    std::vector<MotionDiagnostic>& diags,
    MotionDiagnosticSeverity severity,
    std::string code,
    std::string message) {
    diags.push_back({severity, std::move(code), std::move(message)});
}

bool isFiniteVec3(const glm::vec3& v) noexcept {
    return std::isfinite(v.x) && std::isfinite(v.y) && std::isfinite(v.z);
}

bool isFiniteQuat(const glm::quat& q) noexcept {
    return std::isfinite(q.w) && std::isfinite(q.x) &&
           std::isfinite(q.y) && std::isfinite(q.z);
}

bool parseVec3(const JsonValue* node, glm::vec3& out) {
    if (!node || !node->isArray()) {
        return false;
    }
    const auto& arr = std::get<JsonArray>(node->data);
    if (arr.size() != 3 || !arr[0].isNumber() || !arr[1].isNumber() || !arr[2].isNumber()) {
        return false;
    }
    out = glm::vec3(
        static_cast<float>(std::get<double>(arr[0].data)),
        static_cast<float>(std::get<double>(arr[1].data)),
        static_cast<float>(std::get<double>(arr[2].data)));
    return true;
}

bool parseQuatWxyz(const JsonValue* node, glm::quat& out) {
    if (!node || !node->isArray()) {
        return false;
    }
    const auto& arr = std::get<JsonArray>(node->data);
    if (arr.size() != 4 || !arr[0].isNumber() || !arr[1].isNumber() ||
        !arr[2].isNumber() || !arr[3].isNumber()) {
        return false;
    }
    out = glm::quat(
        static_cast<float>(std::get<double>(arr[0].data)),
        static_cast<float>(std::get<double>(arr[1].data)),
        static_cast<float>(std::get<double>(arr[2].data)),
        static_cast<float>(std::get<double>(arr[3].data)));
    return true;
}

bool parseStringArray(const JsonValue* node, std::vector<std::string>& out) {
    if (!node) {
        return true;
    }
    if (!node->isArray()) {
        return false;
    }
    out.clear();
    for (const auto& item : std::get<JsonArray>(node->data)) {
        if (!item.isString()) {
            return false;
        }
        out.push_back(std::get<std::string>(item.data));
    }
    return true;
}

std::string escapeJson(std::string_view s) {
    std::string out;
    out.reserve(s.size() + 4);
    for (char c : s) {
        switch (c) {
        case '"': out += "\\\""; break;
        case '\\': out += "\\\\"; break;
        case '\b': out += "\\b"; break;
        case '\f': out += "\\f"; break;
        case '\n': out += "\\n"; break;
        case '\r': out += "\\r"; break;
        case '\t': out += "\\t"; break;
        default: out.push_back(c); break;
        }
    }
    return out;
}

const char* toString(MotionActionType t) noexcept {
    switch (t) {
    case MotionActionType::Locomotion: return "locomotion";
    case MotionActionType::Gesture: return "gesture";
    case MotionActionType::Idle: return "idle";
    case MotionActionType::Emote: return "emote";
    case MotionActionType::Interaction: return "interaction";
    case MotionActionType::Custom: return "custom";
    }
    return "custom";
}

const char* toString(RootMotionMode m) noexcept {
    switch (m) {
    case RootMotionMode::None: return "none";
    case RootMotionMode::PlanarXZ: return "planar_xz";
    case RootMotionMode::Full3D: return "full_3d";
    }
    return "none";
}

const char* toString(MotionBlendMode m) noexcept {
    switch (m) {
    case MotionBlendMode::Override: return "override";
    case MotionBlendMode::Additive: return "additive";
    }
    return "override";
}

const char* toString(MotionInterpolation i) noexcept {
    switch (i) {
    case MotionInterpolation::Step: return "step";
    case MotionInterpolation::Linear: return "linear";
    case MotionInterpolation::CubicHermite: return "cubic_hermite";
    }
    return "linear";
}

const char* toString(MotionSourceType s) noexcept {
    switch (s) {
    case MotionSourceType::AiGenerated: return "ai_generated";
    case MotionSourceType::BvhImport: return "bvh_import";
    case MotionSourceType::SlAnim: return "sl_anim";
    case MotionSourceType::Mpfb2: return "mpfb2";
    case MotionSourceType::FbxImport: return "fbx_import";
    case MotionSourceType::Authored: return "authored";
    }
    return "authored";
}

} // namespace

MotionSpecValidationResult validateMotionSpec(MotionSpec& spec) {
    MotionSpecValidationResult res;
    bool hasError = false;
    auto err = [&](std::string code, std::string msg) {
        hasError = true;
        addDiag(res.diagnostics, MotionDiagnosticSeverity::Error, std::move(code), std::move(msg));
    };
    auto warn = [&](std::string code, std::string msg) {
        addDiag(res.diagnostics, MotionDiagnosticSeverity::Warning, std::move(code), std::move(msg));
    };

    if (spec.specVersion != kSupportedSpecVersion) {
        err("MOT-SPEC-VERSION", "Unsupported specVersion '" + spec.specVersion + "'; expected 1.0.0.");
    }
    if (spec.motionId.empty()) {
        err("MOT-SPEC-ID", "motionId must be non-empty.");
    }
    if (spec.canonicalRigRef.rigId != kSupportedRigId || spec.canonicalRigRef.rigVersion.empty()) {
        err("MOT-SPEC-RIG", "canonicalRigRef must target uvw.canonical.humanoid with a non-empty rigVersion.");
    }
    if (!std::isfinite(spec.semantics.speedMultiplier) || spec.semantics.speedMultiplier <= 0.0f) {
        err("MOT-SPEC-SPEED", "semantics.speedMultiplier must be finite and positive.");
    }
    if (!std::isfinite(spec.semantics.rhythmBpm) || spec.semantics.rhythmBpm < 0.0f) {
        err("MOT-SPEC-RHYTHM", "semantics.rhythmBpm must be finite and non-negative.");
    }

    const auto& tl = spec.timeline;
    if (!std::isfinite(tl.durationSeconds) || tl.durationSeconds < 0.0f) {
        err("MOT-SPEC-DURATION", "timeline.durationSeconds must be finite and non-negative.");
    }
    if (!std::isfinite(tl.sampleRateHz) || tl.sampleRateHz <= 0.0f) {
        err("MOT-SPEC-SAMPLERATE", "timeline.sampleRateHz must be finite and positive.");
    }
    if (!std::isfinite(tl.loop.inPointSeconds) || !std::isfinite(tl.loop.outPointSeconds) ||
        tl.loop.inPointSeconds < 0.0f || tl.loop.outPointSeconds < tl.loop.inPointSeconds ||
        (std::isfinite(tl.durationSeconds) && tl.loop.outPointSeconds > tl.durationSeconds)) {
        err("MOT-SPEC-LOOP", "timeline.loop in/out points must satisfy 0 <= inPoint <= outPoint <= durationSeconds.");
    }
    if (!std::isfinite(tl.easeInSeconds) || !std::isfinite(tl.easeOutSeconds) ||
        tl.easeInSeconds < 0.0f || tl.easeOutSeconds < 0.0f) {
        err("MOT-SPEC-EASE", "timeline.easeInSeconds and easeOutSeconds must be finite and non-negative.");
    } else if (std::isfinite(tl.durationSeconds) && (tl.easeInSeconds + tl.easeOutSeconds > tl.durationSeconds)) {
        warn("MOT-SPEC-EASE-CLAMPED", "easeInSeconds + easeOutSeconds exceeds durationSeconds and will be clamped at compile time.");
    }

    if (!isFiniteVec3(spec.rootMotion.totalDisplacementMeters)) {
        err("MOT-SPEC-ROOTMOTION", "rootMotion.totalDisplacementMeters must be finite.");
    }
    if (spec.provenance.license.empty()) {
        err("MOT-SPEC-LICENSE-MISSING", "provenance.license must be non-empty.");
    }

    if (spec.tracks.empty()) {
        err("MOT-SPEC-NO-TRACKS", "tracks must contain at least one bone track.");
    }

    std::unordered_set<uvw::avatar::BoneID> seenBones;
    for (auto& track : spec.tracks) {
        if (track.boneName.empty()) {
            err("MOT-SPEC-BONE-EMPTY", "Track boneName must be non-empty.");
            continue;
        }
        const auto* boneDef = uvw::avatar::CanonicalBoneRegistry::findByName(track.boneName);
        if (!boneDef) {
            err("MOT-SPEC-UNKNOWN-BONE", "Unknown canonical boneName '" + track.boneName + "'.");
            continue;
        }
        track.resolvedBoneId = boneDef->id;
        if (!seenBones.insert(boneDef->id).second) {
            err("MOT-SPEC-DUPLICATE-BONE", "Duplicate track for canonical bone '" + track.boneName + "'.");
        }
        if (track.priority > 7u) {
            err("MOT-SPEC-PRIORITY", "Track priority for '" + track.boneName + "' must be in [0, 7].");
        }
        if (track.keyframes.empty()) {
            err("MOT-SPEC-NO-KEYFRAMES", "Track '" + track.boneName + "' must contain at least one keyframe.");
            continue;
        }

        float prevTime = -1.0f;
        for (std::size_t ki = 0; ki < track.keyframes.size(); ++ki) {
            const auto& kf = track.keyframes[ki];
            if (!std::isfinite(kf.time) || kf.time < 0.0f ||
                (std::isfinite(tl.durationSeconds) && kf.time > tl.durationSeconds) ||
                (ki > 0 && kf.time <= prevTime)) {
                err("MOT-SPEC-KEY-TIME", "Track '" + track.boneName + "' has invalid or non-increasing keyframe time.");
                break;
            }
            prevTime = kf.time;

            if (!kf.rotationWxyz && !kf.translationMeters && !kf.scale) {
                err("MOT-SPEC-KEY-EMPTY", "Keyframe on '" + track.boneName + "' has no rotation, translation, or scale channel.");
            }
            if (kf.rotationWxyz) {
                const float lenSq = glm::dot(*kf.rotationWxyz, *kf.rotationWxyz);
                if (!isFiniteQuat(*kf.rotationWxyz) || lenSq <= kMinQuaternionLengthSq) {
                    err("MOT-SPEC-KEY-QUAT", "Keyframe on '" + track.boneName + "' has non-finite or zero-length quaternion.");
                }
            }
            if (kf.translationMeters && !isFiniteVec3(*kf.translationMeters)) {
                err("MOT-SPEC-KEY-POS", "Keyframe on '" + track.boneName + "' has non-finite translation.");
            }
            if (kf.scale) {
                const auto& s = *kf.scale;
                if (!isFiniteVec3(s) || s.x <= 0.0f || s.y <= 0.0f || s.z <= 0.0f) {
                    err("MOT-SPEC-KEY-SCALE", "Keyframe on '" + track.boneName + "' has non-finite or non-positive scale.");
                }
            }
        }
    }

    for (const auto& fc : spec.constraints.footContacts) {
        if (!uvw::avatar::CanonicalBoneRegistry::findByName(fc.boneName)) {
            err("MOT-SPEC-CONSTRAINT-BONE", "Unknown footContact boneName '" + fc.boneName + "'.");
        }
        if (!std::isfinite(fc.startTime) || !std::isfinite(fc.endTime) ||
            fc.startTime < 0.0f || fc.endTime < fc.startTime ||
            (std::isfinite(tl.durationSeconds) && fc.endTime > tl.durationSeconds)) {
            err("MOT-SPEC-CONSTRAINT-TIME", "footContact window out of [0, durationSeconds].");
        }
    }
    for (const auto& bc : spec.constraints.bodyContacts) {
        if (!uvw::avatar::CanonicalBoneRegistry::findByName(bc.boneName) || bc.targetLabel.empty()) {
            err("MOT-SPEC-BODYCONTACT", "Invalid bodyContact boneName or empty targetLabel.");
        }
        if (!std::isfinite(bc.startTime) || !std::isfinite(bc.endTime) ||
            bc.startTime < 0.0f || bc.endTime < bc.startTime ||
            (std::isfinite(tl.durationSeconds) && bc.endTime > tl.durationSeconds)) {
            err("MOT-SPEC-CONSTRAINT-TIME", "bodyContact window out of [0, durationSeconds].");
        }
    }

    if (spec.partialEdit.hasEditableTimeRange) {
        if (!std::isfinite(spec.partialEdit.editableStartTime) ||
            !std::isfinite(spec.partialEdit.editableEndTime) ||
            spec.partialEdit.editableStartTime < 0.0f ||
            spec.partialEdit.editableEndTime < spec.partialEdit.editableStartTime ||
            (std::isfinite(tl.durationSeconds) && spec.partialEdit.editableEndTime > tl.durationSeconds)) {
            err("MOT-SPEC-PARTIAL-RANGE", "partialEdit.editableTimeRange out of [0, durationSeconds].");
        }
    }
    for (const auto& locked : spec.partialEdit.lockedBones) {
        if (!uvw::avatar::CanonicalBoneRegistry::findByName(locked)) {
            err("MOT-SPEC-LOCKED-BONE", "Unknown partialEdit lockedBone '" + locked + "'.");
        }
    }

    res.valid = !hasError;
    return res;
}

MotionSpecParseResult parseMotionSpecJson(std::string_view jsonText) {
    MotionSpecParseResult out;
    JsonValue root;
    if (!JsonParser(jsonText).parse(root) || !root.isObject()) {
        addDiag(out.diagnostics, MotionDiagnosticSeverity::Error, "MOT-SPEC-JSON", "Invalid JSON or root is not an object.");
        return out;
    }

    auto fail = [&](std::string code, std::string msg) -> MotionSpecParseResult {
        addDiag(out.diagnostics, MotionDiagnosticSeverity::Error, std::move(code), std::move(msg));
        return out;
    };

    const auto* vNode = root.get("specVersion");
    const auto* idNode = root.get("motionId");
    const auto* rigNode = root.get("canonicalRigRef");
    const auto* semNode = root.get("semantics");
    const auto* tlNode = root.get("timeline");
    const auto* tracksNode = root.get("tracks");
    const auto* provNode = root.get("provenance");
    if (!vNode || !vNode->isString() || !idNode || !idNode->isString() ||
        !rigNode || !rigNode->isObject() || !semNode || !semNode->isObject() ||
        !tlNode || !tlNode->isObject() || !tracksNode || !tracksNode->isArray() ||
        !provNode || !provNode->isObject()) {
        return fail("MOT-SPEC-SCHEMA", "Missing or malformed required top-level MotionSpec fields.");
    }

    out.spec.specVersion = std::get<std::string>(vNode->data);
    out.spec.motionId = std::get<std::string>(idNode->data);

    const auto* rigId = rigNode->get("rigId");
    const auto* rigVer = rigNode->get("rigVersion");
    if (!rigId || !rigId->isString() || !rigVer || !rigVer->isString()) {
        return fail("MOT-SPEC-RIG", "canonicalRigRef requires string rigId and rigVersion.");
    }
    out.spec.canonicalRigRef.rigId = std::get<std::string>(rigId->data);
    out.spec.canonicalRigRef.rigVersion = std::get<std::string>(rigVer->data);

    const auto* actNode = semNode->get("actionType");
    if (!actNode || !actNode->isString()) {
        return fail("MOT-SPEC-SEMANTICS", "semantics.actionType is required.");
    }
    const auto& actStr = std::get<std::string>(actNode->data);
    if (actStr == "locomotion") out.spec.semantics.actionType = MotionActionType::Locomotion;
    else if (actStr == "gesture") out.spec.semantics.actionType = MotionActionType::Gesture;
    else if (actStr == "idle") out.spec.semantics.actionType = MotionActionType::Idle;
    else if (actStr == "emote") out.spec.semantics.actionType = MotionActionType::Emote;
    else if (actStr == "interaction") out.spec.semantics.actionType = MotionActionType::Interaction;
    else if (actStr == "custom") out.spec.semantics.actionType = MotionActionType::Custom;
    else return fail("MOT-SPEC-ACTIONTYPE", "Unsupported semantics.actionType: " + actStr);

    if (!parseStringArray(semNode->get("tags"), out.spec.semantics.tags) ||
        !parseStringArray(semNode->get("bodyRegions"), out.spec.semantics.bodyRegions)) {
        return fail("MOT-SPEC-SEMANTICS", "Invalid tags or bodyRegions array.");
    }
    if (const auto* st = semNode->get("style"); st && st->isString()) {
        out.spec.semantics.style = std::get<std::string>(st->data);
    }
    if (const auto* sp = semNode->get("speedMultiplier"); sp && sp->isNumber()) {
        out.spec.semantics.speedMultiplier = static_cast<float>(std::get<double>(sp->data));
    }
    if (const auto* bpm = semNode->get("rhythmBpm"); bpm && bpm->isNumber()) {
        out.spec.semantics.rhythmBpm = static_cast<float>(std::get<double>(bpm->data));
    }

    const auto* dur = tlNode->get("durationSeconds");
    const auto* loop = tlNode->get("loop");
    const auto* eIn = tlNode->get("easeInSeconds");
    const auto* eOut = tlNode->get("easeOutSeconds");
    if (!dur || !dur->isNumber() || !loop || !loop->isObject() ||
        !eIn || !eIn->isNumber() || !eOut || !eOut->isNumber()) {
        return fail("MOT-SPEC-TIMELINE", "timeline requires durationSeconds, loop, easeInSeconds, easeOutSeconds.");
    }
    out.spec.timeline.durationSeconds = static_cast<float>(std::get<double>(dur->data));
    out.spec.timeline.easeInSeconds = static_cast<float>(std::get<double>(eIn->data));
    out.spec.timeline.easeOutSeconds = static_cast<float>(std::get<double>(eOut->data));
    if (const auto* sr = tlNode->get("sampleRateHz"); sr && sr->isNumber()) {
        out.spec.timeline.sampleRateHz = static_cast<float>(std::get<double>(sr->data));
    }
    const auto* lEn = loop->get("enabled");
    const auto* lIn = loop->get("inPointSeconds");
    const auto* lOut = loop->get("outPointSeconds");
    if (!lEn || !lEn->isBool() || !lIn || !lIn->isNumber() || !lOut || !lOut->isNumber()) {
        return fail("MOT-SPEC-LOOP", "timeline.loop requires enabled, inPointSeconds, outPointSeconds.");
    }
    out.spec.timeline.loop.enabled = std::get<bool>(lEn->data);
    out.spec.timeline.loop.inPointSeconds = static_cast<float>(std::get<double>(lIn->data));
    out.spec.timeline.loop.outPointSeconds = static_cast<float>(std::get<double>(lOut->data));

    if (const auto* rmNode = root.get("rootMotion")) {
        if (!rmNode->isObject()) return fail("MOT-SPEC-ROOTMOTION", "rootMotion must be an object.");
        const auto* rmMode = rmNode->get("mode");
        if (!rmMode || !rmMode->isString()) return fail("MOT-SPEC-ROOTMOTION", "rootMotion.mode is required.");
        const auto& mStr = std::get<std::string>(rmMode->data);
        if (mStr == "none") out.spec.rootMotion.mode = RootMotionMode::None;
        else if (mStr == "planar_xz") out.spec.rootMotion.mode = RootMotionMode::PlanarXZ;
        else if (mStr == "full_3d") out.spec.rootMotion.mode = RootMotionMode::Full3D;
        else return fail("MOT-SPEC-ROOTMOTION", "Unsupported rootMotion.mode: " + mStr);
        if (const auto* disp = rmNode->get("totalDisplacementMeters")) {
            if (!parseVec3(disp, out.spec.rootMotion.totalDisplacementMeters)) {
                return fail("MOT-SPEC-ROOTMOTION", "Invalid rootMotion.totalDisplacementMeters.");
            }
        }
    }

    for (const auto& tNode : std::get<JsonArray>(tracksNode->data)) {
        if (!tNode.isObject()) return fail("MOT-SPEC-TRACK", "Each track must be an object.");
        MotionTrackSpec track;
        const auto* bName = tNode.get("boneName");
        const auto* kfs = tNode.get("keyframes");
        if (!bName || !bName->isString() || !kfs || !kfs->isArray()) {
            return fail("MOT-SPEC-TRACK", "Track requires boneName and keyframes array.");
        }
        track.boneName = std::get<std::string>(bName->data);
        if (const auto* pr = tNode.get("priority"); pr && pr->isNumber()) {
            const double pVal = std::get<double>(pr->data);
            if (pVal < 0.0 || pVal > 255.0 || std::floor(pVal) != pVal) {
                return fail("MOT-SPEC-PRIORITY", "Invalid track priority integer.");
            }
            track.priority = static_cast<std::uint8_t>(pVal);
        }
        if (const auto* bm = tNode.get("blendMode"); bm && bm->isString()) {
            const auto& bmStr = std::get<std::string>(bm->data);
            if (bmStr == "override") track.blendMode = MotionBlendMode::Override;
            else if (bmStr == "additive") track.blendMode = MotionBlendMode::Additive;
            else return fail("MOT-SPEC-BLENDMODE", "Unsupported track blendMode: " + bmStr);
        }

        for (const auto& kNode : std::get<JsonArray>(kfs->data)) {
            if (!kNode.isObject()) return fail("MOT-SPEC-KEYFRAME", "Keyframe must be an object.");
            MotionKeyframeSpec kf;
            const auto* kt = kNode.get("time");
            if (!kt || !kt->isNumber()) return fail("MOT-SPEC-KEYFRAME", "Keyframe requires numeric time.");
            kf.time = static_cast<float>(std::get<double>(kt->data));

            if (const auto* r = kNode.get("rotationWxyz")) {
                glm::quat q;
                if (!parseQuatWxyz(r, q)) return fail("MOT-SPEC-KEY-QUAT", "rotationWxyz must be a 4-number array.");
                kf.rotationWxyz = q;
            }
            if (const auto* p = kNode.get("translationMeters")) {
                glm::vec3 v;
                if (!parseVec3(p, v)) return fail("MOT-SPEC-KEY-POS", "translationMeters must be a 3-number array.");
                kf.translationMeters = v;
            }
            if (const auto* s = kNode.get("scale")) {
                glm::vec3 v;
                if (!parseVec3(s, v)) return fail("MOT-SPEC-KEY-SCALE", "scale must be a 3-number array.");
                kf.scale = v;
            }
            if (const auto* interp = kNode.get("interpolation"); interp && interp->isString()) {
                const auto& iStr = std::get<std::string>(interp->data);
                if (iStr == "step") kf.interpolation = MotionInterpolation::Step;
                else if (iStr == "linear") kf.interpolation = MotionInterpolation::Linear;
                else if (iStr == "cubic_hermite") kf.interpolation = MotionInterpolation::CubicHermite;
                else return fail("MOT-SPEC-INTERP", "Unsupported interpolation: " + iStr);
            }
            track.keyframes.push_back(std::move(kf));
        }
        out.spec.tracks.push_back(std::move(track));
    }

    if (const auto* cNode = root.get("constraints")) {
        if (!cNode->isObject()) return fail("MOT-SPEC-CONSTRAINTS", "constraints must be an object.");
        if (const auto* fcArr = cNode->get("footContacts")) {
            if (!fcArr->isArray()) return fail("MOT-SPEC-CONSTRAINTS", "footContacts must be an array.");
            for (const auto& fcNode : std::get<JsonArray>(fcArr->data)) {
                const auto* bn = fcNode.get("boneName");
                const auto* st = fcNode.get("startTime");
                const auto* et = fcNode.get("endTime");
                const auto* lk = fcNode.get("lockPosition");
                if (!bn || !bn->isString() || !st || !st->isNumber() || !et || !et->isNumber() || !lk || !lk->isBool()) {
                    return fail("MOT-SPEC-CONSTRAINTS", "Malformed footContact entry.");
                }
                out.spec.constraints.footContacts.push_back({
                    std::get<std::string>(bn->data),
                    static_cast<float>(std::get<double>(st->data)),
                    static_cast<float>(std::get<double>(et->data)),
                    std::get<bool>(lk->data)});
            }
        }
        if (const auto* bcArr = cNode->get("bodyContacts")) {
            if (!bcArr->isArray()) return fail("MOT-SPEC-CONSTRAINTS", "bodyContacts must be an array.");
            for (const auto& bcNode : std::get<JsonArray>(bcArr->data)) {
                const auto* bn = bcNode.get("boneName");
                const auto* tlStr = bcNode.get("targetLabel");
                const auto* st = bcNode.get("startTime");
                const auto* et = bcNode.get("endTime");
                if (!bn || !bn->isString() || !tlStr || !tlStr->isString() || !st || !st->isNumber() || !et || !et->isNumber()) {
                    return fail("MOT-SPEC-CONSTRAINTS", "Malformed bodyContact entry.");
                }
                out.spec.constraints.bodyContacts.push_back({
                    std::get<std::string>(bn->data),
                    std::get<std::string>(tlStr->data),
                    static_cast<float>(std::get<double>(st->data)),
                    static_cast<float>(std::get<double>(et->data))});
            }
        }
    }

    if (const auto* peNode = root.get("partialEdit")) {
        if (!peNode->isObject()) return fail("MOT-SPEC-PARTIAL", "partialEdit must be an object.");
        if (!parseStringArray(peNode->get("lockedBones"), out.spec.partialEdit.lockedBones)) {
            return fail("MOT-SPEC-PARTIAL", "Invalid lockedBones.");
        }
        if (const auto* rng = peNode->get("editableTimeRange")) {
            if (!rng->isArray() || std::get<JsonArray>(rng->data).size() != 2) {
                return fail("MOT-SPEC-PARTIAL", "editableTimeRange must be a 2-element array.");
            }
            const auto& arr = std::get<JsonArray>(rng->data);
            if (!arr[0].isNumber() || !arr[1].isNumber()) {
                return fail("MOT-SPEC-PARTIAL", "editableTimeRange elements must be numbers.");
            }
            out.spec.partialEdit.hasEditableTimeRange = true;
            out.spec.partialEdit.editableStartTime = static_cast<float>(std::get<double>(arr[0].data));
            out.spec.partialEdit.editableEndTime = static_cast<float>(std::get<double>(arr[1].data));
        }
    }

    const auto* stNode = provNode->get("sourceType");
    const auto* licNode = provNode->get("license");
    if (!stNode || !stNode->isString() || !licNode || !licNode->isString()) {
        return fail("MOT-SPEC-PROVENANCE", "provenance requires string sourceType and license.");
    }
    const auto& srcStr = std::get<std::string>(stNode->data);
    if (srcStr == "ai_generated") out.spec.provenance.sourceType = MotionSourceType::AiGenerated;
    else if (srcStr == "bvh_import") out.spec.provenance.sourceType = MotionSourceType::BvhImport;
    else if (srcStr == "sl_anim") out.spec.provenance.sourceType = MotionSourceType::SlAnim;
    else if (srcStr == "mpfb2") out.spec.provenance.sourceType = MotionSourceType::Mpfb2;
    else if (srcStr == "fbx_import") out.spec.provenance.sourceType = MotionSourceType::FbxImport;
    else if (srcStr == "authored") out.spec.provenance.sourceType = MotionSourceType::Authored;
    else return fail("MOT-SPEC-PROVENANCE", "Unsupported sourceType: " + srcStr);

    out.spec.provenance.license = std::get<std::string>(licNode->data);
    if (const auto* au = provNode->get("author"); au && au->isString()) {
        out.spec.provenance.author = std::get<std::string>(au->data);
    }
    if (const auto* ai = provNode->get("aiModel"); ai && ai->isObject()) {
        AiModelMetadata meta;
        if (const auto* p = ai->get("provider"); p && p->isString()) meta.provider = std::get<std::string>(p->data);
        if (const auto* m = ai->get("modelId"); m && m->isString()) meta.modelId = std::get<std::string>(m->data);
        if (const auto* pr = ai->get("prompt"); pr && pr->isString()) meta.prompt = std::get<std::string>(pr->data);
        if (const auto* sd = ai->get("seed"); sd && sd->isNumber()) meta.seed = static_cast<std::int64_t>(std::get<double>(sd->data));
        out.spec.provenance.aiModel = std::move(meta);
    }

    auto val = validateMotionSpec(out.spec);
    out.diagnostics.insert(out.diagnostics.end(), val.diagnostics.begin(), val.diagnostics.end());
    out.success = val.valid;
    return out;
}

std::string serializeMotionSpecJson(const MotionSpec& spec) {
    std::ostringstream os;
    os << std::setprecision(7);
    os << "{\n";
    os << "  \"specVersion\": \"" << escapeJson(spec.specVersion) << "\",\n";
    os << "  \"motionId\": \"" << escapeJson(spec.motionId) << "\",\n";
    os << "  \"canonicalRigRef\": { \"rigId\": \"" << escapeJson(spec.canonicalRigRef.rigId)
       << "\", \"rigVersion\": \"" << escapeJson(spec.canonicalRigRef.rigVersion) << "\" },\n";
    os << "  \"semantics\": {\n";
    os << "    \"actionType\": \"" << toString(spec.semantics.actionType) << "\",\n";
    os << "    \"style\": \"" << escapeJson(spec.semantics.style) << "\",\n";
    os << "    \"speedMultiplier\": " << spec.semantics.speedMultiplier << ",\n";
    os << "    \"rhythmBpm\": " << spec.semantics.rhythmBpm << "\n";
    os << "  },\n";
    os << "  \"timeline\": {\n";
    os << "    \"durationSeconds\": " << spec.timeline.durationSeconds << ",\n";
    os << "    \"sampleRateHz\": " << spec.timeline.sampleRateHz << ",\n";
    os << "    \"loop\": { \"enabled\": " << (spec.timeline.loop.enabled ? "true" : "false")
       << ", \"inPointSeconds\": " << spec.timeline.loop.inPointSeconds
       << ", \"outPointSeconds\": " << spec.timeline.loop.outPointSeconds << " },\n";
    os << "    \"easeInSeconds\": " << spec.timeline.easeInSeconds << ",\n";
    os << "    \"easeOutSeconds\": " << spec.timeline.easeOutSeconds << "\n";
    os << "  },\n";
    os << "  \"rootMotion\": { \"mode\": \"" << toString(spec.rootMotion.mode)
       << "\", \"totalDisplacementMeters\": [" << spec.rootMotion.totalDisplacementMeters.x << ", "
       << spec.rootMotion.totalDisplacementMeters.y << ", " << spec.rootMotion.totalDisplacementMeters.z << "] },\n";
    os << "  \"tracks\": [\n";
    for (std::size_t ti = 0; ti < spec.tracks.size(); ++ti) {
        const auto& tr = spec.tracks[ti];
        os << "    {\n";
        os << "      \"boneName\": \"" << escapeJson(tr.boneName) << "\",\n";
        os << "      \"priority\": " << static_cast<unsigned>(tr.priority) << ",\n";
        os << "      \"blendMode\": \"" << toString(tr.blendMode) << "\",\n";
        os << "      \"keyframes\": [\n";
        for (std::size_t ki = 0; ki < tr.keyframes.size(); ++ki) {
            const auto& kf = tr.keyframes[ki];
            os << "        { \"time\": " << kf.time;
            if (kf.rotationWxyz) {
                os << ", \"rotationWxyz\": [" << kf.rotationWxyz->w << ", " << kf.rotationWxyz->x << ", "
                   << kf.rotationWxyz->y << ", " << kf.rotationWxyz->z << "]";
            }
            if (kf.translationMeters) {
                os << ", \"translationMeters\": [" << kf.translationMeters->x << ", " << kf.translationMeters->y
                   << ", " << kf.translationMeters->z << "]";
            }
            if (kf.scale) {
                os << ", \"scale\": [" << kf.scale->x << ", " << kf.scale->y << ", " << kf.scale->z << "]";
            }
            os << ", \"interpolation\": \"" << toString(kf.interpolation) << "\" }";
            if (ki + 1 < tr.keyframes.size()) os << ",";
            os << "\n";
        }
        os << "      ]\n";
        os << "    }";
        if (ti + 1 < spec.tracks.size()) os << ",";
        os << "\n";
    }
    os << "  ],\n";
    os << "  \"provenance\": { \"sourceType\": \"" << toString(spec.provenance.sourceType)
       << "\", \"license\": \"" << escapeJson(spec.provenance.license) << "\" }\n";
    os << "}\n";
    return os.str();
}

} // namespace uvw::motion
