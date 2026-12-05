#pragma once

#include <stdint.h>
#include <stddef.h>

// ---- LED matrix ----------------------------------------------------------

// G26 is on the HAT connector of the M5StickC Plus
constexpr uint8_t LED_DATA_PIN = 26;

constexpr int MATRIX_WIDTH = 16;
constexpr int MATRIX_HEIGHT = 16;
constexpr int NUM_LEDS = MATRIX_WIDTH * MATRIX_HEIGHT;

// How the strip is folded. Most 16x16 panels are one strip that runs down the
// first column, up the second one, and so on (column serpentine).
constexpr bool MATRIX_COLUMN_MAJOR = true;
constexpr bool MATRIX_SERPENTINE = true;

// Button A cycles through these brightness levels (0-255).
// 256 LEDs at full white draw ~15 A: keep it low unless your supply can take it.
constexpr uint8_t BRIGHTNESS_LEVELS[] = { 8, 16, 32, 64 };
constexpr int DEFAULT_BRIGHTNESS_LEVEL = 1;

// LEDs are linear, our eyes are not. Without gamma correction dark colours
// look washed out and everything seems pale.
constexpr float LED_GAMMA = 2.2f;

// ---- Video stream --------------------------------------------------------

constexpr uint16_t TCP_PORT = 63333;

// Biggest JPEG accepted. The sender sends 128x128 frames by default: about 4-8 KB each.
constexpr size_t MAX_JPEG_SIZE = 32 * 1024;

// If the PC sends nothing for this long, the next frame is requested again.
constexpr unsigned long FRAME_TIMEOUT_MS = 1000;

// With no frames for this long, the matrix goes back to the waiting animation.
constexpr unsigned long IDLE_AFTER_MS = 3000;

// ---- WiFi ----------------------------------------------------------------

constexpr unsigned long WIFI_TIMEOUT_MS = 20000;
