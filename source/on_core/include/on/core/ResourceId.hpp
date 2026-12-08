#pragma once
#include <array>
#include <compare>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <string>
#include <string_view>
namespace on::core {
// Opaque 128-bit identity, not a content hash or asset serialization format.
class ResourceId final {
public:
    using Bytes=std::array<std::uint8_t,16>;
    constexpr ResourceId() noexcept=default;
    explicit constexpr ResourceId(Bytes bytes) noexcept : bytes_(bytes) {}
    [[nodiscard]] static ResourceId random();
    [[nodiscard]] static bool tryParse(std::string_view text,ResourceId& output) noexcept;
    [[nodiscard]] static ResourceId parse(std::string_view text);
    [[nodiscard]] constexpr const Bytes& bytes() const noexcept { return bytes_; }
    [[nodiscard]] constexpr bool isNull() const noexcept {
        for(const auto byte:bytes_) if(byte!=0) return false;
        return true;
    }
    [[nodiscard]] std::string toString() const;
    auto operator<=>(const ResourceId&) const=default;
private:
    Bytes bytes_{};
};
} // namespace on::core
namespace std {
template<> struct hash<on::core::ResourceId> {
    [[nodiscard]] std::size_t operator()(const on::core::ResourceId& id) const noexcept;
};
} // namespace std
