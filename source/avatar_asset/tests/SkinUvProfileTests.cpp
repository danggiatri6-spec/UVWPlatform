#include <catch2/catch_test_macros.hpp>

#include <limits>

#include "uvw/asset/SkinUvProfile.hpp"

using namespace uvw::asset;

namespace {

SkinUvProfile makeTargetProfile() {
    SkinUvProfile profile;
    profile.profileId = "uvw.female.body";
    profile.version = "1.0.0";
    profile.bodyVariant = SkinBodyVariant::Female;
    profile.coordinateFrame.frameId = "uvw.model.y-up.right-handed.meters";
    profile.uvSetIndex = 0;
    profile.coordinateOrigin = SkinUvCoordinateOrigin::BottomLeft;
    profile.layoutFingerprint = "sha256:target-layout-fingerprint";
    profile.regions = {
        {SkinSemanticRegion::Head, SkinZone::Head, true},
        {SkinSemanticRegion::Neck, SkinZone::Body, true},
        {SkinSemanticRegion::TorsoFront, SkinZone::Body, true},
        {SkinSemanticRegion::TorsoBack, SkinZone::Body, true},
        {SkinSemanticRegion::LeftHand, SkinZone::Body, true},
        {SkinSemanticRegion::RightHand, SkinZone::Body, true},
    };
    return profile;
}

SkinSourceUvDescriptor makeMatchingSource(const SkinUvProfile& target) {
    SkinSourceUvDescriptor source;
    source.sourceProfileId = target.profileId;
    source.sourceProfileVersion = target.version;
    source.bodyVariant = target.bodyVariant;
    source.coordinateFrame = target.coordinateFrame;
    source.uvSetIndex = target.uvSetIndex;
    source.coordinateOrigin = target.coordinateOrigin;
    source.layoutFingerprint = target.layoutFingerprint;
    source.regions = target.regions;
    source.textureMetadataSupported = true;
    source.materialSemanticsValidated = true;
    return source;
}

} // namespace

TEST_CASE("Skin UV profile accepts a versioned profile with unique semantic regions", "[skin][uv-profile]") {
    const auto result = SkinUvCompatibilityClassifier::validateProfile(makeTargetProfile());
    REQUIRE(result.valid);
    REQUIRE(result.errors.empty());
}

TEST_CASE("Skin UV profile rejects missing identity, unsupported UV set, and duplicate regions", "[skin][uv-profile]") {
    auto profile = makeTargetProfile();
    profile.profileId.clear();
    profile.uvSetIndex = 2;
    profile.regions.push_back(profile.regions.front());

    const auto result = SkinUvCompatibilityClassifier::validateProfile(profile);
    REQUIRE_FALSE(result.valid);
    REQUIRE(result.errors.size() >= 3);
}

TEST_CASE("Skin UV profile rejects invalid Head and Body region assignments", "[skin][uv-profile]") {
    auto profile = makeTargetProfile();
    profile.regions.front().zone = SkinZone::Body;
    profile.regions[2].zone = SkinZone::Head;

    const auto result = SkinUvCompatibilityClassifier::validateProfile(profile);
    REQUIRE_FALSE(result.valid);
}

TEST_CASE("Neck zone remains profile-defined to support explicit neck seam policy", "[skin][uv-profile]") {
    auto profile = makeTargetProfile();
    profile.regions[1].zone = SkinZone::Head;

    REQUIRE(SkinUvCompatibilityClassifier::validateProfile(profile).valid);
}

TEST_CASE("Exact versioned UV profile and body variant are directly compatible", "[skin][uv-compatibility]") {
    const auto target = makeTargetProfile();
    const auto source = makeMatchingSource(target);

    const auto result = SkinUvCompatibilityClassifier::classify(source, target);
    REQUIRE(result.result == SkinUvCompatibility::DirectUvCompatible);
    REQUIRE(result.isDirectUvCompatible());
}

TEST_CASE("Different UV layout requires validated surface correspondence", "[skin][uv-compatibility]") {
    const auto target = makeTargetProfile();
    auto source = makeMatchingSource(target);
    source.sourceProfileId = "external.makehuman.female";
    source.sourceProfileVersion = "2.1.0";
    source.layoutFingerprint = "sha256:external-layout";

    SECTION("Without validated correspondence, reject") {
        const auto result = SkinUvCompatibilityClassifier::classify(source, target);
        REQUIRE(result.result == SkinUvCompatibility::Unsupported);
    }

    SECTION("With validated correspondence, reprojection is required") {
        source.surfaceCorrespondenceValidated = true;
        const auto result = SkinUvCompatibilityClassifier::classify(source, target);
        REQUIRE(result.result == SkinUvCompatibility::ReprojectionRequired);
    }
}

TEST_CASE("Different body variant cannot use direct UV reuse", "[skin][uv-compatibility]") {
    const auto target = makeTargetProfile();
    auto source = makeMatchingSource(target);
    source.bodyVariant = SkinBodyVariant::Male;

    REQUIRE(SkinUvCompatibilityClassifier::classify(source, target).result ==
            SkinUvCompatibility::Unsupported);

    source.surfaceCorrespondenceValidated = true;
    REQUIRE(SkinUvCompatibilityClassifier::classify(source, target).result ==
            SkinUvCompatibility::ReprojectionRequired);
}

