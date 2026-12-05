# ESP32-VideoStreaming

Stream your PC screen, a webcam or a video over WiFi to the display of an M5StickC Plus.

<p align="center">
  <img src="docs/images/demo.gif" alt="A PC desktop with the mouse moving over a few windows, and an M5StickC Plus showing the area around the pointer" width="710">
</p>

<p align="center">
  <img src="https://img.shields.io/badge/platform-ESP32-blue" alt="ESP32">
  <img src="https://img.shields.io/badge/device-M5StickC%20Plus-orange" alt="M5StickC Plus">
  <img src="https://img.shields.io/badge/framework-Arduino-00979D" alt="Arduino">
  <img src="https://img.shields.io/badge/sender-.NET%2010-512BD4" alt=".NET 10">
  <img src="https://img.shields.io/badge/license-MIT-green" alt="MIT license">
</p>

A small program on the PC grabs the part of your screen around the mouse pointer (or your webcam, or a video), shrinks it to the size of the ESP32 display and sends it as JPEG over WiFi. The ESP32 decodes each frame and shows it. Move the mouse and the little screen follows it.

It is MJPEG in its simplest form: a stream of independent JPEG images. No video codec, no buffering, and it runs on a stock ESP32 without PSRAM.

## Features

- **Three sources**: the screen around the mouse pointer (or a fixed area), a webcam, or a video file in a loop
- **Fits any screen**: the ESP32 tells the PC its screen size, and the PC crops and scales each frame to it
- **Low latency**: the ESP32 asks for each frame, so the PC never sends more than it can draw
- **Frame rate on screen**, measured on the ESP32
- **Mirror mode** for the webcam
- Uses the frame protocol of lovyan03's [ESP32_ScreenShotReceiver](https://github.com/lovyan03/ESP32_ScreenShotReceiver)

## Contents

