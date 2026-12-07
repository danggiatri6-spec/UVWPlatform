#include "uvw/runtime/avatar/SkinPackage.hpp"

#include <cctype>
#include <fstream>
#include <optional>
#include <sstream>

namespace uvw::runtime::avatar {

namespace {

class SkinJsonCursor {
public:
    explicit SkinJsonCursor(std::string_view text) noexcept : _text(text) {}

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

    bool skipValue() {
        skipWs();
        if (_pos >= _text.size()) return false;
        const char c = _text[_pos];
        if (c == '"') {
            std::string dummy;
            return parseString(dummy);
        }
        if (c == '{') {
            consume('{');
            if (consume('}')) return true;
            while (true) {
                std::string k;
                if (!parseString(k) || !consume(':') || !skipValue()) return false;
                if (consume('}')) return true;
                if (!consume(',')) return false;
            }
        }
        if (c == '[') {
            consume('[');
            if (consume(']')) return true;
            while (true) {
                if (!skipValue()) return false;
                if (consume(']')) return true;
                if (!consume(',')) return false;
            }
        }
        while (_pos < _text.size() && _text[_pos] != ',' && _text[_pos] != '}' && _text[_pos] != ']' &&
               !std::isspace(static_cast<unsigned char>(_text[_pos]))) {
            ++_pos;
        }
        return true;
    }

