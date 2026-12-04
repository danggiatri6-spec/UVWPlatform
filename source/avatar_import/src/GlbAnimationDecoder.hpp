#pragma once

#include <cstdint>
#include <span>
#include <vector>

#include "uvw/import/ImportDiagnostics.hpp"

namespace uvw::import::detail {

struct GlbAnimationDecodeResult {
    std::vector<uvw::runtime::avatar::AnimationClip> clips;
    std::vector<ImportDiagnostic> diagnostics;
};

[[nodiscard]] GlbAnimationDecodeResult decodeGlbAnimations(std::span<const std::uint8_t> bytes);

} // namespace uvw::import::detail
