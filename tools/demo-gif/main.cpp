// Draws the animation at the top of the README: a PC desktop with the mouse
// moving around, and an M5StickC Plus showing the part of the screen around
// the pointer, as the sender does with its default options.
//
//   demo_gif <output folder>
//
// It is an illustration: everything is drawn procedurally, no frames are
// encoded or sent. Same output on every run.

#include <cstdio>
#include <cmath>
#include <string>
#include <vector>
#include <array>
#include <algorithm>

#include "GifWriter.h"

static const float PI_F = 3.14159265f;
static const int FRAME_MS = 100;
static const int FRAMES = 90;  // 9 s

// Desktop of the fake PC, in its own pixels
static const int DESK_W = 384, DESK_H = 216;
// M5StickC Plus screen, landscape
static const int SCREEN_W = 240, SCREEN_H = 135;
// Area captured around the pointer (same shape as the M5StickC Plus screen)
static const float CAPTURE_W = 128, CAPTURE_H = CAPTURE_W * SCREEN_H / SCREEN_W;

// ---- RGB image ---------------------------------------------------------------

struct Color
{
	float R = 0, G = 0, B = 0;
};

static Color Rgb8(uint32_t c) { return { (float)((c >> 16) & 0xFF), (float)((c >> 8) & 0xFF), (float)(c & 0xFF) }; }
static Color Mix(Color a, Color b, float t) { return { a.R + (b.R - a.R) * t, a.G + (b.G - a.G) * t, a.B + (b.B - a.B) * t }; }

static Color Hsv(float h, float s, float v)
{
	h = (h - floorf(h)) * 6.0f;
	const int i = (int)h;
	const float f = h - i, p = v * (1 - s), q = v * (1 - s * f), t = v * (1 - s * (1 - f));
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
	return { r * 255, g * 255, b * 255 };
}

struct Image
{
	int W, H;
	std::vector<Color> Px;

	Image(int w, int h, Color background = {}) : W(w), H(h), Px((size_t)w * h, background) {}

	void Set(int x, int y, Color c) { if (x >= 0 && y >= 0 && x < W && y < H) Px[(size_t)y * W + x] = c; }

	void FillRect(int x, int y, int w, int h, Color c)
	{
		for (int j = y; j < y + h; j++)
			for (int i = x; i < x + w; i++) Set(i, j, c);
	}

	void FillRoundRect(int x, int y, int w, int h, int r, Color c)
	{
		for (int j = 0; j < h; j++)
			for (int i = 0; i < w; i++)
			{
				const int dx = i < r ? r - i : (i >= w - r ? i - (w - r - 1) : 0);
				const int dy = j < r ? r - j : (j >= h - r ? j - (h - r - 1) : 0);
				if (dx * dx + dy * dy <= r * r) Set(x + i, y + j, c);
			}
	}
};

// ---- The fake desktop ----------------------------------------------------------

// 5x7 font, just the letters needed
static const char* Glyph(char ch)
{
	switch (ch)
	{
	case 'H': return "10001100011000111111100011000110001";
	case 'E': return "11111100001000011110100001000011111";
	case 'L': return "10000100001000010000100001000011111";
	case 'O': return "01110100011000110001100011000101110";
	case '!': return "00100001000010000100001000000000100";
	default: return "00000000000000000000000000000000000";
	}
}

struct Window
{
	float X, Y, W, H;
	int Content;
};

// Video player, bouncing balls, text, smiley
static const Window WINDOWS[] = {
	{ 14, 14, 180, 112, 0 },
	{ 214, 22, 156, 100, 1 },
	{ 30, 142, 160, 60, 2 },
	{ 236, 136, 96, 68, 3 },
};
static const float TITLE_H = 9;