TEST_CASE("Missing required semantic region is rejected even when correspondence is claimed", "[skin][uv-compatibility]") {
    const auto target = makeTargetProfile();
    auto source = makeMatchingSource(target);
    source.sourceProfileId = "external.skin";
    source.layoutFingerprint = "sha256:external";
    source.surfaceCorrespondenceValidated = true;
    source.regions.erase(source.regions.begin() + 2);

    const auto result = SkinUvCompatibilityClassifier::classify(source, target);
    REQUIRE(result.result == SkinUvCompatibility::Unsupported);
}

TEST_CASE("Semantic region zone mismatch is rejected", "[skin][uv-compatibility]") {
    const auto target = makeTargetProfile();
    auto source = makeMatchingSource(target);
    source.sourceProfileId = "external.skin";
    source.layoutFingerprint = "sha256:external";
    source.surfaceCorrespondenceValidated = true;
    source.regions[0].zone = SkinZone::Body;

    const auto result = SkinUvCompatibilityClassifier::classify(source, target);
    REQUIRE(result.result == SkinUvCompatibility::Unsupported);
}

TEST_CASE("Unvalidated texture metadata or material semantics fail closed", "[skin][uv-compatibility]") {
    const auto target = makeTargetProfile();
    auto source = makeMatchingSource(target);

    source.textureMetadataSupported = false;
    REQUIRE(SkinUvCompatibilityClassifier::classify(source, target).result ==
            SkinUvCompatibility::Unsupported);

    source.textureMetadataSupported = true;
    source.materialSemanticsValidated = false;
    REQUIRE(SkinUvCompatibilityClassifier::classify(source, target).result ==
            SkinUvCompatibility::Unsupported);
}

TEST_CASE("Different coordinate conventions cannot be directly reused", "[skin][uv-compatibility]") {
    const auto target = makeTargetProfile();
    auto source = makeMatchingSource(target);
    source.coordinateOrigin = SkinUvCoordinateOrigin::TopLeft;

    REQUIRE(SkinUvCompatibilityClassifier::classify(source, target).result ==
            SkinUvCompatibility::Unsupported);

    source.surfaceCorrespondenceValidated = true;
    REQUIRE(SkinUvCompatibilityClassifier::classify(source, target).result ==
            SkinUvCompatibility::ReprojectionRequired);
}

TEST_CASE("Skin coordinate frame rejects invalid axes, handedness, and unit scales", "[skin][coordinate-frame]") {
    auto profile = makeTargetProfile();

    SECTION("Missing frame identity") {
        profile.coordinateFrame.frameId.clear();
    }
    SECTION("Parallel up and forward axes") {
        profile.coordinateFrame.forwardAxis = SkinAxisDirection::NegativeY;
    }
    SECTION("Invalid axis enum") {
        profile.coordinateFrame.upAxis = static_cast<SkinAxisDirection>(255);
    }
    SECTION("Invalid handedness enum") {
        profile.coordinateFrame.handedness = static_cast<SkinCoordinateHandedness>(255);
    }
    SECTION("Zero unit scale") {
        profile.coordinateFrame.metersPerUnit = 0.0;
    }
    SECTION("Negative unit scale") {
        profile.coordinateFrame.metersPerUnit = -1.0;
    }
    SECTION("Non-finite unit scale") {
        profile.coordinateFrame.metersPerUnit = std::numeric_limits<double>::quiet_NaN();
    }

    REQUIRE_FALSE(SkinUvCompatibilityClassifier::validateProfile(profile).valid);
}

TEST_CASE("Different coordinate frames require validated registration before reprojection", "[skin][coordinate-frame][uv-compatibility]") {
    const auto target = makeTargetProfile();
    auto source = makeMatchingSource(target);
    source.sourceProfileId = "external.skin";
    source.layoutFingerprint = "sha256:external-layout";
    source.surfaceCorrespondenceValidated = true;
    source.coordinateFrame.frameId = "external.z-up.left-handed.centimeters";
    source.coordinateFrame.upAxis = SkinAxisDirection::PositiveZ;
    source.coordinateFrame.forwardAxis = SkinAxisDirection::NegativeY;
    source.coordinateFrame.handedness = SkinCoordinateHandedness::LeftHanded;
    source.coordinateFrame.metersPerUnit = 0.01;

    SECTION("Correspondence without frame registration is rejected") {
        const auto result = SkinUvCompatibilityClassifier::classify(source, target);
        REQUIRE(result.result == SkinUvCompatibility::Unsupported);
    }

    SECTION("Registered source frame is eligible for reprojection") {
        source.registrationValidated = true;
        const auto result = SkinUvCompatibilityClassifier::classify(source, target);
        REQUIRE(result.result == SkinUvCompatibility::ReprojectionRequired);
    }
}

TEST_CASE("Exact coordinate frame is part of direct UV compatibility identity", "[skin][coordinate-frame][uv-compatibility]") {
    const auto target = makeTargetProfile();
    auto source = makeMatchingSource(target);
    source.coordinateFrame.metersPerUnit = 0.01;

    REQUIRE(SkinUvCompatibilityClassifier::classify(source, target).result ==
            SkinUvCompatibility::Unsupported);

    source.surfaceCorrespondenceValidated = true;
    REQUIRE(SkinUvCompatibilityClassifier::classify(source, target).result ==
            SkinUvCompatibility::Unsupported);

    source.registrationValidated = true;
    REQUIRE(SkinUvCompatibilityClassifier::classify(source, target).result ==
            SkinUvCompatibility::ReprojectionRequired);
}
