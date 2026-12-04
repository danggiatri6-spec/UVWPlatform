#pragma once

#include <string>
#include <unordered_map>

#include <GL/gl.h>

#include <uvw/asset/AvatarAsset.hpp>
#include <uvw/runtime/avatar/AvatarInstance.hpp>

namespace uvw::v0 {

/// Minimal Windows/OpenGL preview path for UVW's MPFB2-derived native avatar assets.
class MpFb2Preview {
public:
    [[nodiscard]] bool initialize(const uvw::asset::AvatarAsset& asset, const uvw::runtime::avatar::AvatarInstance& avatar, std::string& message);
    void draw(const uvw::asset::AvatarAsset& asset, const uvw::runtime::avatar::AvatarInstance& avatar);
    void shutdown() noexcept;

private:
    [[nodiscard]] GLuint uploadImageResource(const uvw::asset::ResourceRef& resource);
    [[nodiscard]] GLuint findOrUpload(const uvw::asset::ResourceRef& resource);
    std::unordered_map<std::string, GLuint> _textures;
    bool _ownsComApartment = false;
};

} // namespace uvw::v0
