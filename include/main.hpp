#pragma once

#include <android/log.h>

#include "beatsaber-hook/shared/utils/logging.hpp"
#include "scotland2/shared/loader.hpp"

static constexpr auto logger = Paper::ConstLoggerContext(MOD_ID);

#define LOG_INFO(...) logger.info(__VA_ARGS__)
#define LOG_DEBUG(...)
// #define LOG_DEBUG(...) logger.debug(__VA_ARGS__)

// Paper's file logging is hard to reach on-device; also emit key events to logcat.
#define SLOG_INFO(...) __android_log_print(ANDROID_LOG_INFO, "SliceVisualizer", __VA_ARGS__)
