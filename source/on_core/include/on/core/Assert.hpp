#pragma once
#include <source_location>
#include <string_view>
namespace on::core {
[[noreturn]] void assertionFailure(std::string_view expression,std::string_view message={},
    std::source_location source=std::source_location::current()) noexcept;
} // namespace on::core
#define ON_ASSERT(condition) do { if(!(condition)) ::on::core::assertionFailure(#condition,{},std::source_location::current()); } while(false)
#define ON_ASSERT_MSG(condition,message) do { if(!(condition)) ::on::core::assertionFailure(#condition,(message),std::source_location::current()); } while(false)
#ifndef NDEBUG
#define ON_DEBUG_ASSERT(condition) ON_ASSERT(condition)
#else
#define ON_DEBUG_ASSERT(condition) do { (void)sizeof(condition); } while(false)
#endif
