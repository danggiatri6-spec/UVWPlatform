#pragma once
#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>
namespace on::core {
using Int8=std::int8_t; using Int16=std::int16_t; using Int32=std::int32_t; using Int64=std::int64_t;
using UInt8=std::uint8_t; using UInt16=std::uint16_t; using UInt32=std::uint32_t; using UInt64=std::uint64_t;
using Byte=std::byte; using Size=std::size_t; using String=std::string; using StringView=std::string_view;
inline constexpr UInt32 kInvalidIndex=static_cast<UInt32>(-1);
} // namespace on::core
