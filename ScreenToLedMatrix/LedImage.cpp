#include "LedImage.h"
#include "config.h"

#include <math.h>

namespace
{
	uint8_t gammaTable[256];
	bool gammaReady = false;

	inline uint16_t Swap16(uint16_t v) { return (uint16_t)((v << 8) | (v >> 8)); }

	Rgb Hsv(float h, float s, float v)
	{
		h = (h - floorf(h)) * 6.0f;
		const int i = (int)h;
		const float f = h - i;
		const float p = v * (1 - s), q = v * (1 - s * f), t = v * (1 - s * (1 - f));
		float r, g, b;
		switch (i)
		{
		case 0: r = v; g = t; b = p; break;
		case 1: r = q; g = v; b = p; break;
		case 2: r = p; g = v; b = t; break;
		case 3: r = p; g = q; b = v; break;
		case 4: r = t; g = p; b = v; break;
		default: r = v; g = p; b = q; break;
		}
		return { (uint8_t)(r * 255), (uint8_t)(g * 255), (uint8_t)(b * 255) };
	}
}

void LedImage::Downscale(const uint16_t* src, int srcW, int srcH, int stride, bool swapBytes, Rgb* dst, int dstW, int dstH)
{
	for (int dy = 0; dy < dstH; dy++)
	{
		// Integer block bounds, so sizes that are not multiples still cover every pixel once
		const int y0 = dy * srcH / dstH;
		const int y1 = (dy + 1) * srcH / dstH > y0 ? (dy + 1) * srcH / dstH : y0 + 1;

		for (int dx = 0; dx < dstW; dx++)
		{
			const int x0 = dx * srcW / dstW;
			const int x1 = (dx + 1) * srcW / dstW > x0 ? (dx + 1) * srcW / dstW : x0 + 1;

			uint32_t r = 0, g = 0, b = 0;
			for (int y = y0; y < y1; y++)
			{
				const uint16_t* row = src + y * stride;
				for (int x = x0; x < x1; x++)
				{
					const uint16_t c = swapBytes ? Swap16(row[x]) : row[x];
					r += (c >> 11) & 0x1F;
					g += (c >> 5) & 0x3F;
					b += c & 0x1F;
				}
			}

			// Average and expand the 5/6-bit channels to 8 bits in one step
			const uint32_t n = (uint32_t)(x1 - x0) * (y1 - y0);
			dst[dy * dstW + dx] = { (uint8_t)(r * 255 / (31 * n)), (uint8_t)(g * 255 / (63 * n)), (uint8_t)(b * 255 / (31 * n)) };
		}
	}
}

void LedImage::MirrorX(uint16_t* pixels, int w, int h, int stride)
{
	for (int y = 0; y < h; y++)
	{
		uint16_t* row = pixels + y * stride;
		for (int x = 0; x < w / 2; x++)
		{
			const uint16_t tmp = row[x];
			row[x] = row[w - 1 - x];
			row[w - 1 - x] = tmp;
		}
	}
}

int LedImage::Index(int x, int y)
{
	if (MATRIX_COLUMN_MAJOR)
	{
		// Every other column runs bottom to top in a serpentine panel
		const int row = (MATRIX_SERPENTINE && (x & 1)) ? MATRIX_HEIGHT - 1 - y : y;
		return x * MATRIX_HEIGHT + row;
	}
	const int col = (MATRIX_SERPENTINE && (y & 1)) ? MATRIX_WIDTH - 1 - x : x;
	return y * MATRIX_WIDTH + col;
}

void LedImage::SetGamma(float gamma)
{
	for (int i = 0; i < 256; i++)
		gammaTable[i] = (uint8_t)(powf(i / 255.0f, gamma) * 255.0f + 0.5f);
	gammaReady = true;
}

Rgb LedImage::Gamma(Rgb c)
{
	if (!gammaReady) SetGamma(LED_GAMMA);
	return { gammaTable[c.R], gammaTable[c.G], gammaTable[c.B] };
}

void LedImage::RenderIdle(Rgb* image, int w, int h, unsigned long ms)
{
	const float TWO_PI_F = 6.2831853f;
	const float cx = (w - 1) * 0.5f, cy = (h - 1) * 0.5f;
	const float radius = (w < h ? w : h) * 0.36f;
	const float head = fmodf(ms * 0.004f, TWO_PI_F);  // about 1.5 turns per second

	for (int y = 0; y < h; y++)
		for (int x = 0; x < w; x++)
		{
			const float dx = x - cx, dy = y - cy;
			const float ring = 1.0f - fabsf(sqrtf(dx * dx + dy * dy) - radius) / 1.3f;
			if (ring <= 0)
			{
				image[y * w + x] = { 0, 0, 0 };
				continue;
			}

			// Angle behind the head of the comet, in [0, 2pi)
			const float angle = atan2f(dy, dx);
			float behind = fmodf(head - angle, TWO_PI_F);
			if (behind < 0) behind += TWO_PI_F;

			const float trail = expf(-behind * 0.9f);
			image[y * w + x] = Hsv(angle / TWO_PI_F + ms * 0.00005f, 1.0f, ring * trail);
		}
}
