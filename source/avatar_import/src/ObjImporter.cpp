#include "uvw/import/ObjImporter.hpp"

#include <charconv>
#include <cstdint>
#include <fstream>
#include <limits>
#include <sstream>
#include <string>
#include <unordered_map>
#include <vector>

#include "uvw/import/AvatarAssetBuilder.hpp"

namespace uvw::import {

namespace {

struct ObjVertexKey {
    std::int32_t v = -1;
    std::int32_t vt = -1;
    std::int32_t vn = -1;

    bool operator==(const ObjVertexKey& o) const noexcept {
        return v == o.v && vt == o.vt && vn == o.vn;
    }
};

struct ObjVertexKeyHash {
    std::size_t operator()(const ObjVertexKey& k) const noexcept {
        std::size_t h = static_cast<std::size_t>(k.v) * 73856093u;
        h ^= static_cast<std::size_t>(k.vt) * 19349663u;
        h ^= static_cast<std::size_t>(k.vn) * 83492791u;
        return h;
    }
};

std::int32_t resolveObjIndex(std::int32_t rawIdx, std::size_t count) noexcept {
    if (rawIdx > 0) {
        return rawIdx - 1;
    }
    if (rawIdx < 0) {
        return static_cast<std::int32_t>(count) + rawIdx;
    }
    return -1;
}

bool parseObjFaceToken(std::string_view tok, ObjVertexKey& out, std::size_t vCount, std::size_t vtCount, std::size_t vnCount) noexcept {
    const std::size_t s1 = tok.find('/');
    const std::string_view p0 = (s1 == std::string_view::npos) ? tok : tok.substr(0, s1);
    std::int32_t vRaw = 0;
    if (p0.empty() || std::from_chars(p0.data(), p0.data() + p0.size(), vRaw).ec != std::errc{}) {
        return false;
    }
    out.v = resolveObjIndex(vRaw, vCount);
    if (out.v < 0 || static_cast<std::size_t>(out.v) >= vCount) {
        return false;
    }

    if (s1 != std::string_view::npos) {
        const std::size_t s2 = tok.find('/', s1 + 1);
        const std::string_view p1 = (s2 == std::string_view::npos) ? tok.substr(s1 + 1) : tok.substr(s1 + 1, s2 - s1 - 1);
        if (!p1.empty()) {
            std::int32_t vtRaw = 0;
            if (std::from_chars(p1.data(), p1.data() + p1.size(), vtRaw).ec == std::errc{}) {
                const auto idx = resolveObjIndex(vtRaw, vtCount);
                if (idx >= 0 && static_cast<std::size_t>(idx) < vtCount) {
                    out.vt = idx;
                }
            }
        }
        if (s2 != std::string_view::npos) {
            const std::string_view p2 = tok.substr(s2 + 1);
            if (!p2.empty()) {
                std::int32_t vnRaw = 0;
                if (std::from_chars(p2.data(), p2.data() + p2.size(), vnRaw).ec == std::errc{}) {
                    const auto idx = resolveObjIndex(vnRaw, vnCount);
                    if (idx >= 0 && static_cast<std::size_t>(idx) < vnCount) {
                        out.vn = idx;
                    }
                }
            }
        }
    }
    return true;
}

} // namespace

ImportResult ObjImporter::importFromMemory(std::string_view objContent) const {
    ImportResult fail;
    if (objContent.empty()) {
        fail.diagnostics.push_back(ImportDiagnostic{DiagnosticSeverity::Error, "OBJ-EMPTY", "OBJ content is empty."});
        return fail;
    }

    std::vector<glm::vec3> rawPos;
    std::vector<glm::vec2> rawUv;
    std::vector<glm::vec3> rawNorm;

    uvw::asset::MeshData mesh;
    mesh.name = "ObjMesh";

    std::unordered_map<std::string, std::uint32_t> materialMap;
    std::vector<uvw::asset::MaterialData> materials;
    auto getOrAddMaterial = [&](const std::string& matName) -> std::uint32_t {
        if (auto it = materialMap.find(matName); it != materialMap.end()) {
            return it->second;
        }
        const auto idx = static_cast<std::uint32_t>(materials.size());
        uvw::asset::MaterialData mat;
        mat.name = matName.empty() ? "DefaultObjMaterial" : matName;
        materials.push_back(std::move(mat));
        materialMap.emplace(matName, idx);
        return idx;
    };

    std::uint32_t currentMatIdx = 0;
    bool hasActiveMaterial = false;
    std::uint32_t submeshStart = 0;
    auto flushSubmesh = [&]() {
        const auto count = static_cast<std::uint32_t>(mesh.indices.size()) - submeshStart;
        if (count > 0) {
            if (!hasActiveMaterial) {
                currentMatIdx = getOrAddMaterial("DefaultObjMaterial");
                hasActiveMaterial = true;
            }
            mesh.submeshes.push_back(uvw::asset::SubmeshRange{submeshStart, count, currentMatIdx});
            submeshStart = static_cast<std::uint32_t>(mesh.indices.size());
        }
    };

    std::unordered_map<ObjVertexKey, std::uint32_t, ObjVertexKeyHash> vertexCache;
    std::istringstream iss{std::string(objContent)};
    std::string line;
    while (std::getline(iss, line)) {
        if (!line.empty() && line.back() == '\r') {
            line.pop_back();
        }
        std::istringstream ls(line);
        std::string cmd;
        if (!(ls >> cmd) || cmd[0] == '#') {
            continue;
        }
        if (cmd == "v") {
            glm::vec3 p{};
            if (ls >> p.x >> p.y >> p.z) {
                rawPos.push_back(p);
            }
        } else if (cmd == "vt") {
            glm::vec2 uv{};
            if (ls >> uv.x >> uv.y) {
                rawUv.push_back(uv);
            }
        } else if (cmd == "vn") {
            glm::vec3 n{};
            if (ls >> n.x >> n.y >> n.z) {
                rawNorm.push_back(n);
            }
        } else if (cmd == "usemtl") {
            std::string matName;
            if (ls >> matName) {
                flushSubmesh();
                currentMatIdx = getOrAddMaterial(matName);
                hasActiveMaterial = true;
            }
        } else if (cmd == "f") {
            if (!hasActiveMaterial) {
                currentMatIdx = getOrAddMaterial("DefaultObjMaterial");
                hasActiveMaterial = true;
            }
            std::vector<std::uint32_t> polyIndices;
            std::string tok;
            while (ls >> tok) {
                ObjVertexKey key;
                if (!parseObjFaceToken(tok, key, rawPos.size(), rawUv.size(), rawNorm.size())) {
                    continue;
                }
                auto it = vertexCache.find(key);
                if (it == vertexCache.end()) {
                    const auto newIdx = static_cast<std::uint32_t>(mesh.positions.size());
                    mesh.positions.push_back(rawPos[static_cast<std::size_t>(key.v)]);
                    mesh.sourceVertexIndices.push_back(static_cast<std::uint32_t>(key.v));
                    if (key.vt >= 0) {
                        mesh.texCoords0.resize(mesh.positions.size(), glm::vec2{0.0f});
                        mesh.texCoords0[newIdx] = rawUv[static_cast<std::size_t>(key.vt)];
                    } else if (!mesh.texCoords0.empty()) {
                        mesh.texCoords0.push_back(glm::vec2{0.0f});
                    }
                    if (key.vn >= 0) {
                        mesh.normals.resize(mesh.positions.size(), glm::vec3{0.0f, 1.0f, 0.0f});
                        mesh.normals[newIdx] = rawNorm[static_cast<std::size_t>(key.vn)];
                    } else if (!mesh.normals.empty()) {
                        mesh.normals.push_back(glm::vec3{0.0f, 1.0f, 0.0f});
                    }
                    vertexCache.emplace(key, newIdx);
                    polyIndices.push_back(newIdx);
                } else {
                    polyIndices.push_back(it->second);
                }
            }
            for (std::size_t i = 1; i + 1 < polyIndices.size(); ++i) {
                mesh.indices.push_back(polyIndices[0]);
                mesh.indices.push_back(polyIndices[i]);
                mesh.indices.push_back(polyIndices[i + 1]);
            }
        }
    }
    flushSubmesh();

    if (rawPos.size() > static_cast<std::size_t>(std::numeric_limits<std::uint32_t>::max())) {
        fail.diagnostics.push_back(ImportDiagnostic{DiagnosticSeverity::Error, "OBJ-SOURCE-COUNT",
            "OBJ source vertex count exceeds UVW's 32-bit source index range."});
        return fail;
    }

    // OBJ indices are resolved against the raw "v" table before UV/normal seam splitting.
    // Preserve that source identity for every emitted vertex, including duplicates.
    mesh.sourceVertexCount = static_cast<std::uint32_t>(rawPos.size());

    if (mesh.positions.empty() || mesh.indices.empty()) {
        fail.diagnostics.push_back(ImportDiagnostic{DiagnosticSeverity::Error, "OBJ-NO-GEOM", "OBJ contains no valid vertices or faces."});
        return fail;
    }
    if (!mesh.texCoords0.empty()) {
        mesh.texCoords0.resize(mesh.positions.size(), glm::vec2{0.0f});
    }
    if (!mesh.normals.empty()) {
        mesh.normals.resize(mesh.positions.size(), glm::vec3{0.0f, 1.0f, 0.0f});
    }

    AvatarAssetBuilder builder;
    builder.setOrigin(uvw::asset::AvatarOrigin::ImportedExternal);
    builder.setIdentity(uvw::asset::AssetIdentity{"00000000-0000-4000-8000-0000000000f1", "1.0.0", "1.0.0", "1.0.0"});
    builder.setMetadata(uvw::asset::AssetMetadata{"ImportedOBJ", "External", "", {"obj"}});
    builder.setSourceProvenance(uvw::asset::SourceProvenance{"obj", "1.0", {}});
    for (auto& m : materials) {
        builder.addMaterial(std::move(m));
    }
    builder.addMesh(std::move(mesh));
    return builder.build();
}

ImportResult ObjImporter::importFromFile(const std::filesystem::path& objPath) const {
    std::ifstream ifs(objPath, std::ios::binary);
    if (!ifs.is_open()) {
        ImportResult fail;
        fail.diagnostics.push_back(ImportDiagnostic{DiagnosticSeverity::Error, "OBJ-OPEN-FAIL", "Failed to open OBJ file: " + objPath.string()});
        return fail;
    }
    std::ostringstream ss;
    ss << ifs.rdbuf();
    return importFromMemory(ss.str());
}

} // namespace uvw::import
