#include "uvw/asset/SkinUvProfile.hpp"

#include <algorithm>
#include <cstddef>
#include <cmath>
#include <string_view>

namespace uvw::asset {

namespace {

bool isValidBodyVariant(SkinBodyVariant value) noexcept {
    switch (value) {
    case SkinBodyVariant::Female:
    case SkinBodyVariant::Male:
    case SkinBodyVariant::Androgynous:
    case SkinBodyVariant::Custom:
        return true;
    case SkinBodyVariant::Unspecified:
        return false;
    }
    return false;
}

bool isValidCoordinateOrigin(SkinUvCoordinateOrigin value) noexcept {
    return value == SkinUvCoordinateOrigin::BottomLeft ||
           value == SkinUvCoordinateOrigin::TopLeft;
}

bool isValidAxisDirection(SkinAxisDirection value) noexcept {
    switch (value) {
    case SkinAxisDirection::PositiveX:
    case SkinAxisDirection::NegativeX:
    case SkinAxisDirection::PositiveY:
    case SkinAxisDirection::NegativeY:
    case SkinAxisDirection::PositiveZ:
    case SkinAxisDirection::NegativeZ:
        return true;
    }
    return false;
}

int axisDimension(SkinAxisDirection value) noexcept {
    switch (value) {
    case SkinAxisDirection::PositiveX:
    case SkinAxisDirection::NegativeX:
        return 0;
    case SkinAxisDirection::PositiveY:
    case SkinAxisDirection::NegativeY:
        return 1;
    case SkinAxisDirection::PositiveZ:
    case SkinAxisDirection::NegativeZ:
        return 2;
    }
    return -1;
}

bool isValidHandedness(SkinCoordinateHandedness value) noexcept {
    return value == SkinCoordinateHandedness::RightHanded ||
           value == SkinCoordinateHandedness::LeftHanded;
}

bool isValidCoordinateFrame(const SkinCoordinateFrame& frame) noexcept {
    return !frame.frameId.empty() &&
           isValidAxisDirection(frame.upAxis) &&
           isValidAxisDirection(frame.forwardAxis) &&
           axisDimension(frame.upAxis) != axisDimension(frame.forwardAxis) &&
           isValidHandedness(frame.handedness) &&
           std::isfinite(frame.metersPerUnit) &&
           frame.metersPerUnit > 0.0;
}

bool isValidRegion(SkinSemanticRegion value) noexcept {
    switch (value) {
    case SkinSemanticRegion::Head:
    case SkinSemanticRegion::Neck:
    case SkinSemanticRegion::TorsoFront:
    case SkinSemanticRegion::TorsoBack:
    case SkinSemanticRegion::Pelvis:
    case SkinSemanticRegion::LeftUpperArm:
    case SkinSemanticRegion::LeftLowerArm:
    case SkinSemanticRegion::LeftHand:
    case SkinSemanticRegion::RightUpperArm:
    case SkinSemanticRegion::RightLowerArm:
    case SkinSemanticRegion::RightHand:
    case SkinSemanticRegion::LeftUpperLeg:
    case SkinSemanticRegion::LeftLowerLeg:
    case SkinSemanticRegion::LeftFoot:
    case SkinSemanticRegion::RightUpperLeg:
    case SkinSemanticRegion::RightLowerLeg:
    case SkinSemanticRegion::RightFoot:
        return true;
    }
    return false;
}

bool isValidZone(SkinZone value) noexcept {
    return value == SkinZone::Head || value == SkinZone::Body;
}

/// Head belongs to the Head zone; all non-neck body regions belong to Body.
/// Neck is intentionally allowed in either zone because the canonical neck
/// seam is a profile-level asset decision.
bool isValidRegionZone(const SkinUvRegionBinding& binding) noexcept {
    if (binding.region == SkinSemanticRegion::Head) {
        return binding.zone == SkinZone::Head;
    }
    if (binding.region == SkinSemanticRegion::Neck) {
        return true;
    }
    return binding.zone == SkinZone::Body;
}

SkinUvProfileValidationReport validateCommon(
    std::string_view profileId,
    std::string_view version,
    SkinBodyVariant bodyVariant,
    const SkinCoordinateFrame& coordinateFrame,
    std::uint32_t uvSetIndex,
    SkinUvCoordinateOrigin coordinateOrigin,
    std::string_view layoutFingerprint,
    const std::vector<SkinUvRegionBinding>& regions) {
    SkinUvProfileValidationReport report;

    if (profileId.empty()) {
        report.errors.emplace_back("UV profile identifier is empty.");
    }
    if (version.empty()) {
        report.errors.emplace_back("UV profile version is empty.");
    }
    if (!isValidBodyVariant(bodyVariant)) {
        report.errors.emplace_back("UV profile body variant is unspecified or invalid.");
    }
    if (!isValidCoordinateFrame(coordinateFrame)) {
        report.errors.emplace_back("Coordinate frame is invalid (identity, orthogonal axes, handedness, and positive finite unit scale are required).");
    }
    // MeshData currently exposes UV0 and UV1 only.
    if (uvSetIndex > 1) {
        report.errors.emplace_back("UV set index is unsupported; only UV0 and UV1 are available.");
    }
    if (!isValidCoordinateOrigin(coordinateOrigin)) {
        report.errors.emplace_back("UV coordinate origin is invalid.");
    }
    if (layoutFingerprint.empty()) {
        report.errors.emplace_back("UV layout fingerprint is empty.");
    }
    if (regions.empty()) {
        report.errors.emplace_back("UV profile has no semantic region bindings.");
    }

    for (std::size_t i = 0; i < regions.size(); ++i) {
        const auto& binding = regions[i];
        if (!isValidRegion(binding.region)) {
            report.errors.emplace_back("UV profile contains an invalid semantic region.");
            continue;
        }
        if (!isValidZone(binding.zone)) {
            report.errors.emplace_back("UV profile contains an invalid skin zone.");
            continue;
        }
        if (!isValidRegionZone(binding)) {
            report.errors.emplace_back("Semantic region is assigned to an invalid Head/Body skin zone.");
        }
        const auto end = regions.begin() + static_cast<std::ptrdiff_t>(i);
        const auto duplicate = std::find_if(
            regions.begin(),
            end,
            [&](const SkinUvRegionBinding& previous) {
                return previous.region == binding.region;
            });
        if (duplicate != end) {
            report.errors.emplace_back("UV profile contains a duplicate semantic region.");
        }
    }

    report.valid = report.errors.empty();
    return report;
}

bool hasRegion(
    const std::vector<SkinUvRegionBinding>& regions,
    const SkinUvRegionBinding& required) {
    return std::find_if(
        regions.begin(),
        regions.end(),
        [&](const SkinUvRegionBinding& candidate) {
            return candidate.region == required.region && candidate.zone == required.zone;
        }) != regions.end();
}

bool regionsExactlyMatch(
    const std::vector<SkinUvRegionBinding>& lhs,
    const std::vector<SkinUvRegionBinding>& rhs) {
    if (lhs.size() != rhs.size()) {
        return false;
    }
    for (const auto& binding : lhs) {
        if (std::find(rhs.begin(), rhs.end(), binding) == rhs.end()) {
            return false;
        }
    }
    return true;
}

} // namespace

SkinUvProfileValidationReport SkinUvCompatibilityClassifier::validateProfile(
    const SkinUvProfile& profile) {
    return validateCommon(
        profile.profileId,
        profile.version,
        profile.bodyVariant,
        profile.coordinateFrame,
        profile.uvSetIndex,
        profile.coordinateOrigin,
        profile.layoutFingerprint,
        profile.regions);
}

SkinUvProfileValidationReport SkinUvCompatibilityClassifier::validateSource(
    const SkinSourceUvDescriptor& source) {
    return validateCommon(
        source.sourceProfileId,
        source.sourceProfileVersion,
        source.bodyVariant,
        source.coordinateFrame,
        source.uvSetIndex,
        source.coordinateOrigin,
        source.layoutFingerprint,
        source.regions);
}

SkinUvCompatibilityReport SkinUvCompatibilityClassifier::classify(
    const SkinSourceUvDescriptor& source,
    const SkinUvProfile& target) {
    SkinUvCompatibilityReport report;

    const auto sourceValidation = validateSource(source);
    const auto targetValidation = validateProfile(target);
    if (!sourceValidation.valid || !targetValidation.valid) {
        report.result = SkinUvCompatibility::Unsupported;
        report.reasons.emplace_back("Source or target UV metadata is invalid.");
        report.reasons.insert(
            report.reasons.end(),
            sourceValidation.errors.begin(),
            sourceValidation.errors.end());
        report.reasons.insert(
            report.reasons.end(),
            targetValidation.errors.begin(),
            targetValidation.errors.end());
        return report;
    }

    if (!source.textureMetadataSupported) {
        report.result = SkinUvCompatibility::Unsupported;
        report.reasons.emplace_back("Source texture metadata is not supported.");
        return report;
    }
    if (!source.materialSemanticsValidated) {
        report.result = SkinUvCompatibility::Unsupported;
        report.reasons.emplace_back("Source material semantics have not been validated.");
        return report;
    }

    bool requiredRegionsAvailable = true;
    for (const auto& targetRegion : target.regions) {
        if (targetRegion.required && !hasRegion(source.regions, targetRegion)) {
            requiredRegionsAvailable = false;
            report.reasons.emplace_back(
                "Source is missing a required target semantic region or has a zone mismatch.");
        }
    }
    if (!requiredRegionsAvailable) {
        report.result = SkinUvCompatibility::Unsupported;
        return report;
    }

    const bool exactProfileIdentity =
        source.sourceProfileId == target.profileId &&
        source.sourceProfileVersion == target.version &&
        source.bodyVariant == target.bodyVariant &&
        source.coordinateFrame == target.coordinateFrame &&
        source.uvSetIndex == target.uvSetIndex &&
        source.coordinateOrigin == target.coordinateOrigin &&
        source.layoutFingerprint == target.layoutFingerprint &&
        regionsExactlyMatch(source.regions, target.regions);

    if (exactProfileIdentity) {
        report.result = SkinUvCompatibility::DirectUvCompatible;
        report.reasons.emplace_back("Source and target identify the same versioned UV layout.");
        return report;
    }

    if (!source.surfaceCorrespondenceValidated) {
        report.result = SkinUvCompatibility::Unsupported;
        report.reasons.emplace_back(
            "UV layouts or body variants differ and no independently validated surface correspondence was supplied.");
        return report;
    }

    if (!(source.coordinateFrame == target.coordinateFrame) &&
        !source.registrationValidated) {
        report.result = SkinUvCompatibility::Unsupported;
        report.reasons.emplace_back(
            "Source and target coordinate frames differ and no independently validated registration into the target frame was supplied.");
        return report;
    }

    report.result = SkinUvCompatibility::ReprojectionRequired;
    report.reasons.emplace_back(
        "UV layouts or body variants differ; reprojection is eligible because surface correspondence is validated and any differing coordinate frame is registered.");
    return report;
}

} // namespace uvw::asset
