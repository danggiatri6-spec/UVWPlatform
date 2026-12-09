#include "uvw/import/MhwSidecarResolver.hpp"

#include <array>
#include <cctype>
#include <string>
#include <string_view>

namespace uvw::import {
namespace {

std::string normalizedRigType(std::string_view rigType) {
    std::string result(rigType);
    constexpr std::string_view generated = "rigify_generated";
    constexpr std::string_view rigify = "rigify";
    std::size_t position = 0;
    while ((position = result.find(generated, position)) != std::string::npos) {
        result.replace(position, generated.size(), rigify);
        position += rigify.size();
    }
    return result;
}

std::array<std::string_view, 2> rigFallbacks(std::string_view rigType, std::size_t& count) {
    count = 0;
    if (rigType == "default_no_toes") {
        count = 1;
        return {"default", {}};
    }
    if (rigType == "rigify.human") {
        count = 1;
        return {"rigify.human_toes", {}};
    }
    if (rigType == "rigify.human_toes") {
        count = 1;
        return {"rigify.human", {}};
    }
    return {};
}

} // namespace

bool MhwSidecarResolver::isValidRigType(std::string_view rigType) noexcept {
    if (rigType.empty() || rigType == "." || rigType == ".." ||
        rigType.find("..") != std::string_view::npos) return false;
    for (const unsigned char ch : rigType) {
        if (!(std::isalnum(ch) || ch == '_' || ch == '-' || ch == '.')) return false;
    }
    return true;
}

std::vector<std::filesystem::path> MhwSidecarResolver::resolveExisting(
    const std::filesystem::path& mhcloPath,
    std::string_view rigType) {
    std::vector<std::filesystem::path> resolved;
    if (mhcloPath.empty()) return resolved;

    auto base = mhcloPath;
    base.replace_extension();

    const auto appendIfFileExists = [&resolved](const std::filesystem::path& path) {
        std::error_code error;
        if (std::filesystem::is_regular_file(path, error) && !error) {
            resolved.push_back(path);
            return true;
        }
        return false;
    };

    // MPFB2 loads these independently, in this exact order.
    appendIfFileExists(std::filesystem::path(base.string() + ".mhw"));
    appendIfFileExists(std::filesystem::path(base.string() + ".force.mhw"));

    if (!isValidRigType(rigType)) return resolved;

    std::string normalized = normalizedRigType(rigType);
    if (normalized.empty() || normalized.find("unknown") != std::string::npos) {
        return resolved;
    }

    if (appendIfFileExists(std::filesystem::path(base.string() + "." + normalized + ".mhw"))) {
        return resolved;
    }

    std::size_t fallbackCount = 0;
    const auto fallbacks = rigFallbacks(normalized, fallbackCount);
    for (std::size_t index = 0; index < fallbackCount; ++index) {
        if (appendIfFileExists(std::filesystem::path(
                base.string() + "." + std::string(fallbacks[index]) + ".mhw"))) {
            break;
        }
    }
    return resolved;
}

} // namespace uvw::import
