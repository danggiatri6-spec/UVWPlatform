#include "uvw/runtime/avatar/SkinPackage.hpp"

#include <algorithm>
#include <cctype>
#include <charconv>
#include <cstdint>
#include <fstream>
#include <optional>
#include <sstream>
#include <unordered_set>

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

    bool atEnd() noexcept {
        skipWs();
        return _pos == _text.size();
    }

    bool parseUInt32(std::uint32_t& out) {
        skipWs();
        if (_pos >= _text.size()) return false;
        const char* begin = _text.data() + _pos;
        const char* end = _text.data() + _text.size();
        std::uint32_t value = 0;
        const auto result = std::from_chars(begin, end, value);
        if (result.ec != std::errc{} || result.ptr == begin) return false;
        _pos = static_cast<std::size_t>(result.ptr - _text.data());
        out = value;
        return true;
    }
    bool parseString(std::string& out) {
        skipWs();
        if (_pos >= _text.size() || _text[_pos] != '"') return false;
        ++_pos;
        out.clear();
        while (_pos < _text.size()) {
            const unsigned char c = static_cast<unsigned char>(_text[_pos++]);
            if (c == '"') return true;
            if (c < 0x20u) return false;
            if (c != '\\') {
                out += static_cast<char>(c);
                continue;
            }
            if (_pos >= _text.size()) return false;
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
            case 'u': {
                std::uint32_t codePoint = 0;
                if (!parseHex4(codePoint)) return false;
                if (codePoint >= 0xD800u && codePoint <= 0xDBFFu) {
                    if (_pos + 2 > _text.size() || _text[_pos] != '\\' || _text[_pos + 1] != 'u') return false;
                    _pos += 2;
                    std::uint32_t low = 0;
                    if (!parseHex4(low) || low < 0xDC00u || low > 0xDFFFu) return false;
                    codePoint = 0x10000u + ((codePoint - 0xD800u) << 10u) + (low - 0xDC00u);
                } else if (codePoint >= 0xDC00u && codePoint <= 0xDFFFu) {
                    return false;
                }
                appendUtf8(out, codePoint);
                break;
            }
            default: return false;
            }
        }
        return false;
    }

    bool skipValue(unsigned depth = 0) {
        if (depth > 64) return false;
        skipWs();
        if (_pos >= _text.size()) return false;
        const char c = _text[_pos];
        if (c == '"') {
            std::string dummy;
            return parseString(dummy);
        }
        if (c == '{') {
            ++_pos;
            if (consume('}')) return true;
            while (true) {
                std::string key;
                if (!parseString(key) || !consume(':') || !skipValue(depth + 1)) return false;
                if (consume('}')) return true;
                if (!consume(',')) return false;
            }
        }
        if (c == '[') {
            ++_pos;
            if (consume(']')) return true;
            while (true) {
                if (!skipValue(depth + 1)) return false;
                if (consume(']')) return true;
                if (!consume(',')) return false;
            }
        }
        if (_text.substr(_pos, 4) == "true") { _pos += 4; return true; }
        if (_text.substr(_pos, 5) == "false") { _pos += 5; return true; }
        if (_text.substr(_pos, 4) == "null") { _pos += 4; return true; }
        return skipNumber();
    }

    bool skipNumber() {
        const std::size_t begin = _pos;
        if (_pos < _text.size() && _text[_pos] == '-') ++_pos;
        if (_pos >= _text.size()) return false;
        if (_text[_pos] == '0') {
            ++_pos;
        } else if (_text[_pos] >= '1' && _text[_pos] <= '9') {
            while (_pos < _text.size() && _text[_pos] >= '0' && _text[_pos] <= '9') ++_pos;
        } else {
            _pos = begin;
            return false;
        }
        if (_pos < _text.size() && _text[_pos] == '.') {
            ++_pos;
            const std::size_t fractionBegin = _pos;
            while (_pos < _text.size() && _text[_pos] >= '0' && _text[_pos] <= '9') ++_pos;
            if (_pos == fractionBegin) { _pos = begin; return false; }
        }
        if (_pos < _text.size() && (_text[_pos] == 'e' || _text[_pos] == 'E')) {
            ++_pos;
            if (_pos < _text.size() && (_text[_pos] == '+' || _text[_pos] == '-')) ++_pos;
            const std::size_t exponentBegin = _pos;
            while (_pos < _text.size() && _text[_pos] >= '0' && _text[_pos] <= '9') ++_pos;
            if (_pos == exponentBegin) { _pos = begin; return false; }
        }
        return _pos > begin;
    }

    bool parseZone(SkinZoneSpec& out) {
        if (!consume('{')) return false;
        if (consume('}')) return true;
        std::unordered_set<std::string> keys;
        while (true) {
            std::string k;
            if (!parseString(k) || !keys.insert(k).second || !consume(':')) return false;
            if (k == "baseColorUri") {
                if (!parseString(out.baseColorUri)) return false;
            } else if (k == "mediaType") {
                if (!parseString(out.baseColorMediaType)) return false;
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
            } else if (k == "texCoordSet") {
                std::uint32_t uvSet = 0;
                if (!parseUInt32(uvSet) || uvSet > 2u) return false;
                out.texCoordSet = uvSet;
            } else {
                if (!skipValue()) return false;
            }
            if (consume('}')) return true;
            if (!consume(',')) return false;
        }
    }

