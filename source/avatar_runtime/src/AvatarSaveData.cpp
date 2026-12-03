#include "uvw/runtime/avatar/AvatarSaveData.hpp"

#include <cctype>
#include <cmath>
#include <cstdlib>
#include <iomanip>
#include <sstream>

namespace uvw::runtime::avatar {

namespace {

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
        default: out += c; break;
        }
    }
    return out;
}

class JsonCursor {
public:
    explicit JsonCursor(std::string_view text) noexcept : _text(text) {}

    void skipWs() noexcept {
        while (_pos < _text.size() && std::isspace(static_cast<unsigned char>(_text[_pos]))) {
            ++_pos;
        }
    }

    bool consume(char expected) noexcept {
        skipWs();
        if (_pos < _text.size() && _text[_pos] == expected) {
            ++_pos;
            return true;
        }
        return false;
    }

    bool peek(char expected) noexcept {
        skipWs();
        return _pos < _text.size() && _text[_pos] == expected;
    }

    bool parseString(std::string& out) {
        skipWs();
        if (_pos >= _text.size() || _text[_pos] != '"') {
            return false;
        }
        ++_pos;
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
                case '"': out += '"'; break;
                case '\\': out += '\\'; break;
                case '/': out += '/'; break;
                case 'b': out += '\b'; break;
                case 'f': out += '\f'; break;
                case 'n': out += '\n'; break;
                case 'r': out += '\r'; break;
                case 't': out += '\t'; break;
                default: return false;
                }
            } else {
                out += c;
            }
        }
        return false;
    }

    bool parseFloat(float& out) {
        skipWs();
        if (_pos >= _text.size()) {
            return false;
        }
        const std::string sub(_text.substr(_pos));
        char* endPtr = nullptr;
        const float val = std::strtof(sub.c_str(), &endPtr);
        if (endPtr == sub.c_str() || !std::isfinite(val)) {
            return false;
        }
        _pos += static_cast<std::size_t>(endPtr - sub.c_str());
        out = val;
        return true;
    }

    bool parseFloatMap(std::map<std::string, float>& out) {
        out.clear();
        if (!consume('{')) {
            return false;
        }
        if (consume('}')) {
            return true;
        }
        while (true) {
            std::string k;
            float v = 0.0f;
            if (!parseString(k) || !consume(':') || !parseFloat(v)) {
                return false;
            }
            out[std::move(k)] = v;
            if (consume('}')) {
                return true;
            }
            if (!consume(',')) {
                return false;
            }
        }
    }

private:
    std::string_view _text;
    std::size_t _pos = 0;
};

void writeFloatMap(std::ostringstream& oss, const std::map<std::string, float>& m) {
    oss << '{';
    bool first = true;
    for (const auto& [k, v] : m) {
        if (!first) {
            oss << ',';
        }
        first = false;
        oss << '"' << escapeJson(k) << "\":" << std::setprecision(7) << v;
    }
    oss << '}';
}

} // namespace

std::string serializeAvatarSaveData(const AvatarSaveData& data) {
    std::ostringstream oss;
    oss << '{'
        << "\"avatarUuid\":\"" << escapeJson(data.avatarUuid) << "\","
        << "\"origin\":\"" << uvw::asset::toString(data.origin) << "\","
        << "\"assetVersion\":\"" << escapeJson(data.assetVersion) << "\","
        << "\"morphParamVersion\":\"" << escapeJson(data.morphParamVersion) << "\","
        << "\"activeSkinId\":\"" << escapeJson(data.activeSkinId) << "\","
        << "\"morphWeights\":";
    writeFloatMap(oss, data.morphWeights);
    oss << ",\"expressionWeights\":";
    writeFloatMap(oss, data.expressionWeights);
    oss << '}';
    return oss.str();
}

bool deserializeAvatarSaveData(
    std::string_view jsonText,
    AvatarSaveData& out,
    std::string* errorOut) {
    AvatarSaveData parsed;
    JsonCursor cur(jsonText);
    if (!cur.consume('{')) {
        if (errorOut) *errorOut = "Expected '{' at start of AvatarSaveData JSON.";
        return false;
    }

    bool hasOrigin = false;
    bool hasAssetVersion = false;
    bool hasMorphParamVersion = false;

    if (!cur.peek('}')) {
        while (true) {
            std::string key;
            if (!cur.parseString(key) || !cur.consume(':')) {
                if (errorOut) *errorOut = "Malformed key/colon in AvatarSaveData JSON.";
                return false;
            }

            if (key == "avatarUuid") {
                if (!cur.parseString(parsed.avatarUuid)) {
                    if (errorOut) *errorOut = "Invalid avatarUuid string.";
                    return false;
                }
            } else if (key == "origin") {
                std::string originStr;
                if (!cur.parseString(originStr)) {
                    if (errorOut) *errorOut = "Invalid origin string.";
                    return false;
                }
                if (originStr == "NativeMakeHuman") {
                    parsed.origin = uvw::asset::AvatarOrigin::NativeMakeHuman;
                } else if (originStr == "ImportedExternal") {
                    parsed.origin = uvw::asset::AvatarOrigin::ImportedExternal;
                } else {
                    if (errorOut) *errorOut = "Unknown AvatarOrigin: " + originStr;
                    return false;
                }
                hasOrigin = true;
            } else if (key == "assetVersion") {
                if (!cur.parseString(parsed.assetVersion) || parsed.assetVersion.empty()) {
                    if (errorOut) *errorOut = "Invalid or empty assetVersion.";
                    return false;
                }
                hasAssetVersion = true;
            } else if (key == "morphParamVersion") {
                if (!cur.parseString(parsed.morphParamVersion) || parsed.morphParamVersion.empty()) {
                    if (errorOut) *errorOut = "Invalid or empty morphParamVersion.";
                    return false;
                }
                hasMorphParamVersion = true;
            } else if (key == "activeSkinId") {
                if (!cur.parseString(parsed.activeSkinId)) {
                    if (errorOut) *errorOut = "Invalid activeSkinId string.";
                    return false;
                }
            } else if (key == "morphWeights") {
                if (!cur.parseFloatMap(parsed.morphWeights)) {
                    if (errorOut) *errorOut = "Invalid morphWeights map.";
                    return false;
                }
            } else if (key == "expressionWeights") {
                if (!cur.parseFloatMap(parsed.expressionWeights)) {
                    if (errorOut) *errorOut = "Invalid expressionWeights map.";
                    return false;
                }
            } else {
                if (errorOut) *errorOut = "Unexpected field in AvatarSaveData: " + key;
                return false;
            }

            if (cur.consume('}')) {
                break;
            }
            if (!cur.consume(',')) {
                if (errorOut) *errorOut = "Expected ',' or '}' in AvatarSaveData JSON.";
                return false;
            }
        }
    } else {
        cur.consume('}');
    }

    if (!hasOrigin || !hasAssetVersion || !hasMorphParamVersion) {
        if (errorOut) *errorOut = "AvatarSaveData missing required origin, assetVersion, or morphParamVersion.";
        return false;
    }

    out = std::move(parsed);
    return true;
}

} // namespace uvw::runtime::avatar
