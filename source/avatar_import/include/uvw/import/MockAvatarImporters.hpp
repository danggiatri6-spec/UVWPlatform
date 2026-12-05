#pragma once

#include "IAvatarImporter.hpp"

namespace uvw::import {

/// Mock VRM 0.x/1.0 importer applying canonical coordinate conversion (+Y up, +Z forward).
class MockVrmImporter final : public IAvatarImporter {
public:
    [[nodiscard]] AvatarSourceFormat format() const noexcept override { return AvatarSourceFormat::MockVRM; }
    [[nodiscard]] std::string_view importerName() const noexcept override { return "MockVrmImporter"; }
    [[nodiscard]] ImportResult importFromMemory(std::string_view label) const override;
};

/// Mock glTF 2.0 importer (includes optional missing-Neck test mode when label == "no_neck").
class MockGltfImporter final : public IAvatarImporter {
public:
    [[nodiscard]] AvatarSourceFormat format() const noexcept override { return AvatarSourceFormat::MockGLTF; }
    [[nodiscard]] std::string_view importerName() const noexcept override { return "MockGltfImporter"; }
    [[nodiscard]] ImportResult importFromMemory(std::string_view label) const override;
};

/// Mock Second Life Bento importer applying verified SL (+X forward, +Z up) -> UVW (+Z forward, +Y up) transform.
class MockSlBentoImporter final : public IAvatarImporter {
public:
    [[nodiscard]] AvatarSourceFormat format() const noexcept override { return AvatarSourceFormat::MockSLBento; }
    [[nodiscard]] std::string_view importerName() const noexcept override { return "MockSlBentoImporter"; }
    [[nodiscard]] ImportResult importFromMemory(std::string_view label) const override;
};

} // namespace uvw::import