private:
    bool parseHex4(std::uint32_t& value) {
        if (_pos + 4 > _text.size()) return false;
        value = 0;
        for (int i = 0; i < 4; ++i) {
            const char c = _text[_pos++];
            value <<= 4u;
            if (c >= '0' && c <= '9') value |= static_cast<std::uint32_t>(c - '0');
            else if (c >= 'a' && c <= 'f') value |= static_cast<std::uint32_t>(c - 'a' + 10);
            else if (c >= 'A' && c <= 'F') value |= static_cast<std::uint32_t>(c - 'A' + 10);
            else return false;
        }
        return true;
    }

    static void appendUtf8(std::string& out, std::uint32_t cp) {
        if (cp <= 0x7Fu) {
            out.push_back(static_cast<char>(cp));
        } else if (cp <= 0x7FFu) {
            out.push_back(static_cast<char>(0xC0u | (cp >> 6u)));
            out.push_back(static_cast<char>(0x80u | (cp & 0x3Fu)));
        } else if (cp <= 0xFFFFu) {
            out.push_back(static_cast<char>(0xE0u | (cp >> 12u)));
            out.push_back(static_cast<char>(0x80u | ((cp >> 6u) & 0x3Fu)));
            out.push_back(static_cast<char>(0x80u | (cp & 0x3Fu)));
        } else {
            out.push_back(static_cast<char>(0xF0u | (cp >> 18u)));
            out.push_back(static_cast<char>(0x80u | ((cp >> 12u) & 0x3Fu)));
            out.push_back(static_cast<char>(0x80u | ((cp >> 6u) & 0x3Fu)));
            out.push_back(static_cast<char>(0x80u | (cp & 0x3Fu)));
        }
    }

    std::string_view _text;
    std::size_t _pos = 0;
};

std::optional<std::uint32_t> findUniqueMaterialByRole(
    const uvw::asset::AvatarAsset& asset,
    uvw::asset::MaterialSemanticRole role) noexcept {
    std::optional<std::uint32_t> match;
    for (std::uint32_t i = 0; i < asset.materials.size(); ++i) {
        if (asset.materials[i].semanticRole != role) continue;
        if (match.has_value()) return std::nullopt;
        match = i;
    }
    return match;
}

bool materialHasSourceTopology(
    const uvw::asset::AvatarAsset& asset,
    std::uint32_t materialIndex,
    std::string_view expectedTopology,
    std::string_view expectedVersion) noexcept {
    if (expectedTopology.empty()) return true;
    bool found = false;
    for (const auto& mesh : asset.meshes) {
        const auto check = [&]() {
            found = true;
            return mesh.sourceTopologyId == expectedTopology &&
                   (expectedVersion.empty() || mesh.sourceTopologyVersion == expectedVersion);
        };
        if (mesh.submeshes.empty()) {
            if (materialIndex == 0u && !check()) return false;
        } else {
            for (const auto& range : mesh.submeshes) {
                if (range.materialIndex == materialIndex && !check()) return false;
            }
        }
    }
    return found;
}