// Colour of the window content at (u, v) in [0, 1)
static Color Content(int content, float u, float v, float t)
{
	switch (content)
	{
	case 0:  // Plasma "video"
	{
		const float x = u * 7, y = v * 4.5f;
		const float p = sinf(x + t * 2) + sinf(y * 1.3f - t * 1.5f) + sinf((x + y) * 0.7f + t) + sinf(sqrtf(x * x + y * y) * 1.2f - t * 2);
		return Hsv(p * 0.125f + t * 0.1f, 0.9f, 1.0f);
	}
	case 1:  // Bouncing balls
	{
		static const uint32_t colors[] = { 0xFF3B30, 0x34C759, 0x0A84FF, 0xFFD60A };
		const float aspect = 156.0f / (100 - TITLE_H);
		for (int i = 0; i < 4; i++)
		{
			auto tri = [](float s) { s = s - floorf(s); return s < 0.5f ? s * 2 : 2 - s * 2; };
			const float r = 0.13f;
			const float bx = r / aspect + (1 - 2 * r / aspect) * tri(t * (0.21f + i * 0.05f) + i * 0.23f);
			const float by = r + (1 - 2 * r) * tri(t * (0.33f - i * 0.04f) + i * 0.41f);
			const float dx = (u - bx) * aspect, dy = v - by;
			if (dx * dx + dy * dy < r * r) return Rgb8(colors[i]);
		}
		return { 16, 18, 48 };
	}
	case 2:  // HELLO!
	{
		const char* text = "HELLO!";
		const float px = 0.92f / 36;  // font pixel, in window units
		const float py = 0.7f / 7;
		const int col = (int)floorf((u - 0.04f) / px);
		const int row = (int)floorf((v - 0.15f) / py);
		if (col >= 0 && row >= 0 && row < 7 && col < 36 && col % 6 < 5 && Glyph(text[col / 6])[row * 5 + col % 6] == '1')
			return Hsv(col / 36.0f + t * 0.3f, 0.75f, 1.0f);
		return { 245, 245, 248 };
	}
	default:  // Smiley
	{
		const float aspect = 96.0f / (68 - TITLE_H);
		const float x = (u - 0.5f) * aspect, y = v - 0.5f - 0.03f * sinf(t * 6);
		const float d = sqrtf(x * x + y * y);
		if (d > 0.42f) return { 255, 236, 200 };
		const bool blink = fmodf(t, 2.5f) > 1.8f && fmodf(t, 2.5f) < 2.0f;
		for (float ex : { -0.14f, 0.14f })
		{
			const float dx = (x - ex) / 0.05f, dy = (y + 0.1f) / (blink ? 0.015f : 0.1f);
			if (dx * dx + dy * dy < 1) return { 20, 20, 30 };
		}
		const float my = y + 0.02f, md = sqrtf(x * x + my * my);
		if (my > 0.05f && md > 0.2f && md < 0.27f) return { 120, 30, 20 };
		if (d > 0.39f) return { 200, 120, 0 };
		return { 255, 205, 40 };
	}
	}
}

// Colour of the desktop at (x, y), in desktop pixels (fractions allowed)
static Color Desktop(float x, float y, float t)
{
	// The last window is on top
	for (int i = 3; i >= 0; i--)
	{
		const Window& w = WINDOWS[i];
		if (x < w.X || y < w.Y || x >= w.X + w.W || y >= w.Y + w.H) continue;
		if (y < w.Y + TITLE_H)
		{
			// Title bar with three dots
			const float bx = x - (w.X + w.W - 9), by = y - (w.Y + TITLE_H / 2);
			for (int b = 0; b < 3; b++)
			{
				const float dx = bx + b * 7;
				if (dx * dx + by * by < 5) return Rgb8(b == 0 ? 0xFF5F57 : b == 1 ? 0xFEBC2E : 0x28C840);
			}
			return Rgb8(0x3A3D4A);
		}
		return Content(w.Content, (x - w.X) / w.W, (y - w.Y - TITLE_H) / (w.H - TITLE_H), t);
	}

	// Wallpaper
	return Mix(Rgb8(0x1D2B64), Rgb8(0x6B2D7B), (x / DESK_W + y / DESK_H) * 0.5f);
}

