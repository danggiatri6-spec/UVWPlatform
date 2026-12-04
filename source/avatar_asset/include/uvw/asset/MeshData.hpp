#pragma once

#include <cstdint>
#include <string>
#include <vector>

#include <glm/glm.hpp>

#include "AssetTypes.hpp"

namespace uvw::asset {

struct BoundingBox {
    glm::vec3 min{0.0f, 0.0f, 0.0f};
    glm::vec3 max{0.0f, 0.0f, 0.0f};

    [[nodiscard]] bool isValid() const noexcept;
};

struct SubmeshRange {
    std::uint32_t indexOffset = 0;
    std::uint32_t indexCount = 0;
    std::uint32_t materialIndex = 0;
};

enum class VertexAttributeSemantic : std::uint8_t {
    Position = 0,
    Normal,
    Tangent,
    TexCoord0,
    TexCoord1,
    Color0,
    Custom,
    TexCoord2,
};

enum class VertexAttributeFormat : std::uint8_t {
    Float32x2 = 0,
    Float32x3,
    Float32x4,
    UInt8x4Norm,
    Custom,
};

struct VertexAttributeDesc {
    VertexAttributeSemantic semantic = VertexAttributeSemantic::Position;
    std::string customName;
    VertexAttributeFormat format = VertexAttributeFormat::Float32x3;
    std::uint32_t componentCount = 3;
    std::uint32_t byteOffset = 0;
    std::uint32_t byteStride = 12;
};

/// Renderer-agnostic CPU vertex attribute layout descriptor (versioned).
struct VertexAttributeLayout {
    std::uint32_t layoutVersion = 1;
    std::vector<VertexAttributeDesc> attributes;
};

/// Renderer-agnostic CPU geometry container (no GPU buffers).
struct MeshData {
    std::string name;
    ResourceId resourceId;
    std::vector<glm::vec3> positions;
    std::vector<glm::vec3> normals;
    std::vector<glm::vec4> tangents;
    std::vector<glm::vec2> texCoords0;
    std::vector<glm::vec2> texCoords1; // e.g. USUV secondary UV channel
    std::vector<glm::vec2> texCoords2; // MPFB2 Head/Body partitioning may use TEXCOORD_2
    std::vector<glm::vec4> vertexColors;
    std::vector<std::uint32_t> indices;
    std::vector<SubmeshRange> submeshes;
    BoundingBox boundingBox;
    AssetExtensions extensions;

    [[nodiscard]] std::size_t vertexCount() const noexcept { return positions.size(); }
    [[nodiscard]] VertexAttributeLayout computeAttributeLayout() const noexcept;
    void recomputeBoundingBox() noexcept;
};

} // namespace uvw::asset
