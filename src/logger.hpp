#pragma once

#include <spdlog/spdlog.h>

#include <cstdlib>
#include <string>

inline void init_logging() {
    spdlog::set_pattern("[%Y-%m-%d %H:%M:%S.%e] [%^%l%$] [thread %t] %v");

    const char* level = std::getenv("LOG_LEVEL");
    if (level != nullptr && *level != '\0') {
        spdlog::set_level(spdlog::level::from_str(std::string(level)));
    } else {
        spdlog::set_level(spdlog::level::info);
    }
}