bool materialHasUvSet(
    const uvw::asset::AvatarAsset& asset, std::uint32_t materialIndex, std::uint32_t uvSet) noexcept {
    if (uvSet > 2u) return false;
    bool found = false;
    for (const auto& mesh : asset.meshes) {
        const auto supports = [&]() {
            const std::size_t n = mesh.vertexCount();
            return uvSet == 0u ? mesh.texCoords0.size() == n :
                   uvSet == 1u ? mesh.texCoords1.size() == n : mesh.texCoords2.size() == n;
        };
        if (mesh.submeshes.empty()) {
            if (materialIndex == 0u) { found = true; if (!supports()) return false; }
        } else {
            for (const auto& range : mesh.submeshes)
                if (range.materialIndex == materialIndex) { found = true; if (!supports()) return false; }
        }
    }
    return found;
}

RuntimeSkinOverride buildOverride(
    std::uint32_t materialIdx,
    SkinZone zone,
    const std::string& prefixId,
    const SkinZoneSpec& spec) {
    RuntimeSkinOverride ov;
    ov.targetMaterialIndex = materialIdx;
    ov.zone = zone;
    ov.texCoordSet = spec.texCoordSet.value_or(0u); // legacy v1 default
    ov.baseColorTexture = uvw::asset::ResourceRef{
        prefixId + "_albedo",
        spec.baseColorUri,
        0,
        spec.sha256,
        spec.baseColorMediaType.empty() ? "image/png" : spec.baseColorMediaType,
        {},
    };
    if (!spec.normalUri.empty()) {
        ov.normalTexture = uvw::asset::ResourceRef{
            prefixId + "_normal",
            spec.normalUri,
            0,
            spec.normalSha256,
            "image/png",
            {},
        };
    }
    if (!spec.metallicRoughnessUri.empty()) {
        ov.metallicRoughnessTexture = uvw::asset::ResourceRef{
            prefixId + "_mr",
            spec.metallicRoughnessUri,
            0,
            spec.metallicRoughnessSha256,
            "image/png",
            {},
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

    bool zonesSeen = false;
    std::unordered_set<std::string> rootKeys;
    if (!cur.peek('}')) {
        while (true) {
            std::string key;
            if (!cur.parseString(key) || !cur.consume(':')) {
                if (errorOut) *errorOut = "Malformed key/colon in SkinPackage JSON.";
                return false;
            }
            if (!rootKeys.insert(key).second) {
                if (errorOut) *errorOut = "SkinPackage contains duplicate JSON key: " + key;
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
            } else if (key == "targetSourceTopology") {
                if (!cur.parseString(parsed.targetSourceTopology)) return false;
            } else if (key == "targetSourceTopologyVersion") {
                if (!cur.parseString(parsed.targetSourceTopologyVersion)) return false;
            } else if (key == "zones") {
                if (zonesSeen) {
                    if (errorOut) *errorOut = "SkinPackage contains duplicate zones objects.";
                    return false;
                }
                zonesSeen = true;
                if (!cur.consume('{')) {
                    if (errorOut) *errorOut = "Expected '{' for zones.";
                    return false;
                }
                bool headSeen = false;
                bool bodySeen = false;
                std::unordered_set<std::string> zoneKeys;
                if (!cur.peek('}')) {
                    while (true) {
                        std::string zoneName;
                        if (!cur.parseString(zoneName) || !zoneKeys.insert(zoneName).second || !cur.consume(':')) {
                            if (errorOut) *errorOut = "SkinPackage contains a duplicate or malformed zone key.";
                            return false;
                        }
                        if (zoneName == "HeadSkin") {
                            if (headSeen) {
                                if (errorOut) *errorOut = "SkinPackage contains duplicate HeadSkin zones.";
                                return false;
                            }
                            headSeen = true;
                            SkinZoneSpec spec;
                            if (!cur.parseZone(spec)) return false;
                            parsed.headSkin = std::move(spec);
                        } else if (zoneName == "BodySkin") {
                            if (bodySeen) {
                                if (errorOut) *errorOut = "SkinPackage contains duplicate BodySkin zones.";
                                return false;
                            }
                            bodySeen = true;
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

    if (!cur.atEnd()) {
        if (errorOut) *errorOut = "Unexpected trailing data after SkinPackage JSON object.";
        return false;
    }
    if (parsed.format != "uvw-skin-override-v1") {
        if (errorOut) *errorOut = "Unsupported SkinPackage format: " + parsed.format;
        return false;
    }
    if (!parsed.headSkin.has_value() && !parsed.bodySkin.has_value()) {
        if (errorOut) *errorOut = "SkinPackage must contain at least HeadSkin or BodySkin.";
        return false;
    }
    const auto validZone = [](const SkinZoneSpec& zone) {
        return !zone.baseColorUri.empty() &&
               (!zone.texCoordSet.has_value() || *zone.texCoordSet <= 2u);
    };
    if ((parsed.headSkin && !validZone(*parsed.headSkin)) ||
        (parsed.bodySkin && !validZone(*parsed.bodySkin))) {
        if (errorOut) *errorOut = "SkinPackage zones require a baseColorUri and a supported texCoordSet (0..2).";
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
    if (!z.baseColorMediaType.empty()) {
        oss << ", \"mediaType\": \"" << escapeSkinJson(z.baseColorMediaType) << "\"";
    }
    if (z.texCoordSet) oss << ", \"texCoordSet\": " << *z.texCoordSet;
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

SkinZoneSpec zoneFromOverride(const RuntimeSkinOverride& ov, std::uint32_t materialUvSet) {
    SkinZoneSpec spec;
    if (ov.texCoordSet) {
        spec.texCoordSet = ov.texCoordSet;
    } else if (materialUvSet > 0u) {
        spec.texCoordSet = materialUvSet;
    }
    if (ov.baseColorTexture) {
        spec.baseColorUri = ov.baseColorTexture->uri;
        spec.baseColorMediaType = ov.baseColorTexture->mediaType;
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
        << "  \"targetSourceTopology\": \"" << escapeSkinJson(skin.targetSourceTopology) << "\",\n"
        << "  \"targetSourceTopologyVersion\": \"" << escapeSkinJson(skin.targetSourceTopologyVersion) << "\",\n"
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
    const auto headRole = findUniqueMaterialByRole(asset, uvw::asset::MaterialSemanticRole::HeadSkin);
    const auto bodyRole = findUniqueMaterialByRole(asset, uvw::asset::MaterialSemanticRole::BodySkin);
    bool sourceTopologyMismatch = false;
    for (const auto& mesh : asset.meshes) {
        const auto usesMaterial = [&](std::uint32_t materialIndex) {
            if (mesh.submeshes.empty()) return materialIndex == 0u;
            return std::any_of(mesh.submeshes.begin(), mesh.submeshes.end(),
                [&](const uvw::asset::SubmeshRange& range) { return range.materialIndex == materialIndex; });
        };
        const bool isSkinMesh = (headRole && usesMaterial(*headRole)) || (bodyRole && usesMaterial(*bodyRole));
        if (!isSkinMesh) continue;
        if (mesh.sourceTopologyId.empty() || mesh.sourceTopologyVersion.empty()) { sourceTopologyMismatch = true; break; }
        if (pkg.targetSourceTopology.empty()) {
            pkg.targetSourceTopology = mesh.sourceTopologyId;
            pkg.targetSourceTopologyVersion = mesh.sourceTopologyVersion;
        } else if (pkg.targetSourceTopology != mesh.sourceTopologyId ||
                   pkg.targetSourceTopologyVersion != mesh.sourceTopologyVersion) {
            sourceTopologyMismatch = true;
            break;
        }
    }
    if (sourceTopologyMismatch) {
        pkg.targetSourceTopology.clear();
        pkg.targetSourceTopologyVersion.clear();
    }

    if (const auto headIdx = findUniqueMaterialByRole(asset, uvw::asset::MaterialSemanticRole::HeadSkin)) {
        if (const auto* ov = source.appearanceState().findSkinOverride(*headIdx)) {
            if (ov->baseColorTexture) {
                pkg.headSkin = zoneFromOverride(*ov, asset.materials[*headIdx].baseColorTexture.texCoordSet);
            }
        }
    }
    if (const auto bodyIdx = findUniqueMaterialByRole(asset, uvw::asset::MaterialSemanticRole::BodySkin)) {
        if (const auto* ov = source.appearanceState().findSkinOverride(*bodyIdx)) {
            if (ov->baseColorTexture) {
                pkg.bodySkin = zoneFromOverride(*ov, asset.materials[*bodyIdx].baseColorTexture.texCoordSet);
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

    std::optional<std::uint32_t> headMat;
    std::optional<std::uint32_t> bodyMat;
    if (skin.headSkin.has_value()) {
        headMat = findUniqueMaterialByRole(asset, uvw::asset::MaterialSemanticRole::HeadSkin);
    }
    if (skin.bodySkin.has_value()) {
        bodyMat = findUniqueMaterialByRole(asset, uvw::asset::MaterialSemanticRole::BodySkin);
    }
    if (!skin.targetSourceTopology.empty()) {
        if ((headMat && !materialHasSourceTopology(asset, *headMat, skin.targetSourceTopology, skin.targetSourceTopologyVersion)) ||
            (bodyMat && !materialHasSourceTopology(asset, *bodyMat, skin.targetSourceTopology, skin.targetSourceTopologyVersion))) {
            if (errorOut) *errorOut = "SkinPackage targetSourceTopology '" + skin.targetSourceTopology +
                "' does not match the source topology of its target HeadSkin/BodySkin material meshes.";
            return false;
        }
    }

    // Preflight every zone before mutating instance appearance, so a two-zone package is atomic.
    if (skin.headSkin) {
        if (!headMat) {
            if (errorOut) *errorOut = "Target body has no MaterialSemanticRole::HeadSkin slot.";
            return false;
        }
        if (skin.headSkin->baseColorUri.empty()) {
            if (errorOut) *errorOut = "HeadSkin baseColorUri must not be empty.";
            return false;
        }
        if (skin.headSkin->texCoordSet &&
            !materialHasUvSet(asset, *headMat, *skin.headSkin->texCoordSet)) {
            if (errorOut) *errorOut = "HeadSkin requests a UV channel not present on its target mesh.";
            return false;
        }
    }
    if (skin.bodySkin) {
        if (!bodyMat) {
            if (errorOut) *errorOut = "Target body has no MaterialSemanticRole::BodySkin slot.";
            return false;
        }
        if (skin.bodySkin->baseColorUri.empty()) {
            if (errorOut) *errorOut = "BodySkin baseColorUri must not be empty.";
            return false;
        }
        if (skin.bodySkin->texCoordSet &&
            !materialHasUvSet(asset, *bodyMat, *skin.bodySkin->texCoordSet)) {
            if (errorOut) *errorOut = "BodySkin requests a UV channel not present on its target mesh.";
            return false;
        }
    }

    const std::string idPrefix = skin.skinId.empty() ? "skin_pkg" : skin.skinId;
    if (skin.headSkin.has_value()) {
        const std::uint32_t materialIndex = headMat.has_value() ? *headMat : 0u;
        if (!target.appearanceState().setSkinOverride(
                buildOverride(materialIndex, SkinZone::Head, idPrefix + "_head", *skin.headSkin), asset)) {
            if (errorOut) *errorOut = "Failed to apply HeadSkin override.";
            return false;
        }
    }
    if (skin.bodySkin.has_value()) {
        const std::uint32_t materialIndex = bodyMat.has_value() ? *bodyMat : 0u;
        if (!target.appearanceState().setSkinOverride(
                buildOverride(materialIndex, SkinZone::Body, idPrefix + "_body", *skin.bodySkin), asset)) {
            if (errorOut) *errorOut = "Failed to apply BodySkin override.";
            return false;
        }
    }
    return true;
}

} // namespace uvw::runtime::avatar
