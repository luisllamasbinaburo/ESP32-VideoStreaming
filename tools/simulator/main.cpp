// Runs the image pipeline of the sketch on a PC and records the README images.
//
//   screen_sim <output folder>
//
// demo.gif      an M5StickC Plus and the 16x16 LED matrix showing a few animated scenes
// pipeline.gif  received frame -> 16x16 average -> LEDs
//
// The frames are drawn here instead of being received over WiFi and decoded, but from
// there on it is the code of the sketch: LedImage::Downscale and DrawPreview (Ui.h).

#include <cstdio>
#include <string>
#include <vector>
#include <algorithm>
#include <array>

#include "Arduino.h"
#include "M5Unified.h"
#include "../../ScreenToLedMatrix/config.h"
#include "../../ScreenToLedMatrix/LedImage.h"
#include "../../ScreenToLedMatrix/Ui.h"
#include "GifWriter.h"

static const int SCREEN_W = 240, SCREEN_H = 135;  // M5StickC Plus in landscape
static const int FRAME_MS = 100;
static const int SCENE_SECONDS[] = { 2, 2, 2, 3 };
static const float PI_F = 3.14159265f;

// ---- RGB888 image ----------------------------------------------------------

struct Color
{
	float R = 0, G = 0, B = 0;
};

struct Image
{
	int W, H;
	std::vector<Color> Px;

	Image(int w, int h, Color background = {}) : W(w), H(h), Px((size_t)w * h, background) {}

	Color& At(int x, int y) { return Px[(size_t)y * W + x]; }
	bool Inside(int x, int y) const { return x >= 0 && y >= 0 && x < W && y < H; }

