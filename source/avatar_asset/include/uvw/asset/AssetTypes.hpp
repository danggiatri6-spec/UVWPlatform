#pragma once

#include <cstdint>
#include <map>
#include <string>
#include <variant>
#include <vector>

namespace uvw::asset {

using ResourceId = std::string;

/// Lightweight, dependency-free JSON-compatible value tree for preserving unknown extensions.
struct ExtensionValue {
    using Array = std::vector<ExtensionValue>;
    using Object = std::map<std::string, ExtensionValue>;
    using Storage = std::variant<
        std::nullptr_t,
        bool,
        std::int64_t,
        double,
        std::string,
        Array,
        Object>;

    Storage data{nullptr};

    ExtensionValue() = default;
    ExtensionValue(std::nullptr_t) : data(nullptr) {}
    ExtensionValue(bool v) : data(v) {}
    ExtensionValue(std::int64_t v) : data(v) {}
    ExtensionValue(int v) : data(static_cast<std::int64_t>(v)) {}
    ExtensionValue(double v) : data(v) {}
    ExtensionValue(std::string v) : data(std::move(v)) {}
    ExtensionValue(const char* v) : data(std::string(v)) {}
    ExtensionValue(Array v) : data(std::move(v)) {}
    ExtensionValue(Object v) : data(std::move(v)) {}

    [[nodiscard]] bool operator==(const ExtensionValue& other) const = default;
};

using AssetExtensions = std::map<std::string, ExtensionValue>;

struct ResourceRef {
    ResourceId resourceId;
    std::string uri;
    std::uint64_t byteLength = 0;
    std::string sha256;
    std::string mediaType;
    // Binary payload for resources embedded in a container (e.g. GLB bufferView images).
    // External resources keep this empty and are resolved by the resource-loading layer.
    std::vector<std::uint8_t> embeddedData;
};

enum class AvatarOrigin : std::uint8_t {
    NativeMakeHuman = 0,
    ImportedExternal = 1,
};

[[nodiscard]] constexpr const char* toString(AvatarOrigin origin) noexcept {
    switch (origin) {
    case AvatarOrigin::NativeMakeHuman:
        return "NativeMakeHuman";
    case AvatarOrigin::ImportedExternal:
        return "ImportedExternal";
    }
    return "ImportedExternal";
}

struct NativeAvatarManifest {
    std::string manifestId;
    std::string topologyStandard;
    std::string skeletonStandard;
    std::string morphTargetSetVersion;
    bool hasBodyMorphSliders = false;
    bool hasFaceMorphSliders = false;
    bool hasMuscleMorphSliders = false;

    [[nodiscard]] bool isComplete() const noexcept {
        return !manifestId.empty() &&
               !topologyStandard.empty() &&
               !skeletonStandard.empty() &&
               !morphTargetSetVersion.empty();
    }
};

struct AssetIdentity {
    std::string avatarUuid;
    std::string schemaVersion = "1.0.0";
    std::string assetVersion = "1.0.0";
    std::string morphParamVersion = "1.0.0";
};

struct AssetMetadata {
    std::string displayName;
    std::string author;
    std::string licenseUrl;
    std::vector<std::string> tags;
};

struct SourceProvenance {
    std::string sourceFormat = "native";
    std::string sourceSpecVersion;
    AssetExtensions preservedMetadata;
};

} // namespace uvw::asset
