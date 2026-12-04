#pragma once

#include <string>
#include <vector>

#include <hfm/HFM.h>
#include <model-baker/Baker.h>

#include <uvw/asset/AvatarAsset.hpp>

namespace uvw::overte {

/// A Baker-processed Overte HFM model ready for ModelCache's in-memory Geometry factory.
/// This first adapter deliberately emits bind-pose/static geometry; it does not bind UVW
/// skin weights or morph targets yet.
struct ProcessedAvatarHfm {
    HFMModel::Pointer model;
    MaterialMapping materialMapping;
    std::vector<std::string> warnings;
    std::string error;

    [[nodiscard]] bool succeeded() const noexcept {
        return static_cast<bool>(model) && error.empty();
    }
};

/// Converts the visible bind-pose geometry and scalar PBR factors of an AvatarAsset to
/// Overte HFM, then runs Overte's own baker::Baker pipeline.
///
/// Skinning, morph targets, texture resources and appearance overlays are intentionally
/// reported as warnings and deferred to later adapter milestones. Their source data is
/// not modified or discarded from the AvatarAsset.
[[nodiscard]] ProcessedAvatarHfm buildProcessedAvatarHfm(const uvw::asset::AvatarAsset& asset);

} // namespace uvw::overte