// Pointer path: a slow Lissajous curve over the windows
static void Pointer(float t, float& x, float& y)
{
	x = DESK_W * (0.5f + 0.33f * sinf(t * 0.7f + 0.3f));
	y = DESK_H * (0.5f + 0.3f * sinf(t * 1.1f));
}

// Capture area, kept inside the desktop like the sender does
static void Capture(float t, float& x0, float& y0)
{
	float px, py;
	Pointer(t, px, py);
	x0 = std::clamp(px - CAPTURE_W / 2, 0.0f, DESK_W - CAPTURE_W);
	y0 = std::clamp(py - CAPTURE_H / 2, 0.0f, DESK_H - CAPTURE_H);
}

// ---- Scene ------------------------------------------------------------------------

static const Color BACKGROUND = { 30, 31, 38 };
static const int MON_X = 16, MON_Y = 14;

static void DrawMonitor(Image& img, float t)
{
	const int bezel = 10;
	img.FillRoundRect(MON_X, MON_Y, DESK_W + 2 * bezel, DESK_H + 2 * bezel, 10, Rgb8(0x0E0E12));
	img.FillRect(MON_X + (DESK_W + 2 * bezel) / 2 - 22, MON_Y + DESK_H + 2 * bezel, 44, 16, Rgb8(0x2B2B33));                // neck
	img.FillRoundRect(MON_X + (DESK_W + 2 * bezel) / 2 - 70, MON_Y + DESK_H + 2 * bezel + 16, 140, 8, 4, Rgb8(0x3A3A44));  // foot

	const int sx = MON_X + bezel, sy = MON_Y + bezel;
	for (int y = 0; y < DESK_H; y++)
		for (int x = 0; x < DESK_W; x++) img.Set(sx + x, sy + y, Desktop(x + 0.5f, y + 0.5f, t));

	// Capture area: dashed orange outline
	float cx, cy;
	Capture(t, cx, cy);
	const int x0 = sx + (int)cx, y0 = sy + (int)cy, x1 = x0 + (int)CAPTURE_W, y1 = y0 + (int)CAPTURE_H;
	const Color orange = Rgb8(0xFF8A1E);
	for (int x = x0; x <= x1; x++)
		if ((x / 4) % 2 == 0) { img.Set(x, y0, orange); img.Set(x, y1, orange); }
	for (int y = y0; y <= y1; y++)
		if ((y / 4) % 2 == 0) { img.Set(x0, y, orange); img.Set(x1, y, orange); }

	// Mouse pointer: white arrow with a black outline
	static const char* arrow[] = {
		"X", "XX", "XWX", "XWWX", "XWWWX", "XWWWWX", "XWWWWWX", "XWWWWWWX", "XWWWWWWWX", "XWWWWWXXXX", "XWWXWWX", "XWX XWWX", "XX  XWWX", "X    XWWX", "     XWWX", "      XX",
	};
	float px, py;
	Pointer(t, px, py);
	for (int j = 0; j < 16; j++)
		for (int i = 0; arrow[j][i]; i++)
		{
			if (arrow[j][i] == 'X') img.Set(sx + (int)px + i, sy + (int)py + j, { 0, 0, 0 });
			if (arrow[j][i] == 'W') img.Set(sx + (int)px + i, sy + (int)py + j, { 255, 255, 255 });
		}
}

// The M5StickC Plus, showing the capture area. 2x2 samples per pixel, like the
// area-average resize of the sender. Screen captures do not include the pointer.
static void DrawStickC(Image& img, int x, int y, float t)
{
	img.FillRoundRect(x, y, 300, 165, 22, Rgb8(0xE8562A));          // orange case
	img.FillRoundRect(x + 8, y + 8, 258, 149, 10, Rgb8(0x151515));  // front
	img.FillRoundRect(x + 272, y + 50, 20, 65, 8, Rgb8(0x2A2A2A));  // button A

	float cx, cy;
	Capture(t, cx, cy);
	const float k = CAPTURE_W / SCREEN_W;
	for (int j = 0; j < SCREEN_H; j++)
		for (int i = 0; i < SCREEN_W; i++)
		{
			Color sum;
			for (int s = 0; s < 4; s++)
			{
				const Color c = Desktop(cx + (i + 0.25f + 0.5f * (s & 1)) * k, cy + (j + 0.25f + 0.5f * (s >> 1)) * k, t);
				sum.R += c.R / 4; sum.G += c.G / 4; sum.B += c.B / 4;
			}
			img.Set(x + 17 + i, y + 15 + j, sum);
		}
}

