/***************************************************
Copyright (c) 2020-2026 Luis Llamas
(www.luisllamas.es)

Based on ESP32_ScreenShotReceiver, Copyright (c) 2019 lovyan03
https://github.com/lovyan03/ESP32_ScreenShotReceiver

Licensed under the MIT License. See the LICENSE file for details.
****************************************************/

// Streams your PC screen (or a webcam, or a video) over WiFi to an M5StickC Plus,
// and shows it on its display and on a 16x16 WS2812B LED matrix.
//
// Button A: LED brightness   Button B: mirror the image

#include <M5Unified.h>
#include <WiFi.h>
#include <FastLED.h>

#if __has_include("secrets.h")
#include "secrets.h"
#else
#error "Copy secrets.example.h to secrets.h and write your WiFi credentials in it"
#endif

#include "config.h"
#include "LedImage.h"
#include "FrameReceiver.h"
#include "Ui.h"

CRGB leds[NUM_LEDS];
Rgb ledImage[NUM_LEDS];  // what the matrix shows, before gamma correction

M5Canvas screen(&M5.Display);
FrameReceiver receiver;
Layout layout;

int brightnessLevel = DEFAULT_BRIGHTNESS_LEVEL;
bool mirror = false;

unsigned long lastFrameAt = 0;
unsigned long fpsWindowStart = 0;
int fpsFrames = 0;

void ShowLeds()
{
	for (int y = 0; y < MATRIX_HEIGHT; y++)
		for (int x = 0; x < MATRIX_WIDTH; x++)
		{
			const Rgb c = LedImage::Gamma(ledImage[y * MATRIX_WIDTH + x]);
			leds[LedImage::Index(x, y)] = CRGB(c.R, c.G, c.B);
		}
	FastLED.show();
}

// Waiting screen: a few lines of text where the frame goes, the idle animation on the preview
void DrawMessage(const char* title, const String& line1, const String& line2)
{
	screen.fillScreen(TFT_BLACK);
	screen.setTextDatum(textdatum_t::middle_center);
	const int cx = layout.FrameX + layout.FrameSize / 2;
	const int cy = screen.height() / 2;

	screen.setFont(&fonts::Font2);
	screen.setTextColor(TFT_ORANGE);
	screen.drawString(title, cx, cy - 22);
	screen.setTextColor(TFT_WHITE);
	screen.drawString(line1, cx, cy);
	screen.setTextColor(TFT_DARKGREY);
	screen.drawString(line2, cx, cy + 22);

	DrawPreview(screen, layout, ledImage);
	screen.pushSprite(0, 0);
}

void ShowIdle(const char* title, const String& line1, const String& line2)
{
	LedImage::RenderIdle(ledImage, MATRIX_WIDTH, MATRIX_HEIGHT, millis());
	ShowLeds();
	DrawMessage(title, line1, line2);
}

void ConnectWifi()
{
	WiFi.mode(WIFI_STA);
	WiFi.setSleep(false);  // power saving adds a lot of latency to every frame
	WiFi.begin(WIFI_SSID, WIFI_PASSWORD);
	Serial.printf("Connecting to %s\n", WIFI_SSID);

	unsigned long start = millis();
	bool failed = false;
	while (WiFi.status() != WL_CONNECTED)
	{
		if (millis() - start > WIFI_TIMEOUT_MS)
		{
			// Keep trying: the router may still be booting
			failed = true;
			start = millis();
			WiFi.disconnect();
			WiFi.begin(WIFI_SSID, WIFI_PASSWORD);
		}
		ShowIdle(failed ? "No WiFi" : "Connecting", WIFI_SSID, failed ? "check secrets.h" : "");
		delay(20);
	}

	Serial.printf("Connected. Run the sender with: --host %s\n", WiFi.localIP().toString().c_str());
}

void HandleButtons()
{
	if (M5.BtnA.wasPressed())
	{
		brightnessLevel = (brightnessLevel + 1) % (int)(sizeof(BRIGHTNESS_LEVELS) / sizeof(BRIGHTNESS_LEVELS[0]));
		FastLED.setBrightness(BRIGHTNESS_LEVELS[brightnessLevel]);
		ShowLeds();
	}
	if (M5.BtnB.wasPressed()) mirror = !mirror;
}

void DrawFrame()
{
	const unsigned long now = millis();

	// Ask for the next frame now, so the PC grabs and encodes it while we draw this one
	receiver.RequestNext(now);

	// Decode straight into the screen sprite, scaled to fit the square
	screen.fillRect(layout.FrameX, layout.FrameY, layout.FrameSize, layout.FrameSize, TFT_BLACK);
	if (!screen.drawJpg(receiver.Data(), receiver.Size(), layout.FrameX, layout.FrameY, layout.FrameSize, layout.FrameSize, 0, 0, 0.0f, 0.0f, datum_t::middle_center))
	{
		Serial.println("Could not decode the JPEG");
		return;
	}

	uint16_t* frame = (uint16_t*)screen.getBuffer() + layout.FrameY * screen.width() + layout.FrameX;
	if (mirror) LedImage::MirrorX(frame, layout.FrameSize, layout.FrameSize, screen.width());

	// The same pixels, averaged down to one per LED. M5GFX stores them byte-swapped.
	LedImage::Downscale(frame, layout.FrameSize, layout.FrameSize, screen.width(), true, ledImage, MATRIX_WIDTH, MATRIX_HEIGHT);
	ShowLeds();

	DrawPreview(screen, layout, ledImage);
	screen.pushSprite(0, 0);

	lastFrameAt = now;
	fpsFrames++;
	if (now - fpsWindowStart >= 1000)
	{
		Serial.printf("%d fps\n", fpsFrames);
		fpsFrames = 0;
		fpsWindowStart = now;
	}
}

void setup()
{
	auto cfg = M5.config();
	M5.begin(cfg);
	Serial.begin(115200);

	// Landscape, so the frame and the LED preview fit side by side
	if (M5.Display.width() < M5.Display.height())
		M5.Display.setRotation((M5.Display.getRotation() + 1) % 4);

	screen.setColorDepth(16);
	screen.setPsram(true);  // a full screen sprite on Core2 / CoreS3 does not fit in internal RAM
	screen.createSprite(M5.Display.width(), M5.Display.height());
	layout = ComputeLayout(screen.width(), screen.height());

	FastLED.addLeds<WS2812B, LED_DATA_PIN, GRB>(leds, NUM_LEDS);
	FastLED.setBrightness(BRIGHTNESS_LEVELS[brightnessLevel]);
	LedImage::SetGamma(LED_GAMMA);

	ConnectWifi();
	receiver.Begin(TCP_PORT);
}

void loop()
{
	M5.update();
	HandleButtons();

	if (WiFi.status() != WL_CONNECTED) ConnectWifi();

	const unsigned long now = millis();
	if (receiver.Poll(now))
	{
		DrawFrame();
	}
	else if (lastFrameAt == 0 || now - lastFrameAt > IDLE_AFTER_MS)
	{
		static unsigned long lastIdleAt = 0;
		if (now - lastIdleAt >= 30)
		{
			lastIdleAt = now;
			ShowIdle(receiver.HasClient() ? "Connected" : "Waiting", WiFi.localIP().toString(), "port " + String(TCP_PORT));
		}
	}
}
