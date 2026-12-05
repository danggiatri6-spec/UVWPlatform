#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <wincodec.h>
#include <wrl/client.h>

#include "MpFb2Preview.hpp"

#include <algorithm>
#include <cstdint>
#include <cctype>
#include <filesystem>
#include <limits>
#include <vector>

namespace uvw::v0 {

using Microsoft::WRL::ComPtr;
using namespace uvw::asset;
using namespace uvw::runtime::avatar;

namespace {

glm::vec4 fallbackColor(MaterialSemanticRole role) {
    switch (role) {
    case MaterialSemanticRole::HeadSkin:
    case MaterialSemanticRole::BodySkin: return {0.78f, 0.57f, 0.46f, 1.0f};
    case MaterialSemanticRole::Eyes: return {0.12f, 0.16f, 0.20f, 1.0f};
    case MaterialSemanticRole::Hair: return {0.16f, 0.11f, 0.08f, 1.0f};
    case MaterialSemanticRole::Clothing: return {0.22f, 0.28f, 0.36f, 1.0f};
    case MaterialSemanticRole::Teeth: return {0.92f, 0.89f, 0.80f, 1.0f};
    default: return {0.68f, 0.70f, 0.73f, 1.0f};
    }
}

const std::vector<glm::vec2>* selectUv(const MeshData& mesh, std::uint32_t set) {
    switch (set) {
    case 0: return &mesh.texCoords0;
    case 1: return &mesh.texCoords1;
    case 2: return &mesh.texCoords2;
    default: return nullptr;
    }
}

std::string textureCacheKey(const ResourceRef& resource) {
    // Resource IDs identify logical slots, not immutable image contents. A SkinPackage
    // may keep the same skinId while replacing a texture, so include its content identity.
    std::string key = resource.resourceId;
    key.push_back('\n');
    key += resource.uri;
    key.push_back('\n');
    key += resource.sha256;
    key.push_back('\n');
    key += std::to_string(resource.byteLength);
    if (resource.sha256.empty() && !resource.embeddedData.empty()) {
        std::uint64_t hash = 14695981039346656037ull;
        for (const std::uint8_t byte : resource.embeddedData) {
            hash ^= byte;
            hash *= 1099511628211ull;
        }
        key.push_back('\n');
        key += std::to_string(hash);
    }
    return key;
}

} // namespace

bool MpFb2Preview::initialize(const AvatarAsset& asset, const AvatarInstance& avatar, std::string& message) {
    message.clear();
    const HRESULT comResult = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
    _ownsComApartment = SUCCEEDED(comResult);
    if (FAILED(comResult) && comResult != RPC_E_CHANGED_MODE) {
        message = "COM initialization failed; WIC image decoding is unavailable.";
        return false;
    }

    std::size_t uploaded = 0;
    for (const auto& resource : asset.resources) {
        if (resource.embeddedData.empty()) continue;
        if (findOrUpload(resource) != 0) ++uploaded;
    }
    for (const auto& [materialIndex, overrideState] : avatar.appearanceState().skinOverrides()) {
        if (!overrideState.baseColorTexture) continue;
        if (findOrUpload(*overrideState.baseColorTexture) == 0) {
            message = "Failed to decode or upload SkinPackage base-color texture for material " +
                      std::to_string(materialIndex) + ": " + overrideState.baseColorTexture->uri;
            shutdown();
            return false;
        }
        ++uploaded;
    }
    message = "Embedded and runtime skin image textures uploaded: " + std::to_string(uploaded);
    return true;
}

GLuint MpFb2Preview::findOrUpload(const ResourceRef& resource) {
    if (resource.resourceId.empty()) return 0;
    const std::string cacheKey = textureCacheKey(resource);
    const auto existing = _textures.find(cacheKey);
    if (existing != _textures.end()) return existing->second;
    const GLuint texture = uploadImageResource(resource);
    if (texture != 0) _textures.emplace(cacheKey, texture);
    return texture;
}

GLuint MpFb2Preview::uploadImageResource(const ResourceRef& resource) {
    if (resource.embeddedData.empty() && resource.uri.empty()) return 0;
    if (resource.embeddedData.size() > static_cast<std::size_t>(std::numeric_limits<DWORD>::max())) return 0;

    ComPtr<IWICImagingFactory> factory;
    if (FAILED(CoCreateInstance(CLSID_WICImagingFactory, nullptr, CLSCTX_INPROC_SERVER,
                                IID_PPV_ARGS(&factory)))) return 0;

    ComPtr<IWICBitmapDecoder> decoder;
    if (!resource.embeddedData.empty()) {
        ComPtr<IWICStream> stream;
        if (FAILED(factory->CreateStream(&stream))) return 0;
        if (FAILED(stream->InitializeFromMemory(
                const_cast<BYTE*>(reinterpret_cast<const BYTE*>(resource.embeddedData.data())),
                static_cast<DWORD>(resource.embeddedData.size())))) return 0;
        if (FAILED(factory->CreateDecoderFromStream(stream.Get(), nullptr, WICDecodeMetadataCacheOnLoad, &decoder))) return 0;
    } else {
        std::string pathText = resource.uri;
        if (pathText.rfind("file://", 0) == 0) {
            pathText.erase(0, 7);
            std::replace(pathText.begin(), pathText.end(), '/', '\\');
            if (pathText.size() >= 3 && pathText[0] == '\\' &&
                std::isalpha(static_cast<unsigned char>(pathText[1])) && pathText[2] == ':') {
                pathText.erase(pathText.begin());
            }
        }
        const std::filesystem::path imagePath = std::filesystem::u8path(pathText);
        if (FAILED(factory->CreateDecoderFromFilename(imagePath.c_str(), nullptr, GENERIC_READ,
                                                        WICDecodeMetadataCacheOnLoad, &decoder))) return 0;
    }
    ComPtr<IWICBitmapFrameDecode> frame;
    if (FAILED(decoder->GetFrame(0, &frame))) return 0;

    UINT width = 0, height = 0;
    if (FAILED(frame->GetSize(&width, &height)) || width == 0 || height == 0) return 0;

    // Keep avatar skin and material textures within the project's 2048px budget.
    constexpr UINT kMaxTextureDimension = 2048;
    ComPtr<IWICBitmapScaler> scaler;
    ComPtr<IWICBitmapSource> pixelSource;
    if (std::max(width, height) > kMaxTextureDimension) {
        const double scale = static_cast<double>(kMaxTextureDimension) /
            static_cast<double>(std::max(width, height));
        const UINT scaledWidth = std::max<UINT>(1, static_cast<UINT>(width * scale));
        const UINT scaledHeight = std::max<UINT>(1, static_cast<UINT>(height * scale));
        if (FAILED(factory->CreateBitmapScaler(&scaler)) ||
            FAILED(scaler->Initialize(frame.Get(), scaledWidth, scaledHeight,
                                      WICBitmapInterpolationModeFant))) return 0;
        pixelSource = scaler.Get();
        width = scaledWidth;
        height = scaledHeight;
    } else {
        pixelSource = frame.Get();
    }

    if (width > (std::numeric_limits<UINT>::max() / 4u)) return 0;
    const std::uint64_t byteCount = static_cast<std::uint64_t>(width) * height * 4u;
    if (byteCount > static_cast<std::uint64_t>(std::numeric_limits<UINT>::max())) return 0;

    ComPtr<IWICFormatConverter> converter;
    if (FAILED(factory->CreateFormatConverter(&converter))) return 0;
    if (FAILED(converter->Initialize(pixelSource.Get(), GUID_WICPixelFormat32bppRGBA,
                                     WICBitmapDitherTypeNone, nullptr, 0.0,
                                     WICBitmapPaletteTypeCustom))) return 0;

    std::vector<BYTE> pixels(static_cast<std::size_t>(byteCount));
    if (FAILED(converter->CopyPixels(nullptr, width * 4u, static_cast<UINT>(byteCount), pixels.data()))) return 0;

    GLuint texture = 0;
    glGenTextures(1, &texture);
    if (texture == 0) return 0;
    glBindTexture(GL_TEXTURE_2D, texture);
    glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_REPEAT);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_REPEAT);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, static_cast<GLsizei>(width),
                 static_cast<GLsizei>(height), 0, GL_RGBA, GL_UNSIGNED_BYTE, pixels.data());
    if (glGetError() != GL_NO_ERROR) {
        glDeleteTextures(1, &texture);
        return 0;
    }
    return texture;
}

