#pragma once

#include <spdlog/spdlog.h>
#include <spdlog/sinks/stdout_color_sinks.h>
#include <memory>
#include <string_view>

namespace p2p::logging {

class Logger {
public:
    static void init(std::string_view loggerName = "p2p") {
        if (!spdlog::get(std::string(loggerName))) {
            auto console_sink = std::make_shared<spdlog::sinks::stdout_color_sink_mt>();
            console_sink->set_pattern("[%Y-%m-%d %H:%M:%S.%e] [%n] [%^%l%$] %v");
            
            auto logger = std::make_shared<spdlog::logger>(std::string(loggerName), console_sink);
            logger->set_level(spdlog::level::debug);
            spdlog::register_logger(logger);
        }
    }

    [[nodiscard]] static std::shared_ptr<spdlog::logger> get(std::string_view name = "p2p") {
        auto logger = spdlog::get(std::string(name));
        if (!logger) {
            init(name);
            logger = spdlog::get(std::string(name));
        }
        return logger;
    }
};

} // namespace p2p::logging

#define LOG_TRACE(...) SPDLOG_LOGGER_TRACE(::p2p::logging::Logger::get(), __VA_ARGS__)
#define LOG_DEBUG(...) SPDLOG_LOGGER_DEBUG(::p2p::logging::Logger::get(), __VA_ARGS__)
#define LOG_INFO(...)  SPDLOG_LOGGER_INFO(::p2p::logging::Logger::get(), __VA_ARGS__)
#define LOG_WARN(...)  SPDLOG_LOGGER_WARN(::p2p::logging::Logger::get(), __VA_ARGS__)
#define LOG_ERROR(...) SPDLOG_LOGGER_ERROR(::p2p::logging::Logger::get(), __VA_ARGS__)
#define LOG_CRITICAL(...) SPDLOG_LOGGER_CRITICAL(::p2p::logging::Logger::get(), __VA_ARGS__)
