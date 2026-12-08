#include "on/core/Log.hpp"
#include "on/core/Clock.hpp"
#include <iostream>
#include <utility>
namespace on::core {
namespace {
[[nodiscard]] Logger::Sink makeDefaultSink() {
    return [](const LogRecord& record) {
        std::clog<<'['<<logLevelName(record.level)<<']';
        if(!record.category.empty()) std::clog<<'['<<record.category<<']';
        std::clog<<' '<<record.message;
        if(record.source.line()!=0)
            std::clog<<" ("<<record.source.file_name()<<':'<<record.source.line()<<')';
        std::clog<<'\n';
    };
}
}
Logger& Logger::instance() noexcept { static Logger logger; return logger; }
Logger::Logger() : sink_(makeDefaultSink()) {}
void Logger::setSink(Sink sink) {
    if(!sink) sink=makeDefaultSink();
    std::lock_guard lock{mutex_};
    sink_=std::move(sink);
}
void Logger::setMinimumLevel(LogLevel level) noexcept { std::lock_guard lock{mutex_}; minimumLevel_=level; }
LogLevel Logger::minimumLevel() const noexcept { std::lock_guard lock{mutex_}; return minimumLevel_; }
void Logger::write(LogLevel level,std::string_view category,std::string_view message,std::source_location source) {
    Sink sink;
    {
        std::lock_guard lock{mutex_};
        if(level==LogLevel::Off||level<minimumLevel_||minimumLevel_==LogLevel::Off) return;
        sink=sink_;
    }
    if(!sink) return;
    const LogRecord record{Clock::now(),level,std::string{category},std::string{message},source};
    sink(record);
}
std::string_view logLevelName(LogLevel level) noexcept {
    switch(level) {
    case LogLevel::Trace:return "trace"; case LogLevel::Debug:return "debug";
    case LogLevel::Info:return "info"; case LogLevel::Warning:return "warning";
    case LogLevel::Error:return "error"; case LogLevel::Critical:return "critical";
    case LogLevel::Off:return "off";
    }
    return "unknown";
}
} // namespace on::core
