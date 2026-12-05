#pragma once

// Image processing between the decoded frame and the LED matrix.
// Plain C++ with no Arduino dependencies, so the PC simulator runs the same code.

#include <stdint.h>

struct Rgb
{
	uint8_t R, G, B;
};

namespace LedImage
{
	// Shrinks an RGB565 image to dstW x dstH. Each output pixel is the average of
	// the block of source pixels it covers, which works as anti-aliasing: a thin
	// line that covers a quarter of a block lights its LED at a quarter of the brightness.
	// swapBytes: M5GFX sprites keep RGB565 pixels byte-swapped in memory.
	// stride: pixels per row in src (the source can be a region of a bigger buffer).
	void Downscale(const uint16_t* src, int srcW, int srcH, int stride, bool swapBytes, Rgb* dst, int dstW, int dstH);

	// Flips a region of an RGB565 buffer left-right (handy with a webcam: it behaves like a mirror)
	void MirrorX(uint16_t* pixels, int w, int h, int stride);

	// Position of the LED at (x, y) in the strip, following the wiring in config.h
	int Index(int x, int y);

	// Gamma correction from perceived colour to LED duty cycle
	void SetGamma(float gamma);
	Rgb Gamma(Rgb c);

	// Waiting animation: a rainbow comet orbiting the centre of the matrix
	void RenderIdle(Rgb* image, int w, int h, unsigned long ms);
}
