#pragma once

#include <stdint.h>
#include <stddef.h>

// ---- Video stream --------------------------------------------------------

constexpr uint16_t TCP_PORT = 63333;

// Biggest JPEG accepted. A full-screen frame at quality 80 is a few KB on an
// M5StickC Plus (240x135) and somewhat more on a Core2 (320x240).
constexpr size_t MAX_JPEG_SIZE = 64 * 1024;

// If the PC sends nothing for this long, the next frame is requested again.
constexpr unsigned long FRAME_TIMEOUT_MS = 1000;

// With no frames for this long, the waiting screen comes back.
constexpr unsigned long IDLE_AFTER_MS = 3000;

// ---- Display -------------------------------------------------------------

// Landscape fits a PC screen or a webcam much better than portrait
constexpr bool PREFER_LANDSCAPE = true;

// Frame rate and frame size in a corner. Button A shows / hides them.
constexpr bool SHOW_STATS_AT_START = true;

// ---- WiFi ----------------------------------------------------------------

constexpr unsigned long WIFI_TIMEOUT_MS = 20000;
