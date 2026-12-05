#pragma once

#include <string>

#include <glm/glm.hpp>

#include "AssetTypes.hpp"

namespace uvw::asset {

enum class AlphaMode : std::uint8_t {
    Opaque = 0,
    Mask,
    Blend,
};

enum class MaterialSemanticRole : std::uint8_t {
    Generic = 0,
    HeadSkin,
    BodySkin,
    Eyes,
    Eyelashes,
    Eyebrows,
    Teeth,
    Tongue,
    Hair,
    Clothing,
    Accessory,
};

struct TextureRef {
    ResourceId resourceId;
    std::uint32_t texCoordSet = 0;
};

/// Renderer-agnostic PBR material description (independent of Vulkan/Diligent/bgfx).
struct MaterialData {
    std::string name;
    MaterialSemanticRole semanticRole = MaterialSemanticRole::Generic;
    glm::vec4 baseColorFactor{1.0f, 1.0f, 1.0f, 1.0f};
    float metallicFactor = 0.0f;
    float roughnessFactor = 0.8f;
    float normalScale = 1.0f;
    float occlusionStrength = 1.0f;
    glm::vec3 emissiveFactor{0.0f, 0.0f, 0.0f};
    AlphaMode alphaMode = AlphaMode::Opaque;
    float alphaCutoff = 0.5f;
    bool doubleSided = false;

    TextureRef baseColorTexture;
    TextureRef metallicRoughnessTexture;
    TextureRef normalTexture;
    TextureRef occlusionTexture;
    TextureRef emissiveTexture;

    AssetExtensions extensions;
};

} // namespace uvw::asset
