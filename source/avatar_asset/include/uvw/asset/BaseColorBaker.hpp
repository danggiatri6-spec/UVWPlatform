#pragma once

#include <cstdint>
#include <string>
#include <vector>

#include "uvw/asset/SurfaceMapper.hpp"

namespace uvw::asset {

enum class ImageColorEncoding : std::uint8_t {
    SRgb = 0,
    Linear,
};

/// Decoded, tightly packed RGBA8 image. Pixel rows are stored top-to-bottom.
struct Rgba8Image {
    std::uint32_t width = 0;
    std::uint32_t height = 0;
    ImageColorEncoding colorEncoding = ImageColorEncoding::SRgb;
    std::vector<std::uint8_t> pixels;

    [[nodiscard]] bool isValid() const noexcept;
};

struct BaseColorBakeOptions {
    std::uint32_t outputWidth = 1024;
    std::uint32_t outputHeight = 1024;
    bool preserveAlpha = true;
};

struct BaseColorBakeReport {
    bool valid = false;
    bool complete = false;
    std::vector<std::string> errors;
    Rgba8Image image;
    /// One byte per output texel: 1 = baked, 0 = uncovered.
    std::vector<std::uint8_t> coverageMask;
    std::uint32_t bakedTexelCount = 0;
    std::uint32_t unmappedTexelCount = 0;
};

/// CPU BaseColor baker. The source image must already be decoded to RGBA8.
/// Source mesh UV0 uses bottom-left origin; image storage uses top-left origin.
/// Sampling and interpolation occur in linear light; output retains source encoding.
class BaseColorBaker {
public:
    [[nodiscard]] static BaseColorBakeReport bake(
        const MeshData& sourceMesh,
        const Rgba8Image& sourceImage,
        const SurfaceMappingReport& surfaceMapping,
        const BaseColorBakeOptions& options = {});
};

} // namespace uvw::asset
