// Just enough of M5Unified / M5GFX to run Ui.h on a PC.
// A canvas is an RGB565 buffer in RAM (not byte-swapped, unlike the real M5Canvas).
#pragma once

#include "Arduino.h"
#include <vector>
#include <algorithm>

enum : uint16_t { TFT_BLACK = 0x0000, TFT_WHITE = 0xFFFF };

class M5Canvas
{
public:
	int16_t width() const { return _w; }
	int16_t height() const { return _h; }

	void* createSprite(int w, int h)
	{
		_w = w;
		_h = h;
		_px.assign((size_t)w * h, 0);
		return _px.data();
	}
	void* getBuffer() { return _px.data(); }

	static uint16_t color565(uint8_t r, uint8_t g, uint8_t b) { return (uint16_t)(((r & 0xF8) << 8) | ((g & 0xFC) << 3) | (b >> 3)); }

	void drawPixel(int32_t x, int32_t y, uint16_t c)
	{
		if (x >= 0 && y >= 0 && x < _w && y < _h) _px[(size_t)y * _w + x] = c;
	}
	uint16_t readPixel(int32_t x, int32_t y) const
	{
		return (x >= 0 && y >= 0 && x < _w && y < _h) ? _px[(size_t)y * _w + x] : 0;
	}

	void fillScreen(uint16_t c) { std::fill(_px.begin(), _px.end(), c); }

	void fillRect(int32_t x, int32_t y, int32_t w, int32_t h, uint16_t c)
	{
		for (int32_t j = y; j < y + h; j++)
			for (int32_t i = x; i < x + w; i++) drawPixel(i, j, c);
	}

	void fillCircle(int32_t cx, int32_t cy, int32_t r, uint16_t c)
	{
		for (int32_t dy = -r; dy <= r; dy++)
			for (int32_t dx = -r; dx <= r; dx++)
				if (dx * dx + dy * dy <= r * r + r) drawPixel(cx + dx, cy + dy, c);
	}

private:
	int _w = 0, _h = 0;
	std::vector<uint16_t> _px;
};
