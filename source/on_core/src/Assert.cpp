#include "on/core/Assert.hpp"
#include "on/core/Log.hpp"
#include <cstdio>
#include <cstdlib>
#include <string>
namespace on::core {
[[noreturn]] void assertionFailure(std::string_view expression,std::string_view message,std::source_location source) noexcept {
    try {
        std::string detail{"Assertion failed: "}; detail.append(expression);
        if(!message.empty()) { detail.append(" — "); detail.append(message); }
        Logger::instance().write(LogLevel::Critical,"assert",detail,source);
    } catch(...) { std::fputs("Assertion failed (logging unavailable)\n",stderr); }
    std::abort();
}
} // namespace on::core
