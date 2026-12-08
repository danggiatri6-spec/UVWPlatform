#pragma once
#include <memory_resource>
namespace on::core {
using MemoryResource=std::pmr::memory_resource;
using MonotonicMemoryResource=std::pmr::monotonic_buffer_resource;
[[nodiscard]] inline MemoryResource* defaultMemoryResource() noexcept {
    return std::pmr::get_default_resource();
}
} // namespace on::core
