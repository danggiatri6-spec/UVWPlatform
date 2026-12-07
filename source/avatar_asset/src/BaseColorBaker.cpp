#include "uvw/asset/BaseColorBaker.hpp"

#include <algorithm>
#include <cmath>
#include <limits>

namespace uvw::asset {
namespace {

struct LinearRgba {
    float r = 0.0f;
    float g = 0.0f;
    float b = 0.0f;
    float a = 1.0f;
};

[[nodiscard]] float decodeChannel(std::uint8_t value, ImageColorEncoding encoding) noexcept {
    const float channel = static_cast<float>(value) / 255.0f;
    if (encoding == ImageColorEncoding::Linear) return channel;
    return channel <= 0.04045f
        ? channel / 12.92f
        : std::pow((channel + 0.055f) / 1.055f, 2.4f);
}

[[nodiscard]] std::uint8_t encodeChannel(float value, ImageColorEncoding encoding) noexcept {
    value = std::clamp(value, 0.0f, 1.0f);
    if (encoding == ImageColorEncoding::SRgb) {
        value = value <= 0.0031308f
            ? value * 12.92f
            : 1.055f * std::pow(value, 1.0f / 2.4f) - 0.055f;
    }
    return static_cast<std::uint8_t>(std::lround(std::clamp(value, 0.0f, 1.0f) * 255.0f));
}

[[nodiscard]] LinearRgba readPixel(
    const Rgba8Image& image, std::uint32_t x, std::uint32_t y) noexcept {
    const std::size_t offset =
        (static_cast<std::size_t>(y) * image.width + x) * 4U;
    return {
        decodeChannel(image.pixels[offset], image.colorEncoding),
        decodeChannel(image.pixels[offset + 1U], image.colorEncoding),
        decodeChannel(image.pixels[offset + 2U], image.colorEncoding),
        static_cast<float>(image.pixels[offset + 3U]) / 255.0f
    };
}

[[nodiscard]] LinearRgba sampleBilinear(const Rgba8Image& image, const glm::vec2& uv) noexcept {
    const float pixelX = std::clamp(
        uv.x * static_cast<float>(image.width) - 0.5f,
        0.0f, static_cast<float>(image.width - 1U));
    const float pixelY = std::clamp(
        (1.0f - uv.y) * static_cast<float>(image.height) - 0.5f,
        0.0f, static_cast<float>(image.height - 1U));

    const auto x0 = static_cast<std::uint32_t>(std::floor(pixelX));
    const auto y0 = static_cast<std::uint32_t>(std::floor(pixelY));
    const auto x1 = std::min(x0 + 1U, image.width - 1U);
    const auto y1 = std::min(y0 + 1U, image.height - 1U);
    const float tx = pixelX - static_cast<float>(x0);
    const float ty = pixelY - static_cast<float>(y0);

    const LinearRgba p00 = readPixel(image, x0, y0);
    const LinearRgba p10 = readPixel(image, x1, y0);
    const LinearRgba p01 = readPixel(image, x0, y1);
    const LinearRgba p11 = readPixel(image, x1, y1);

    const auto lerp = [](float a, float b, float t) { return a + (b - a) * t; };
    const auto bilerp = [&lerp, tx, ty](float a, float b, float c, float d) {
        return lerp(lerp(a, b, tx), lerp(c, d, tx), ty);
    };
    return {
        bilerp(p00.r, p10.r, p01.r, p11.r),
        bilerp(p00.g, p10.g, p01.g, p11.g),
        bilerp(p00.b, p10.b, p01.b, p11.b),
        bilerp(p00.a, p10.a, p01.a, p11.a)
    };
}

[[nodiscard]] bool finiteBarycentric(const glm::vec3& bary) noexcept {
    if (!std::isfinite(bary.x) || !std::isfinite(bary.y) || !std::isfinite(bary.z)) {
        return false;
    }
    const float sum = bary.x + bary.y + bary.z;
    return std::abs(sum - 1.0f) <= 1.0e-3f &&
           bary.x >= -1.0e-3f && bary.y >= -1.0e-3f && bary.z >= -1.0e-3f;
}

} // namespace

bool Rgba8Image::isValid() const noexcept {
    if (width == 0U || height == 0U) return false;
    if (colorEncoding != ImageColorEncoding::SRgb &&
        colorEncoding != ImageColorEncoding::Linear) return false;
    const std::uint64_t texelCount =
        static_cast<std::uint64_t>(width) * static_cast<std::uint64_t>(height);
    if (texelCount > std::numeric_limits<std::uint64_t>::max() / 4ULL) return false;
    const std::uint64_t required = texelCount * 4ULL;
    return required == pixels.size();
}

BaseColorBakeReport BaseColorBaker::bake(
    const MeshData& sourceMesh,
    const Rgba8Image& sourceImage,
    const SurfaceMappingReport& surfaceMapping,
    const BaseColorBakeOptions& options) {
    BaseColorBakeReport report;

    if (!sourceImage.isValid()) {
        report.errors.emplace_back("Source image must be a non-empty tightly packed RGBA8 image.");
        return report;
    }
    if (sourceMesh.texCoords0.size() != sourceMesh.positions.size() || sourceMesh.positions.empty()) {
        report.errors.emplace_back("Source mesh must have one UV0 coordinate per position.");
        return report;
    }
    if (sourceMesh.indices.empty() || sourceMesh.indices.size() % 3U != 0U) {
        report.errors.emplace_back("Source mesh indices must contain a non-empty triangle list.");
        return report;
    }
    for (const auto index : sourceMesh.indices) {
        if (index >= sourceMesh.positions.size()) {
            report.errors.emplace_back("Source mesh contains an out-of-range vertex index.");
            return report;
        }
    }
    if (!surfaceMapping.valid || surfaceMapping.samples.empty()) {
        report.errors.emplace_back("A valid, non-empty surface mapping report is required.");
        return report;
    }
    if (options.outputWidth == 0U || options.outputHeight == 0U) {
        report.errors.emplace_back("Output image dimensions must be non-zero.");
        return report;
    }

    const std::uint64_t outputTexelCount =
        static_cast<std::uint64_t>(options.outputWidth) * options.outputHeight;
    if (outputTexelCount > std::numeric_limits<std::size_t>::max() / 4U) {
        report.errors.emplace_back("Output image dimensions exceed addressable memory.");
        return report;
    }

    report.image.width = options.outputWidth;
    report.image.height = options.outputHeight;
    report.image.colorEncoding = sourceImage.colorEncoding;
    report.image.pixels.assign(static_cast<std::size_t>(outputTexelCount) * 4U, 0U);
    report.coverageMask.assign(static_cast<std::size_t>(outputTexelCount), 0U);

    for (const auto& mapping : surfaceMapping.samples) {
        if (mapping.targetX >= options.outputWidth || mapping.targetY >= options.outputHeight) {
            report.errors.emplace_back("Surface mapping contains an output texel outside the bake dimensions.");
            return report;
        }

        const std::size_t texelIndex =
            static_cast<std::size_t>(mapping.targetY) * options.outputWidth + mapping.targetX;
        if (report.coverageMask[texelIndex] != 0U) {
            report.errors.emplace_back("Surface mapping contains duplicate output texel coordinates.");
            return report;
        }

        if (!mapping.mapped) {
            ++report.unmappedTexelCount;
            continue;
        }

        const std::size_t triangleOffset =
            static_cast<std::size_t>(mapping.sourceTriangleIndex) * 3U;
        if (triangleOffset + 2U >= sourceMesh.indices.size()) {
            report.errors.emplace_back("Surface mapping references an invalid source triangle.");
            return report;
        }
        if (!finiteBarycentric(mapping.sourceBarycentric)) {
            report.errors.emplace_back("Surface mapping contains invalid source barycentric coordinates.");
            return report;
        }

        const auto i0 = sourceMesh.indices[triangleOffset];
        const auto i1 = sourceMesh.indices[triangleOffset + 1U];
        const auto i2 = sourceMesh.indices[triangleOffset + 2U];
        const glm::vec2& uv0 = sourceMesh.texCoords0[i0];
        const glm::vec2& uv1 = sourceMesh.texCoords0[i1];
        const glm::vec2& uv2 = sourceMesh.texCoords0[i2];
        const glm::vec2 uv =
            mapping.sourceBarycentric.x * uv0 +
            mapping.sourceBarycentric.y * uv1 +
            mapping.sourceBarycentric.z * uv2;

        if (!std::isfinite(uv.x) || !std::isfinite(uv.y) ||
            uv.x < 0.0f || uv.x > 1.0f || uv.y < 0.0f || uv.y > 1.0f) {
            report.errors.emplace_back("Interpolated source UV lies outside [0, 1] or is non-finite.");
            return report;
        }

        const LinearRgba color = sampleBilinear(sourceImage, uv);
        const std::size_t pixelOffset = texelIndex * 4U;
        report.image.pixels[pixelOffset] = encodeChannel(color.r, sourceImage.colorEncoding);
        report.image.pixels[pixelOffset + 1U] = encodeChannel(color.g, sourceImage.colorEncoding);
        report.image.pixels[pixelOffset + 2U] = encodeChannel(color.b, sourceImage.colorEncoding);
        report.image.pixels[pixelOffset + 3U] = options.preserveAlpha
            ? static_cast<std::uint8_t>(std::lround(std::clamp(color.a, 0.0f, 1.0f) * 255.0f))
            : 255U;
        report.coverageMask[texelIndex] = 1U;
        ++report.bakedTexelCount;
    }

    report.valid = report.errors.empty();
    report.complete = report.valid && report.unmappedTexelCount == 0U;
    return report;
}

} // namespace uvw::asset
