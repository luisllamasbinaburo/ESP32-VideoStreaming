#pragma once

// Screen layout: the received frame on the left, a preview of the LED matrix on the right.
// Works for any landscape screen (M5StickC Plus: 240x135).

#include <M5Unified.h>
#include "config.h"
#include "LedImage.h"

struct Layout
{
	int FrameX, FrameY, FrameSize;  // square where the JPEG is drawn
	int PreviewX, PreviewY, Cell;   // LED preview, Cell pixels per LED
};

inline Layout ComputeLayout(int screenW, int screenH)
{
	const int MARGIN = 3;
	Layout l;

	l.FrameSize = min(screenH - 2 * MARGIN, (screenW - 3 * MARGIN) / 2);
	l.FrameX = MARGIN;
	l.FrameY = (screenH - l.FrameSize) / 2;

	const int previewArea = screenW - l.FrameSize - 3 * MARGIN;
	l.Cell = min(previewArea / MATRIX_WIDTH, (screenH - 2 * MARGIN) / MATRIX_HEIGHT);
	l.PreviewX = l.FrameX + l.FrameSize + MARGIN + (previewArea - l.Cell * MATRIX_WIDTH) / 2;
	l.PreviewY = (screenH - l.Cell * MATRIX_HEIGHT) / 2;
	return l;
}

// Each LED as a round dot, with the colour it shows (before gamma correction,
// which is how the eye sees it)
inline void DrawPreview(M5Canvas& screen, const Layout& l, const Rgb* image)
{
	screen.fillRect(l.PreviewX, l.PreviewY, l.Cell * MATRIX_WIDTH, l.Cell * MATRIX_HEIGHT, TFT_BLACK);

	const int radius = max(1, (l.Cell - 1) / 2);
	for (int y = 0; y < MATRIX_HEIGHT; y++)
		for (int x = 0; x < MATRIX_WIDTH; x++)
		{
			const Rgb c = image[y * MATRIX_WIDTH + x];
			// Off LEDs stay faintly visible, so the grid can be seen
			const uint16_t color = (c.R | c.G | c.B) ? screen.color565(c.R, c.G, c.B) : screen.color565(24, 24, 24);
			screen.fillCircle(l.PreviewX + x * l.Cell + l.Cell / 2, l.PreviewY + y * l.Cell + l.Cell / 2, radius, color);
		}
}