void MpFb2Preview::draw(const AvatarAsset& asset, const AvatarInstance& avatar) {
    for (std::size_t meshIndex = 0; meshIndex < asset.meshes.size(); ++meshIndex) {
        if (!avatar.appearanceState().isMeshVisible(meshIndex)) continue;
        const auto& mesh = asset.meshes[meshIndex];
        if (mesh.indices.size() < 3) continue;

        DeformedMeshBuffers deformed;
        bool hasClothingFit = false;
        bool usedClothingRefit = false;
        for (const auto& entry : asset.appearance.entries) {
            if (std::find(entry.meshIndices.begin(), entry.meshIndices.end(), meshIndex) == entry.meshIndices.end()) continue;
            const auto itemVisible = avatar.appearanceState().isItemVisible(entry.itemId);
            if (!itemVisible.value_or(entry.visible)) continue;
            for (std::size_t fitIndex = 0; fitIndex < entry.clothingFits.size(); ++fitIndex) {
                if (entry.clothingFits[fitIndex].clothingMeshIndex != meshIndex) continue;
                hasClothingFit = true;
                if (avatar.evaluateClothingDeformedMesh(entry.itemId, fitIndex, deformed)) {
                    usedClothingRefit = true;
                    break;
                }
            }
            if (usedClothingRefit) break;
        }
        if (hasClothingFit && !usedClothingRefit) continue;
        if (!hasClothingFit && !avatar.evaluateDeformedMesh(meshIndex, deformed)) continue;
        if (deformed.positions.size() != mesh.vertexCount()) continue;

        const auto drawRange = [&](const SubmeshRange& range) {
            const std::size_t begin = std::min<std::size_t>(range.indexOffset, mesh.indices.size());
            const std::size_t end = std::min<std::size_t>(
                begin + static_cast<std::size_t>(range.indexCount), mesh.indices.size());
            if (end <= begin) return;

            const MaterialData* material = range.materialIndex < asset.materials.size()
                ? &asset.materials[range.materialIndex] : nullptr;
            GLuint texture = 0;
            const std::vector<glm::vec2>* uv = nullptr;
            std::uint32_t texCoordSet = material ? material->baseColorTexture.texCoordSet : 0;
            const RuntimeSkinOverride* skinOverride = avatar.appearanceState().findSkinOverride(range.materialIndex);
            if (skinOverride && skinOverride->baseColorTexture) {
                texture = findOrUpload(*skinOverride->baseColorTexture);
                if (skinOverride->texCoordSet) texCoordSet = *skinOverride->texCoordSet;
            } else if (material && !material->baseColorTexture.resourceId.empty()) {
                const auto resourceIt = std::find_if(asset.resources.begin(), asset.resources.end(),
                    [&](const ResourceRef& r) { return r.resourceId == material->baseColorTexture.resourceId; });
                if (resourceIt != asset.resources.end()) texture = findOrUpload(*resourceIt);
            }
            if (texture != 0) {
                uv = selectUv(mesh, texCoordSet);
                if (!uv || uv->size() != mesh.vertexCount()) texture = 0;
            }

            if (texture != 0) {
                glEnable(GL_TEXTURE_2D);
                glBindTexture(GL_TEXTURE_2D, texture);
            } else {
                glDisable(GL_TEXTURE_2D);
            }
            if (material && material->doubleSided) glDisable(GL_CULL_FACE);
            else glEnable(GL_CULL_FACE);
            glm::vec4 color = material
                ? material->baseColorFactor
                : glm::vec4(0.72f, 0.66f, 0.60f, 1.0f);
            if (texture == 0 && material &&
                !material->extensions.contains("mpfb2.explicitDiffuseColor"))
                color *= fallbackColor(material->semanticRole);
            glColor4f(color.r, color.g, color.b, color.a);

            const auto& bodyMask = avatar.appearanceState().bodyTriangleMask(meshIndex);
            glBegin(GL_TRIANGLES);
            for (std::size_t i = begin; i + 2 < end; i += 3) {
                const std::size_t triangleIndex = i / 3u;
                if (triangleIndex < bodyMask.size() && bodyMask[triangleIndex] != 0u) continue;
                for (std::size_t k = 0; k < 3; ++k) {
                    const std::uint32_t index = mesh.indices[i + k];
                    if (index >= deformed.positions.size()) continue;
                    if (texture != 0) glTexCoord2f((*uv)[index].x, (*uv)[index].y);
                    if (index < deformed.normals.size()) glNormal3fv(&deformed.normals[index].x);
                    glVertex3fv(&deformed.positions[index].x);
                }
            }
            glEnd();
        };

        if (mesh.submeshes.empty()) {
            drawRange(SubmeshRange{0, static_cast<std::uint32_t>(mesh.indices.size()), 0});
        } else {
            for (const auto& submesh : mesh.submeshes) drawRange(submesh);
        }
    }
    glDisable(GL_TEXTURE_2D);
    glEnable(GL_CULL_FACE);
}

void MpFb2Preview::shutdown() noexcept {
    for (const auto& [id, texture] : _textures) {
        (void)id;
        if (texture != 0) glDeleteTextures(1, &texture);
    }
    _textures.clear();
    if (_ownsComApartment) {
        CoUninitialize();
        _ownsComApartment = false;
    }
}

} // namespace uvw::v0