// WiFi symbol: three arcs and a dot
static void DrawWifi(Image& img, int cx, int cy, float t)
{
	for (int y = -30; y <= 4; y++)
		for (int x = -30; x <= 30; x++)
		{
			const float d = sqrtf((float)(x * x + y * y));
			const float a = atan2f((float)-y, (float)x);
			if (d < 4) { img.Set(cx + x, cy + y, { 230, 230, 235 }); continue; }
			if (a < PI_F / 4 || a > 3 * PI_F / 4) continue;
			for (int arc = 1; arc <= 3; arc++)
			{
				// The arcs light up one after another, like a signal going out
				const bool lit = ((int)(t * 4) % 4) >= arc;
				if (fabsf(d - arc * 9.0f) < 2.2f) img.Set(cx + x, cy + y, lit ? Color{ 230, 230, 235 } : Color{ 80, 82, 95 });
			}
		}
}

// ---- GIF with one global palette (median cut) ------------------------------------

static bool SaveGif(const std::string& path, const std::vector<Image>& frames, int delayCs)
{
	struct Entry { int R, G, B; double N; };
	std::vector<double> hist(32768, 0);
	auto key = [](const Color& c) {
		const int r = std::clamp((int)c.R, 0, 255) >> 3, g = std::clamp((int)c.G, 0, 255) >> 3, b = std::clamp((int)c.B, 0, 255) >> 3;
		return (r << 10) | (g << 5) | b;
	};
	for (const Image& f : frames) for (const Color& c : f.Px) hist[key(c)]++;

	std::vector<Entry> entries;
	for (int k = 0; k < 32768; k++)
		if (hist[k] > 0) entries.push_back({ (k >> 10) & 31, (k >> 5) & 31, k & 31, hist[k] });

	// Median cut: split the box with most weight along its widest channel
	struct Box { int Begin, End; };
	std::vector<Box> boxes = { { 0, (int)entries.size() } };
	while (boxes.size() < 255)  // index 255 is "unchanged"
	{
		int best = -1, bestChannel = 0;
		double bestScore = 0;
		for (int i = 0; i < (int)boxes.size(); i++)
		{
			if (boxes[i].End - boxes[i].Begin < 2) continue;
			int lo[3] = { 31, 31, 31 }, hi[3] = { 0, 0, 0 };
			double n = 0;
			for (int e = boxes[i].Begin; e < boxes[i].End; e++)
			{
				const int v[3] = { entries[e].R, entries[e].G, entries[e].B };
				for (int ch = 0; ch < 3; ch++) { lo[ch] = std::min(lo[ch], v[ch]); hi[ch] = std::max(hi[ch], v[ch]); }
				n += entries[e].N;
			}
			for (int ch = 0; ch < 3; ch++)
			{
				const double score = (hi[ch] - lo[ch]) * sqrt(n);
				if (score > bestScore) { bestScore = score; best = i; bestChannel = ch; }
			}
		}
		if (best < 0) break;

		const Box box = boxes[best];
		std::sort(entries.begin() + box.Begin, entries.begin() + box.End, [&](const Entry& a, const Entry& b) {
			const int va = bestChannel == 0 ? a.R : bestChannel == 1 ? a.G : a.B;
			const int vb = bestChannel == 0 ? b.R : bestChannel == 1 ? b.G : b.B;
			return va < vb;
		});
		double total = 0, acc = 0;
		for (int e = box.Begin; e < box.End; e++) total += entries[e].N;
		int split = box.Begin + 1;
		for (int e = box.Begin; e < box.End - 1; e++)
		{
			acc += entries[e].N;
			if (acc >= total / 2) { split = e + 1; break; }
		}
		boxes[best] = { box.Begin, split };
		boxes.push_back({ split, box.End });
	}

	std::vector<uint32_t> palette;
	std::vector<std::array<float, 3>> pal;
	for (const Box& b : boxes)
	{
		double r = 0, g = 0, bl = 0, n = 0;
		for (int e = b.Begin; e < b.End; e++)
		{
			r += entries[e].R * entries[e].N; g += entries[e].G * entries[e].N; bl += entries[e].B * entries[e].N; n += entries[e].N;
		}
		const int R = (int)(r / n * 255 / 31 + 0.5), G = (int)(g / n * 255 / 31 + 0.5), B = (int)(bl / n * 255 / 31 + 0.5);
		palette.push_back((R << 16) | (G << 8) | B);
		pal.push_back({ (float)R, (float)G, (float)B });
	}

	// Nearest palette colour for every 15-bit colour that appears
	std::vector<uint8_t> lut(32768, 0);
	for (int k = 0; k < 32768; k++)
	{
		if (hist[k] == 0) continue;
		const float r = ((k >> 10) & 31) * 255.0f / 31, g = ((k >> 5) & 31) * 255.0f / 31, b = (k & 31) * 255.0f / 31;
		float best = 1e30f;
		for (int i = 0; i < (int)pal.size(); i++)
		{
			const float d = (pal[i][0] - r) * (pal[i][0] - r) + (pal[i][1] - g) * (pal[i][1] - g) + (pal[i][2] - b) * (pal[i][2] - b);
			if (d < best) { best = d; lut[k] = (uint8_t)i; }
		}
	}

	// Pixels that did not change since the previous frame are written as transparent,
	// which compresses much better (most of the picture is static)
	const uint8_t UNCHANGED = 255;
	palette.resize(256, 0);
	GifWriter gif;
	if (!gif.Open(path.c_str(), frames[0].W, frames[0].H, 1, palette)) return false;
	gif.SetKeepPrevious(true);
	std::vector<uint8_t> indices, previous;
	for (const Image& f : frames)
	{
		indices.resize(f.Px.size());
		for (size_t i = 0; i < f.Px.size(); i++) indices[i] = lut[key(f.Px[i])];

		gif.SetTransparent(previous.empty() ? -1 : UNCHANGED);
		std::vector<uint8_t> delta = indices;
		if (!previous.empty())
			for (size_t i = 0; i < delta.size(); i++)
				if (indices[i] == previous[i]) delta[i] = UNCHANGED;
		gif.AddFrame(delta, delayCs);
		previous = indices;
	}
	gif.Close();
	printf("%s: %zu frames, %zu colours\n", path.c_str(), frames.size(), pal.size());
	return true;
}

// ---- Main ---------------------------------------------------------------------------

int main(int argc, char** argv)
{
	const std::string out = argc > 1 ? argv[1] : ".";

	const int monitorW = DESK_W + 20;
	const int width = MON_X + monitorW + 90 + 300 + 16;
	const int height = MON_Y + DESK_H + 20 + 24 + 14;
	const int stickX = MON_X + monitorW + 90, stickY = MON_Y + (DESK_H + 20 - 165) / 2;

	std::vector<Image> frames;
	for (int f = 0; f < FRAMES; f++)
	{
		const float t = f * FRAME_MS / 1000.0f;
		Image img(width, height, BACKGROUND);
		DrawMonitor(img, t);
		DrawWifi(img, MON_X + monitorW + 45, stickY + 95, t);
		DrawStickC(img, stickX, stickY, t);
		frames.push_back(img);
	}
	return SaveGif(out + "/demo.gif", frames, FRAME_MS / 10) ? 0 : 1;
}
