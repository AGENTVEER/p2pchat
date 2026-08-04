// ============================================================
// common/logger.cpp
// spdlog initialization and named-logger cache
// ============================================================

#include "common/logger.hpp"

#include <mutex>
#include <unordered_map>

#include <spdlog/sinks/stdout_color_sinks.h>
#include <spdlog/sinks/rotating_file_sink.h>

namespace p2p::log {

namespace {

std::once_flag                                          init_flag;
std::vector<spdlog::sink_ptr>                          global_sinks;
std::mutex                                             cache_mutex;
std::unordered_map<std::string,
    std::shared_ptr<spdlog::logger>>                   logger_cache;

} // anonymous namespace

void init(std::string_view log_file,
          spdlog::level::level_enum console_level,
          spdlog::level::level_enum file_level)
{
    std::call_once(init_flag, [&]() {
        // Console sink (coloured)
        auto console_sink = std::make_shared<spdlog::sinks::stdout_color_sink_mt>();
        console_sink->set_level(console_level);
        console_sink->set_pattern("[%Y-%m-%d %H:%M:%S.%e] [%^%l%$] [%n] %v");

        // Rotating file sink (10 MB × 5 files)
        auto file_sink = std::make_shared<spdlog::sinks::rotating_file_sink_mt>(
            std::string(log_file), 10 * 1024 * 1024, 5);
        file_sink->set_level(file_level);
        file_sink->set_pattern("[%Y-%m-%d %H:%M:%S.%e] [%l] [%n] [%s:%#] %v");

        global_sinks = { console_sink, file_sink };

        // Default logger
        auto default_logger = std::make_shared<spdlog::logger>(
            "p2p", global_sinks.begin(), global_sinks.end());
        default_logger->set_level(spdlog::level::trace);
        spdlog::set_default_logger(default_logger);
        spdlog::flush_every(std::chrono::seconds{5});
    });
}

std::shared_ptr<spdlog::logger> get(std::string_view name) {
    std::string key(name);
    {
        std::lock_guard lock{cache_mutex};
        auto it = logger_cache.find(key);
        if (it != logger_cache.end()) return it->second;
    }

    // Create child logger that inherits global sinks
    auto logger = std::make_shared<spdlog::logger>(
        key, global_sinks.begin(), global_sinks.end());
    logger->set_level(spdlog::level::trace);

    {
        std::lock_guard lock{cache_mutex};
        logger_cache.emplace(key, logger);
    }
    return logger;
}

} // namespace p2p::log
