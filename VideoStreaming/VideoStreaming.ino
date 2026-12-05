/***************************************************
Copyright (c) 2020-2026 Luis Llamas
(www.luisllamas.es)

Based on ESP32_ScreenShotReceiver, Copyright (c) 2019 lovyan03
https://github.com/lovyan03/ESP32_ScreenShotReceiver

Licensed under the MIT License. See the LICENSE file for details.
****************************************************/

// Streams your PC screen (or a webcam, or a video) over WiFi to the display
// of an M5StickC Plus, as a sequence of JPEG frames.
//
// Button A: show / hide the frame rate

#include <M5Unified.h>
#include <WiFi.h>

#if __has_include("secrets.h")
#include "secrets.h"
#else
#error "Copy secrets.example.h to secrets.h and write your WiFi credentials in it"
#endif

#include "config.h"
#include "FrameReceiver.h"

M5Canvas screen(&M5.Display);
FrameReceiver receiver;

bool showStats = SHOW_STATS_AT_START;
unsigned long lastFrameAt = 0;

// Frame rate, measured over one-second windows
unsigned long statsWindowStart = 0;
int statsFrames = 0;
size_t statsBytes = 0;
char statsText[32] = "";

void DrawMessage(const char* title, const String& line1, const String& line2)
{
	const int cx = screen.width() / 2, cy = screen.height() / 2;
	screen.fillScreen(TFT_BLACK);
	screen.setTextDatum(textdatum_t::middle_center);

	screen.setFont(&fonts::Font2);
	screen.setTextColor(TFT_ORANGE);
	screen.drawString(title, cx, cy - 28);

	screen.setFont(&fonts::Font4);
	screen.setTextColor(TFT_WHITE);
	screen.drawString(line1, cx, cy);

	screen.setFont(&fonts::Font2);
	screen.setTextColor(TFT_DARKGREY);
	screen.drawString(line2, cx, cy + 26);

	screen.pushSprite(0, 0);
}

void ConnectWifi()
{
	WiFi.mode(WIFI_STA);
	WiFi.setSleep(false);  // power saving adds a lot of latency to every frame
	WiFi.begin(WIFI_SSID, WIFI_PASSWORD);
	Serial.printf("Connecting to %s\n", WIFI_SSID);
	DrawMessage("Connecting to WiFi", WIFI_SSID, "");

	unsigned long start = millis();
	while (WiFi.status() != WL_CONNECTED)
	{
		if (millis() - start > WIFI_TIMEOUT_MS)
		{
			// Keep trying: the router may still be booting
			DrawMessage("No WiFi, retrying", WIFI_SSID, "check secrets.h");
			start = millis();
			WiFi.disconnect();
			WiFi.begin(WIFI_SSID, WIFI_PASSWORD);
		}
		delay(50);
	}

	Serial.printf("Connected. Run the sender with: --host %s\n", WiFi.localIP().toString().c_str());
}

void UpdateStats(unsigned long now, size_t frameBytes)
{
	statsFrames++;
	statsBytes += frameBytes;
	if (now - statsWindowStart >= 1000)
	{
		snprintf(statsText, sizeof(statsText), "%d fps  %.1f KB", statsFrames, statsBytes / 1024.0f / statsFrames);
		Serial.println(statsText);
		statsFrames = 0;
		statsBytes = 0;
		statsWindowStart = now;
	}
}

void DrawFrame()
{
	const unsigned long now = millis();

	// Ask for the next frame now, so the PC grabs and encodes it while we draw this one
	receiver.RequestNext(now);

	// The PC already sends frames of the screen size. If not (another sender),
	// they are scaled to fit and centred.
	screen.fillScreen(TFT_BLACK);
	if (!screen.drawJpg(receiver.Data(), receiver.Size(), 0, 0, screen.width(), screen.height(), 0, 0, 0.0f, 0.0f, datum_t::middle_center))
	{
		Serial.println("Could not decode the JPEG");
		return;
	}

	UpdateStats(now, receiver.Size());
	if (showStats && statsText[0])
	{
		screen.setFont(&fonts::Font0);
		screen.setTextDatum(textdatum_t::top_left);
		screen.setTextColor(TFT_WHITE, TFT_BLACK);
		screen.drawString(statsText, 2, 2);
	}

	// Drawn off-screen and pushed in one go: no tearing
	screen.pushSprite(0, 0);
	lastFrameAt = now;
}

void setup()
{
	auto cfg = M5.config();
	M5.begin(cfg);
	Serial.begin(115200);

	const bool portrait = M5.Display.width() < M5.Display.height();
	if (PREFER_LANDSCAPE == portrait)
		M5.Display.setRotation((M5.Display.getRotation() + 1) % 4);

	screen.setColorDepth(16);
	screen.setPsram(true);  // a full screen sprite on Core2 / CoreS3 does not fit in internal RAM
	screen.createSprite(M5.Display.width(), M5.Display.height());

	ConnectWifi();
	receiver.Begin(TCP_PORT, screen.width(), screen.height());
}

void loop()
{
	M5.update();
	if (M5.BtnA.wasPressed()) showStats = !showStats;

	if (WiFi.status() != WL_CONNECTED) ConnectWifi();

	const unsigned long now = millis();
	if (receiver.Poll(now))
	{
		DrawFrame();
	}
	else if (lastFrameAt == 0 || now - lastFrameAt > IDLE_AFTER_MS)
	{
		// Waiting screen, redrawn twice a second (the connection state may change)
		static unsigned long lastMessageAt = 0;
		if (lastFrameAt != 0 || lastMessageAt == 0 || now - lastMessageAt >= 500)
		{
			lastMessageAt = now;
			lastFrameAt = 0;
			DrawMessage(receiver.HasClient() ? "Connected, waiting for video" : "Run the sender on your PC",
			            WiFi.localIP().toString(), "port " + String(TCP_PORT));
		}
	}
}
