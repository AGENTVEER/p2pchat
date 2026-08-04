#pragma once

// ============================================================
// common/logger.hpp
// Centralized spdlog configuration
// ============================================================

#include <memory>
#include <string_view>

#include <spdlog/spdlog.h>
#include <spdlog/sinks/stdout_color_sinks.h>
#include <spdlog/sinks/rotating_file_sink.h>
#include <spdlog/fmt/ostr.h>

namespace p2p::log {

// Initialize the logging system; call once at startup
void init(std::string_view log_file = "p2p_chat.log",
          spdlog::level::level_enum console_level = spdlog::level::info,
          spdlog::level::level_enum file_level    = spdlog::level::trace);

// Get a named child logger (cached)
std::shared_ptr<spdlog::logger> get(std::string_view name);

// Convenience macros that include component context
#define P2P_LOG_TRACE(logger, ...)    SPDLOG_LOGGER_TRACE(logger, __VA_ARGS__)
#define P2P_LOG_DEBUG(logger, ...)    SPDLOG_LOGGER_DEBUG(logger, __VA_ARGS__)
#define P2P_LOG_INFO(logger, ...)     SPDLOG_LOGGER_INFO(logger, __VA_ARGS__)
#define P2P_LOG_WARN(logger, ...)     SPDLOG_LOGGER_WARN(logger, __VA_ARGS__)
#define P2P_LOG_ERROR(logger, ...)    SPDLOG_LOGGER_ERROR(logger, __VA_ARGS__)
#define P2P_LOG_CRITICAL(logger, ...) SPDLOG_LOGGER_CRITICAL(logger, __VA_ARGS__)

} // namespace p2p::log
