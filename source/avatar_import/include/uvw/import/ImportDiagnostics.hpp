#pragma once

#include <cstdint>
#include <memory>
#include <optional>
#include <string>
#include <vector>

#include <uvw/asset/AvatarAsset.hpp>
#include <uvw/runtime/avatar/AnimationClip.hpp>
#include "SkeletonProfile.hpp"

namespace uvw::import {

enum class DiagnosticSeverity : std::uint8_t {
    Info = 0,
    Warning,
    Error,
};

struct ImportDiagnostic {
    DiagnosticSeverity severity = DiagnosticSeverity::Info;
    std::string code;
    std::string message;
};

struct ImportResult {
    bool success = false;
    std::shared_ptr<const uvw::asset::AvatarAsset> asset;
    std::vector<uvw::runtime::avatar::AnimationClip> animations;
    std::optional<SourceSkeletonProfile> sourceSkeleton;
    std::vector<ImportDiagnostic> diagnostics;
};

} // namespace uvw::import