	void Set(int x, int y, Color c) { if (Inside(x, y)) At(x, y) = c; }
	void Add(int x, int y, Color c, float k)
	{
		if (!Inside(x, y)) return;
		Color& p = At(x, y);
		p.R += c.R * k; p.G += c.G * k; p.B += c.B * k;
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

	void Blit(const M5Canvas& canvas, int x, int y)
	{
		for (int j = 0; j < canvas.height(); j++)
			for (int i = 0; i < canvas.width(); i++)
			{
				const uint16_t c = canvas.readPixel(i, j);
				Set(x + i, y + j, { ((c >> 11) & 0x1F) * 255.0f / 31, ((c >> 5) & 0x3F) * 255.0f / 63, (c & 0x1F) * 255.0f / 31 });
			}
	}
};

static Color Rgb8(uint32_t c) { return { (float)((c >> 16) & 0xFF), (float)((c >> 8) & 0xFF), (float)(c & 0xFF) }; }

static Color Hsv(float h, float s, float v)
{
	const Rgb c = [&] {
		h = (h - floorf(h)) * 6.0f;
		const int i = (int)h;
		const float f = h - i, p = v * (1 - s), q = v * (1 - s * f), t = v * (1 - s * (1 - f));
		float r, g, b;
		switch (i) { case 0: r = v; g = t; b = p; break; case 1: r = q; g = v; b = p; break; case 2: r = p; g = v; b = t; break;
		             case 3: r = p; g = q; b = v; break; case 4: r = t; g = p; b = v; break; default: r = v; g = p; b = q; }
		return Rgb{ (uint8_t)(r * 255), (uint8_t)(g * 255), (uint8_t)(b * 255) };
	}();
	return { (float)c.R, (float)c.G, (float)c.B };
}

// ---- Scenes: what the PC would be sending -------------------------------------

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

// Colour of pixel (u, v) in [0, 1) of scene `scene` at time t (seconds)
static Color Scene(int scene, float u, float v, float t)
{
	switch (scene)
	{
	case 0:  // Smiley
	{
		const float bob = 0.03f * sinf(t * 6);
		const float x = u - 0.5f, y = v - 0.5f - bob;
		const float d = sqrtf(x * x + y * y);
		if (d > 0.4f) return Hsv(0.58f, 0.6f, 0.35f + 0.4f * v);                       // sky
		const bool blink = fmodf(t, 2.0f) > 1.3f && fmodf(t, 2.0f) < 1.5f;
		for (float ex : { -0.14f, 0.14f })
		{
			const float dx = (x - ex) / 0.05f, dy = (y + 0.1f) / (blink ? 0.012f : 0.09f);
			if (dx * dx + dy * dy < 1) return { 20, 20, 30 };                            // eyes
		}
		const float my = y + 0.02f;
		const float md = sqrtf(x * x + my * my);
		if (my > 0.05f && md > 0.19f && md < 0.26f) return { 120, 30, 20 };           // mouth
		if (d > 0.37f) return { 200, 120, 0 };                                          // outline
		return { 255, 205, 40 };                                                        // face
	}
	case 1:  // Plasma
	{
		const float x = u * 6, y = v * 6;
		const float p = sinf(x + t * 2) + sinf(y * 1.3f - t * 1.5f) + sinf((x + y) * 0.7f + t) + sinf(sqrtf(x * x + y * y) * 1.2f - t * 2);
		return Hsv(p * 0.125f + t * 0.1f, 1.0f, 1.0f);
	}
	case 2:  // Bouncing balls
	{
		static const uint32_t colors[] = { 0xFF3B30, 0x34C759, 0x0A84FF, 0xFFD60A };
		for (int i = 0; i < 4; i++)
		{
			// Triangle waves bounce between the walls
			auto tri = [](float s) { s = s - floorf(s); return s < 0.5f ? s * 2 : 2 - s * 2; };
			const float r = 0.11f;
			const float bx = r + (1 - 2 * r) * tri(t * (0.31f + i * 0.07f) + i * 0.23f);
			const float by = r + (1 - 2 * r) * tri(t * (0.43f - i * 0.05f) + i * 0.41f);
			const float dx = u - bx, dy = v - by;
			if (dx * dx + dy * dy < r * r) return Rgb8(colors[i]);
		}
		return { 10, 12, 40 };
	}
	default:  // Scrolling text
	{
		const char* text = "HELLO!";
		const float px = 1.0f / 10;  // font pixel, in frame units: 10 px of the 115 px frame
		const float textW = 6 * 6 * px;
		const float scroll = 1.0f - fmodf(t * 1.6f, textW + 1.0f);
		const int col = (int)floorf((u - scroll) / px);
		const int row = (int)floorf((v - 0.5f + 3.5f * px) / px);
		if (col >= 0 && row >= 0 && row < 7 && col < 36 && col % 6 < 5 && Glyph(text[col / 6])[row * 5 + col % 6] == '1')
			return Hsv(col / 36.0f + t * 0.3f, 0.8f, 1.0f);
		return { 40, 10, 60 };
	}
	}
}

static void DrawScene(M5Canvas& screen, const Layout& l, int scene, float t)
{
	for (int y = 0; y < l.FrameSize; y++)
		for (int x = 0; x < l.FrameSize; x++)
		{
			const Color c = Scene(scene, (x + 0.5f) / l.FrameSize, (y + 0.5f) / l.FrameSize, t);
			screen.drawPixel(l.FrameX + x, l.FrameY + y, M5Canvas::color565((uint8_t)c.R, (uint8_t)c.G, (uint8_t)c.B));
		}
}

// ---- Device and LED matrix ------------------------------------------------------

static void DrawStickC(Image& img, int x, int y, const M5Canvas& screen)
{
	img.FillRoundRect(x, y, 300, 165, 22, Rgb8(0xE8562A));          // orange case
	img.FillRoundRect(x + 8, y + 8, 258, 149, 10, Rgb8(0x151515));  // front
	img.Blit(screen, x + 17, y + 15);
	img.FillRoundRect(x + 272, y + 50, 20, 65, 8, Rgb8(0x2A2A2A));  // button A
}

// Each LED is a small dark square that glows with its colour
static void DrawMatrix(Image& img, int x0, int y0, int pitch, const Rgb* leds)
{
	const int size = pitch * MATRIX_WIDTH + 12;
	img.FillRoundRect(x0, y0, size, size, 6, Rgb8(0x0B0B0B));
	const float sigma = pitch * 0.32f;
	const int reach = (int)(sigma * 3);

	for (int ly = 0; ly < MATRIX_HEIGHT; ly++)
		for (int lx = 0; lx < MATRIX_WIDTH; lx++)
		{
			const int cx = x0 + 6 + lx * pitch + pitch / 2, cy = y0 + 6 + ly * pitch + pitch / 2;
			for (int j = -2; j <= 2; j++)
				for (int i = -2; i <= 2; i++) img.Set(cx + i, cy + j, { 34, 34, 34 });  // LED package
		}

	for (int ly = 0; ly < MATRIX_HEIGHT; ly++)
		for (int lx = 0; lx < MATRIX_WIDTH; lx++)
		{
			const Rgb led = leds[ly * MATRIX_WIDTH + lx];
			const Color c = { (float)led.R, (float)led.G, (float)led.B };
			const int cx = x0 + 6 + lx * pitch + pitch / 2, cy = y0 + 6 + ly * pitch + pitch / 2;
			for (int j = -reach; j <= reach; j++)
				for (int i = -reach; i <= reach; i++)
					img.Add(cx + i, cy + j, c, 1.0f * expf(-(i * i + j * j) / (2 * sigma * sigma)));
		}
}

// ---- GIF with one global palette (median cut) --------------------------------

static bool SaveGif(const std::string& path, const std::vector<Image>& frames, int delayCs)
{
	// Histogram of 15-bit colours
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

	// Median cut: split the box with most pixels along its widest channel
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

		Box box = boxes[best];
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
	std::vector<uint8_t> indices, previous;
	for (const Image& f : frames)
	{
		indices.resize(f.Px.size());
		for (size_t i = 0; i < f.Px.size(); i++) indices[i] = lut[key(f.Px[i])];

		gif.SetTransparent(previous.empty() ? -1 : UNCHANGED);
		gif.SetKeepPrevious(true);
		std::vector<uint8_t> delta = indices;
		if (!previous.empty())
			for (size_t i = 0; i < delta.size(); i++)
				if (indices[i] == previous[i]) delta[i] = UNCHANGED;
		gif.AddFrame(delta, delayCs);
		previous = indices;
	}
	gif.Close();
	printf("%s: %zu frames, %zu colours\n", path.c_str(), frames.size(), palette.size());
	return true;
}

// ---- Main ----------------------------------------------------------------------------

static const Color BACKGROUND = { 30, 31, 38 };

int main(int argc, char** argv)
{
	const std::string out = argc > 1 ? argv[1] : ".";

	M5Canvas screen;
	screen.createSprite(SCREEN_W, SCREEN_H);
	const Layout layout = ComputeLayout(SCREEN_W, SCREEN_H);
	Rgb leds[NUM_LEDS];

	auto render = [&](int scene, float t) {
		screen.fillScreen(TFT_BLACK);
		DrawScene(screen, layout, scene, t);
		uint16_t* frame = (uint16_t*)screen.getBuffer() + layout.FrameY * screen.width() + layout.FrameX;
		LedImage::Downscale(frame, layout.FrameSize, layout.FrameSize, screen.width(), false, leds, MATRIX_WIDTH, MATRIX_HEIGHT);
		DrawPreview(screen, layout, leds);
	};

	// demo.gif: the device and the matrix side by side
	{
		const int PITCH = 14;
		const int matrixSize = PITCH * MATRIX_WIDTH + 12;
		Image base(16 + 300 + 32 + matrixSize + 16, matrixSize + 32, BACKGROUND);
		std::vector<Image> frames;
		// Smiley, plasma, bouncing balls, scrolling text
		for (int s = 0; s < 4; s++)
			for (int f = 0; f < SCENE_SECONDS[s] * 1000 / FRAME_MS; f++)
			{
				render(s, f * FRAME_MS / 1000.0f);
				Image img = base;
				DrawStickC(img, 16, (img.H - 165) / 2, screen);
				DrawMatrix(img, 16 + 300 + 32, 16, PITCH, leds);
				frames.push_back(img);
			}
		if (!SaveGif(out + "/demo.gif", frames, FRAME_MS / 10)) return 1;
	}

	// pipeline.gif: frame with the 16x16 grid -> one colour per block -> LEDs
	{
		const int S = layout.FrameSize, ZOOM = 2, PANEL = S * ZOOM, GAP = 40;
		const int PITCH = 14, matrixSize = PITCH * MATRIX_WIDTH + 12;
		Image img(16 + PANEL + GAP + PANEL + GAP + matrixSize + 16, matrixSize + 32, BACKGROUND);
		render(0, 0.2f);
		const int y0 = (img.H - PANEL) / 2;

		for (int y = 0; y < PANEL; y++)
			for (int x = 0; x < PANEL; x++)
			{
				// Panel 1: the frame, zoomed, with the block grid on top
				const uint16_t c = screen.readPixel(layout.FrameX + x / ZOOM, layout.FrameY + y / ZOOM);
				Color col = { ((c >> 11) & 0x1F) * 255.0f / 31, ((c >> 5) & 0x3F) * 255.0f / 63, (c & 0x1F) * 255.0f / 31 };
				const bool grid = (x / ZOOM) * MATRIX_WIDTH / S != ((x / ZOOM) + 1) * MATRIX_WIDTH / S && x % ZOOM == ZOOM - 1
					|| (y / ZOOM) * MATRIX_HEIGHT / S != ((y / ZOOM) + 1) * MATRIX_HEIGHT / S && y % ZOOM == ZOOM - 1;
				if (grid) col = { col.R * 0.4f, col.G * 0.4f, col.B * 0.4f };
				img.Set(16 + x, y0 + y, col);

				// Panel 2: one colour per block
				const Rgb led = leds[(y * MATRIX_HEIGHT / PANEL) * MATRIX_WIDTH + x * MATRIX_WIDTH / PANEL];
				img.Set(16 + PANEL + GAP + x, y0 + y, { (float)led.R, (float)led.G, (float)led.B });
			}

		// Arrows
		for (int a = 0; a < 2; a++)
		{
			const int ax = 16 + PANEL + a * (PANEL + GAP) + 10, ay = img.H / 2;
			for (int i = 0; i < 20; i++)
				for (int j = -1; j <= 1; j++) img.Set(ax + i, ay + j, { 200, 200, 200 });
			for (int i = 0; i < 7; i++)
				for (int j = -i; j <= i; j++) img.Set(ax + 26 - i, ay + j, { 200, 200, 200 });
		}

		DrawMatrix(img, 16 + 2 * (PANEL + GAP), 16, PITCH, leds);
		if (!SaveGif(out + "/pipeline.gif", { img }, 0)) return 1;
	}

	return 0;
}