    bool parseZone(SkinZoneSpec& out) {
        if (!consume('{')) return false;
        if (consume('}')) return true;
        while (true) {
            std::string k;
            if (!parseString(k) || !consume(':')) return false;
            if (k == "baseColorUri") {
                if (!parseString(out.baseColorUri)) return false;
            } else if (k == "sha256") {
                if (!parseString(out.sha256)) return false;
            } else if (k == "normalUri") {
                if (!parseString(out.normalUri)) return false;
            } else if (k == "normalSha256") {
                if (!parseString(out.normalSha256)) return false;
            } else if (k == "metallicRoughnessUri") {
                if (!parseString(out.metallicRoughnessUri)) return false;
            } else if (k == "metallicRoughnessSha256") {
                if (!parseString(out.metallicRoughnessSha256)) return false;
            } else {
                if (!skipValue()) return false;
            }
            if (consume('}')) return true;
            if (!consume(',')) return false;
        }
    }

private:
    std::string_view _text;
    std::size_t _pos = 0;
};

std::optional<std::uint32_t> findMaterialByRole(
    const uvw::asset::AvatarAsset& asset,
    uvw::asset::MaterialSemanticRole role) noexcept {
    for (std::uint32_t i = 0; i < asset.materials.size(); ++i) {
        if (asset.materials[i].semanticRole == role) {
            return i;
        }
    }
    return std::nullopt;
}

RuntimeSkinOverride buildOverride(
    std::uint32_t materialIdx,
    SkinZone zone,
    const std::string& prefixId,
    const SkinZoneSpec& spec) {
    RuntimeSkinOverride ov;
    ov.targetMaterialIndex = materialIdx;
    ov.zone = zone;
    ov.baseColorTexture = uvw::asset::ResourceRef{
        prefixId + "_albedo",
        spec.baseColorUri,
        0,
        spec.sha256,
        "image/png",
    };
    if (!spec.normalUri.empty()) {
        ov.normalTexture = uvw::asset::ResourceRef{
            prefixId + "_normal",
            spec.normalUri,
            0,
            spec.normalSha256,
            "image/png",
        };
    }
    if (!spec.metallicRoughnessUri.empty()) {
        ov.metallicRoughnessTexture = uvw::asset::ResourceRef{
            prefixId + "_mr",
            spec.metallicRoughnessUri,
            0,
            spec.metallicRoughnessSha256,
            "image/png",
        };
    }
    return ov;
}

} // namespace

bool parseSkinPackageJson(
    std::string_view jsonText,
    SkinPackageManifest& out,
    std::string* errorOut) {
    SkinPackageManifest parsed;
    SkinJsonCursor cur(jsonText);
    if (!cur.consume('{')) {
        if (errorOut) *errorOut = "Expected '{' at start of SkinPackage JSON.";
        return false;
    }

    if (!cur.peek('}')) {
        while (true) {
            std::string key;
            if (!cur.parseString(key) || !cur.consume(':')) {
                if (errorOut) *errorOut = "Malformed key/colon in SkinPackage JSON.";
                return false;
            }
            if (key == "format") {
                if (!cur.parseString(parsed.format)) return false;
            } else if (key == "layout") {
                if (!cur.parseString(parsed.layout)) return false;
            } else if (key == "skinId") {
                if (!cur.parseString(parsed.skinId)) return false;
            } else if (key == "displayName") {
                if (!cur.parseString(parsed.displayName)) return false;
            } else if (key == "author") {
                if (!cur.parseString(parsed.author)) return false;
            } else if (key == "targetTopology") {
                if (!cur.parseString(parsed.targetTopology)) return false;
            } else if (key == "zones") {
                if (!cur.consume('{')) {
                    if (errorOut) *errorOut = "Expected '{' for zones.";
                    return false;
                }
                if (!cur.peek('}')) {
                    while (true) {
                        std::string zoneName;
                        if (!cur.parseString(zoneName) || !cur.consume(':')) return false;
                        if (zoneName == "HeadSkin") {
                            SkinZoneSpec spec;
                            if (!cur.parseZone(spec)) return false;
                            parsed.headSkin = std::move(spec);
                        } else if (zoneName == "BodySkin") {
                            SkinZoneSpec spec;
                            if (!cur.parseZone(spec)) return false;
                            parsed.bodySkin = std::move(spec);
                        } else {
                            if (!cur.skipValue()) return false;
                        }
                        if (cur.consume('}')) break;
                        if (!cur.consume(',')) return false;
                    }
                } else {
                    cur.consume('}');
                }
            } else {
                if (!cur.skipValue()) return false;
            }

            if (cur.consume('}')) break;
            if (!cur.consume(',')) return false;
        }
    } else {
        cur.consume('}');
    }

    if (parsed.format != "uvw-skin-override-v1") {
        if (errorOut) *errorOut = "Unsupported SkinPackage format: " + parsed.format;
        return false;
    }
    if (!parsed.headSkin.has_value() && !parsed.bodySkin.has_value()) {
        if (errorOut) *errorOut = "SkinPackage must contain at least HeadSkin or BodySkin.";
        return false;
    }

    out = std::move(parsed);
    return true;
}

namespace {

std::string escapeSkinJson(std::string_view s) {
    std::string out;
    out.reserve(s.size() + 4);
    for (char c : s) {
        switch (c) {
        case '"': out += "\\\""; break;
        case '\\': out += "\\\\"; break;
        case '\n': out += "\\n"; break;
        case '\r': out += "\\r"; break;
        case '\t': out += "\\t"; break;
        default: out += c; break;
        }
    }
    return out;
}

void writeZoneJson(std::ostringstream& oss, const SkinZoneSpec& z) {
    oss << "{ \"baseColorUri\": \"" << escapeSkinJson(z.baseColorUri) << "\"";
    if (!z.sha256.empty()) {
        oss << ", \"sha256\": \"" << escapeSkinJson(z.sha256) << "\"";
    }
    if (!z.normalUri.empty()) {
        oss << ", \"normalUri\": \"" << escapeSkinJson(z.normalUri) << "\"";
        if (!z.normalSha256.empty()) {
            oss << ", \"normalSha256\": \"" << escapeSkinJson(z.normalSha256) << "\"";
        }
    }
    if (!z.metallicRoughnessUri.empty()) {
        oss << ", \"metallicRoughnessUri\": \"" << escapeSkinJson(z.metallicRoughnessUri) << "\"";
        if (!z.metallicRoughnessSha256.empty()) {
            oss << ", \"metallicRoughnessSha256\": \"" << escapeSkinJson(z.metallicRoughnessSha256) << "\"";
        }
    }
    oss << " }";
}

SkinZoneSpec zoneFromOverride(const RuntimeSkinOverride& ov) {
    SkinZoneSpec spec;
    if (ov.baseColorTexture) {
        spec.baseColorUri = ov.baseColorTexture->uri;
        spec.sha256 = ov.baseColorTexture->sha256;
    }
    if (ov.normalTexture) {
        spec.normalUri = ov.normalTexture->uri;
        spec.normalSha256 = ov.normalTexture->sha256;
    }
    if (ov.metallicRoughnessTexture) {
        spec.metallicRoughnessUri = ov.metallicRoughnessTexture->uri;
        spec.metallicRoughnessSha256 = ov.metallicRoughnessTexture->sha256;
    }
    return spec;
}

} // namespace

std::string serializeSkinPackageJson(const SkinPackageManifest& skin) {
    std::ostringstream oss;
    oss << "{\n"
        << "  \"format\": \"" << escapeSkinJson(skin.format) << "\",\n"
        << "  \"layout\": \"" << escapeSkinJson(skin.layout) << "\",\n"
        << "  \"skinId\": \"" << escapeSkinJson(skin.skinId) << "\",\n"
        << "  \"displayName\": \"" << escapeSkinJson(skin.displayName) << "\",\n"
        << "  \"author\": \"" << escapeSkinJson(skin.author) << "\",\n"
        << "  \"targetTopology\": \"" << escapeSkinJson(skin.targetTopology) << "\",\n"
        << "  \"zones\": {\n";
    bool firstZone = true;
    if (skin.headSkin.has_value()) {
        oss << "    \"HeadSkin\": ";
        writeZoneJson(oss, *skin.headSkin);
        firstZone = false;
    }
    if (skin.bodySkin.has_value()) {
        if (!firstZone) oss << ",\n";
        oss << "    \"BodySkin\": ";
        writeZoneJson(oss, *skin.bodySkin);
    }
    oss << "\n  }\n}\n";
    return oss.str();
}

bool exportSkinPackageFromInstance(
    const AvatarInstance& source,
    const std::string& skinId,
    const std::string& displayName,
    const std::string& author,
    SkinPackageManifest& outSkin,
    std::string* errorOut) {
    if (!source.isReady() || !source.asset()) {
        if (errorOut) *errorOut = "AvatarInstance is not ready.";
        return false;
    }

    const auto& asset = *source.asset();
    SkinPackageManifest pkg;
    pkg.format = "uvw-skin-override-v1";
    pkg.layout = "two-part";
    pkg.skinId = skinId;
    pkg.displayName = displayName;
    pkg.author = author;
    pkg.targetTopology = asset.nativeManifest.topologyStandard;

    if (const auto headIdx = findMaterialByRole(asset, uvw::asset::MaterialSemanticRole::HeadSkin)) {
        if (const auto* ov = source.appearanceState().findSkinOverride(*headIdx)) {
            if (ov->baseColorTexture) {
                pkg.headSkin = zoneFromOverride(*ov);
            }
        }
    }
    if (const auto bodyIdx = findMaterialByRole(asset, uvw::asset::MaterialSemanticRole::BodySkin)) {
        if (const auto* ov = source.appearanceState().findSkinOverride(*bodyIdx)) {
            if (ov->baseColorTexture) {
                pkg.bodySkin = zoneFromOverride(*ov);
            }
        }
    }

    if (!pkg.headSkin.has_value() && !pkg.bodySkin.has_value()) {
        if (errorOut) *errorOut = "No active HeadSkin or BodySkin textures found on AvatarInstance.";
        return false;
    }

    outSkin = std::move(pkg);
    return true;
}

bool saveSkinPackageToFile(
    const std::filesystem::path& filePath,
    const SkinPackageManifest& skin,
    std::string* errorOut) {
    if (!skin.headSkin.has_value() && !skin.bodySkin.has_value()) {
        if (errorOut) *errorOut = "Cannot save empty SkinPackageManifest.";
        return false;
    }
    std::error_code ec;
    if (filePath.has_parent_path()) {
        std::filesystem::create_directories(filePath.parent_path(), ec);
    }
    std::ofstream ofs(filePath, std::ios::binary | std::ios::trunc);
    if (!ofs.is_open()) {
        if (errorOut) *errorOut = "Failed to open skin package file for writing.";
        return false;
    }
    const std::string json = serializeSkinPackageJson(skin);
    ofs.write(json.data(), static_cast<std::streamsize>(json.size()));
    if (!ofs.good()) {
        if (errorOut) *errorOut = "Failed while writing skin package file.";
        return false;
    }
    return true;
}

bool loadSkinPackageFromFile(
    const std::filesystem::path& filePath,
    SkinPackageManifest& out,
    std::string* errorOut) {
    std::ifstream ifs(filePath, std::ios::binary);
    if (!ifs.is_open()) {
        if (errorOut) *errorOut = "Failed to open skin package file for reading.";
        return false;
    }
    std::ostringstream ss;
    ss << ifs.rdbuf();
    return parseSkinPackageJson(ss.str(), out, errorOut);
}

bool applySkinPackage(
    const SkinPackageManifest& skin,
    AvatarInstance& target,
    std::string* errorOut) {
    if (!target.isReady() || !target.asset()) {
        if (errorOut) *errorOut = "AvatarInstance is not ready.";
        return false;
    }
    const auto& asset = *target.asset();
    if (!skin.targetTopology.empty() &&
        asset.nativeManifest.topologyStandard != skin.targetTopology) {
        if (errorOut) {
            *errorOut = "SkinPackage targetTopology '" + skin.targetTopology +
                        "' mismatches body topology '" + asset.nativeManifest.topologyStandard + "'.";
        }
        return false;
    }

    if (skin.format != "uvw-skin-override-v1" || skin.layout != "two-part") {
        if (errorOut) *errorOut = "Unsupported SkinPackage format or layout.";
        return false;
    }
    if (!skin.headSkin.has_value() && !skin.bodySkin.has_value()) {
        if (errorOut) *errorOut = "SkinPackage contains no skin zones.";
        return false;
    }

    // Resolve and validate every requested zone before mutating per-instance state.
    const auto headMat = skin.headSkin.has_value()
        ? findMaterialByRole(asset, uvw::asset::MaterialSemanticRole::HeadSkin)
        : std::nullopt;
    const auto bodyMat = skin.bodySkin.has_value()
        ? findMaterialByRole(asset, uvw::asset::MaterialSemanticRole::BodySkin)
        : std::nullopt;

    if (skin.headSkin.has_value() && !headMat.has_value()) {
        if (errorOut) *errorOut = "Target body has no MaterialSemanticRole::HeadSkin slot.";
        return false;
    }
    if (skin.bodySkin.has_value() && !bodyMat.has_value()) {
        if (errorOut) *errorOut = "Target body has no MaterialSemanticRole::BodySkin slot.";
        return false;
    }
    if (headMat.has_value() && bodyMat.has_value() && *headMat == *bodyMat) {
        if (errorOut) *errorOut = "HeadSkin and BodySkin resolve to the same material slot.";
        return false;
    }
    if ((skin.headSkin.has_value() && skin.headSkin->baseColorUri.empty()) ||
        (skin.bodySkin.has_value() && skin.bodySkin->baseColorUri.empty())) {
        if (errorOut) *errorOut = "Each SkinPackage zone must provide a non-empty baseColorUri.";
        return false;
    }

    const std::string idPrefix = skin.skinId.empty() ? "skin_pkg" : skin.skinId;
    std::optional<RuntimeSkinOverride> previousHead;
    std::optional<RuntimeSkinOverride> previousBody;
    if (headMat.has_value()) {
        if (const auto* old = target.appearanceState().findSkinOverride(*headMat)) previousHead = *old;
    }
    if (bodyMat.has_value()) {
        if (const auto* old = target.appearanceState().findSkinOverride(*bodyMat)) previousBody = *old;
    }

    if (headMat.has_value() && !target.appearanceState().setSkinOverride(
            buildOverride(*headMat, SkinZone::Head, idPrefix + "_head", *skin.headSkin), asset)) {
        if (errorOut) *errorOut = "Failed to apply HeadSkin override after preflight.";
        return false;
    }
    if (bodyMat.has_value() && !target.appearanceState().setSkinOverride(
            buildOverride(*bodyMat, SkinZone::Body, idPrefix + "_body", *skin.bodySkin), asset)) {
        // Restore both previous values so a failed two-zone application is all-or-nothing.
        if (headMat.has_value()) {
            if (previousHead.has_value()) target.appearanceState().setSkinOverride(*previousHead, asset);
            else target.appearanceState().clearSkinOverride(*headMat);
        }
        if (bodyMat.has_value()) {
            if (previousBody.has_value()) target.appearanceState().setSkinOverride(*previousBody, asset);
            else target.appearanceState().clearSkinOverride(*bodyMat);
        }
        if (errorOut) *errorOut = "Failed to apply BodySkin override; previous skin state was restored.";
        return false;
    }

    return true;
}

} // namespace uvw::runtime::avatar