- [How it works](#how-it-works)
- [Hardware](#hardware)
- [Controls](#controls)
- [Getting started](#getting-started)
- [Sender options](#sender-options)
- [Configuration](#configuration)
- [Demo GIF](#demo-gif)
- [Project structure](#project-structure)
- [License](#license)

## How it works

```
 PC (sender)                                        ESP32
 ───────────                                        ─────
                                            ◄────   "SIZE 240x135\n"   once, after connecting
                                            ◄────   "JPG\n"            request a frame
 grab screen / webcam / video
 crop to the screen shape, shrink (area average)
 encode JPEG (quality 80)
 'J' 'P' 'G' + uint32 length + JPEG data    ────►   decode into a sprite, push to the display
                                            ◄────   "JPG\n"            (sent before decoding)
```

### 1. Request and send

The ESP32 is a TCP server on port 63333. When the sender connects, the ESP32 tells it the size of its screen and asks for the first frame. The PC answers each `JPG\n` with one frame: the three letters `JPG`, the length as a 32-bit little-endian number, and the JPEG data.

The ESP32 asks for the next frame as soon as one arrives, before decoding it. So the PC captures and encodes the next frame while the ESP32 draws the current one. And since the PC only sends when asked, frames never pile up in a buffer: what you see is always recent. If a request gets lost, the ESP32 asks again after one second.

WiFi power saving is turned off (`WiFi.setSleep(false)`), because it adds a lot of delay to every frame.

### 2. Capture and shrink

By default the sender captures a rectangle 480 pixels wide around the mouse pointer, with the same shape as the ESP32 screen, so nothing is cut off. Webcam and video frames are cropped to that shape, centred.

The frame is shrunk with `INTER_AREA`, which averages all the pixels that fall in each output pixel. A simpler resize picks one pixel and skips the rest, so text and thin lines break up and shimmer when they move.

### 3. Decode and draw

M5GFX decodes the JPEG into a sprite the size of the screen, and the sprite is pushed to the display in one go, so there is no tearing. Frames are small: a 240×135 JPEG at quality 80 is a few KB.

The frame rate depends on your WiFi and on what is on the screen (a busy image makes a bigger JPEG). The ESP32 shows it in the top left corner, with the average size of the frames.

## Hardware

| Device | Status |
|---|---|
| M5StickC Plus | 🟡 compiles, not tested on hardware yet |
| M5StickC Plus2 | 🟡 compiles, not tested |
| M5StickC | 🟡 compiles, not tested |
| M5Stack Core2 | 🟡 compiles, not tested |
| M5Stack Core (Basic) | 🟡 compiles, not tested |
| M5Stack CoreS3 | 🟡 compiles, not tested |

No extra hardware is needed. The PC needs Windows (for the screen capture) and the [.NET 10 SDK](https://dotnet.microsoft.com/download). The PC and the ESP32 must be on the same network.

## Controls

| Input | Action |
|---|---|
| Button A | Show / hide the frame rate |

While no frames arrive, the screen shows the IP address of the ESP32.

## Getting started

### 1. ESP32 (Arduino IDE)

1. Install the **ESP32 core**. In *File → Preferences → Additional boards manager URLs* add:

   ```
   https://espressif.github.io/arduino-esp32/package_esp32_index.json
   ```

   Then install **esp32** by Espressif Systems from *Tools → Board → Boards Manager*. Built with version **4.0.0**.

2. Install **M5Unified** by M5Stack (0.3.1 or newer) from *Tools → Manage Libraries*. It installs **M5GFX** (0.3.1 or newer) too.

3. In the `VideoStreaming` folder, copy `secrets.example.h` to `secrets.h` and write your WiFi name and password in it. `secrets.h` is in `.gitignore`.

4. Select your board in *Tools → Board → esp32*: **M5StickCPlus** (or M5StickCPlus2, M5StickC, M5Core2, M5Core, M5CoreS3) and the port.

5. Open `VideoStreaming/VideoStreaming.ino` and upload. The screen shows the IP address of the ESP32.

With `arduino-cli`:

```
arduino-cli lib install M5Unified M5GFX
arduino-cli compile -b esp32:esp32:m5stack_stickc_plus VideoStreaming
arduino-cli upload -b esp32:esp32:m5stack_stickc_plus -p COM3 VideoStreaming
```

### 2. PC (sender)

From the repository folder, with the IP address shown on the ESP32:

```
dotnet run --project sender/VideoStreaming.Sender -c Release -- --host 192.168.1.50
```

Move the mouse: the ESP32 shows the area around the pointer. Press Ctrl+C to stop.

## Sender options

```
sender --host <ESP32 IP> [source] [options]
```

| Option | Default | Meaning |
|---|---|---|
| `--host <ip>` | (required) | IP address of the ESP32 |
| `--webcam [index]` | | Use a webcam (0 if no index is given) |
| `--video <file>` | | Play a video file in a loop, in real time |
| `--region <x,y,w,h>` | | A fixed part of the screen instead of following the mouse |
| `--capture-width <px>` | 480 | Width of the area around the mouse pointer |
| `--mirror` | | Flip the image left-right (handy with a webcam) |
| `--quality <1-100>` | 80 | JPEG quality |
| `--max-fps <n>` | 30 | Frame rate limit |
| `--size <w>x<h>` | screen size | Frame size, if you want something else than what the ESP32 reports |
| `--port <n>` | 63333 | TCP port of the ESP32 |

Examples:

```
dotnet run --project sender/VideoStreaming.Sender -c Release -- --host 192.168.1.50 --webcam --mirror
dotnet run --project sender/VideoStreaming.Sender -c Release -- --host 192.168.1.50 --video clip.mp4
dotnet run --project sender/VideoStreaming.Sender -c Release -- --host 192.168.1.50 --region 0,0,1920,1080
```

A smaller `--capture-width` zooms in (good for text), a bigger one zooms out. While the Windows session is locked the screen cannot be captured, and the sender sends black frames.

## Configuration

Everything is in [`VideoStreaming/config.h`](VideoStreaming/config.h):

| Constant | Default | Meaning |
|---|---|---|
| `TCP_PORT` | 63333 | Port the ESP32 listens on |
| `MAX_JPEG_SIZE` | 64 KB | Biggest frame accepted |
| `FRAME_TIMEOUT_MS` | 1000 | Ask for a frame again after this long without data |
| `IDLE_AFTER_MS` | 3000 | Show the waiting screen after this long without frames |
| `PREFER_LANDSCAPE` | `true` | Rotate portrait screens (M5StickC) to landscape |
| `SHOW_STATS_AT_START` | `true` | Show the frame rate from the start |

## Demo GIF

The animation at the top is drawn by [`tools/demo-gif`](tools/demo-gif), a small C++ program. It is an illustration, not a recording.

```
cmake -S tools/demo-gif -B tools/demo-gif/build
cmake --build tools/demo-gif/build --config Release
tools/demo-gif/build/Release/demo_gif docs/images
```

## Project structure

```
VideoStreaming/              Arduino sketch
├── VideoStreaming.ino       setup() and loop(): WiFi, decode, display, frame rate
├── config.h                 tunable constants
├── secrets.example.h        copy to secrets.h with your WiFi credentials
└── FrameReceiver.h          TCP server and frame protocol
sender/VideoStreaming.Sender .NET 10 console app: capture, crop, resize, JPEG, TCP
tools/demo-gif/              draws docs/images/demo.gif
```

## Related

- [DEMO-ESP32-TFT-Sprite-to-WS2812B-matrix](https://github.com/luisllamasbinaburo/DEMO-ESP32-TFT-Sprite-to-WS2812B-matrix): its `07_Streaming` example uses this sender to show your screen on a 16×16 LED matrix.
- [DEMO-ESP32-camera-MJPEG-with-OpenCV](https://github.com/luisllamasbinaburo/DEMO-ESP32-camera-MJPEG-with-OpenCV): the other way round, from an ESP32 camera to OpenCV on the PC.

## License

[MIT](LICENSE).

Made by [Luis Llamas](https://www.luisllamas.es). Based on [ESP32_ScreenShotReceiver](https://github.com/lovyan03/ESP32_ScreenShotReceiver) by [lovyan03](https://github.com/lovyan03), author of LovyanGFX (the graphics core of M5GFX), whose idea and frame protocol this project follows.
