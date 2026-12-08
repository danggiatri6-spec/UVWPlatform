#pragma once
#include "on/core/Time.hpp"
#include <functional>
#include <mutex>
#include <source_location>
#include <string>
#include <string_view>
namespace on::core {
enum class LogLevel { Trace, Debug, Info, Warning, Error, Critical, Off };
struct LogRecord final {
    TimePoint timestamp{};
    LogLevel level{LogLevel::Info};
    std::string category;
    std::string message;
    std::source_location source=std::source_location::current();
};
class Logger final {
public:
    // A configured Sink may be invoked concurrently by multiple writer threads.
    // Sink implementations must synchronize any shared state they access.
    using Sink=std::function<void(const LogRecord&)>;
    [[nodiscard]] static Logger& instance();
    void setSink(Sink sink);
    void setMinimumLevel(LogLevel level);
    [[nodiscard]] LogLevel minimumLevel() const;
    void write(LogLevel level,std::string_view category,std::string_view message,
               std::source_location source=std::source_location::current());
private:
    Logger();
    mutable std::mutex mutex_;
    Sink sink_;
    LogLevel minimumLevel_{LogLevel::Info};
};
[[nodiscard]] std::string_view logLevelName(LogLevel level) noexcept;
} // namespace on::core
