# ESP32-ScreenToLedMatrix

Stream your PC screen, a webcam or a video over WiFi to an M5StickC Plus and a 16×16 WS2812B LED matrix.

<p align="center">
  <img src="docs/images/demo.gif" alt="An M5StickC Plus showing a smiley, a plasma, bouncing balls and scrolling text, and a 16x16 LED matrix showing the same images" width="586">
</p>

<p align="center">
  <img src="https://img.shields.io/badge/platform-ESP32-blue" alt="ESP32">
  <img src="https://img.shields.io/badge/device-M5StickC%20Plus-orange" alt="M5StickC Plus">
  <img src="https://img.shields.io/badge/framework-Arduino-00979D" alt="Arduino">
  <img src="https://img.shields.io/badge/sender-.NET%2010-512BD4" alt=".NET 10">
  <img src="https://img.shields.io/badge/license-MIT-green" alt="MIT license">
</p>

A 16×16 LED matrix is a 256-pixel screen, so why not use it as a second monitor? A small program on the PC grabs a square of your screen (it follows the mouse pointer), your webcam or a video, shrinks it and sends it as JPEG over WiFi. The M5StickC Plus decodes each frame, shows it on its display next to a preview of the LEDs, and lights up the matrix.

It is a silly project, but it shows a few useful tricks: streaming JPEG frames over TCP with flow control, decoding them on the ESP32, and shrinking an image to a few pixels so it still looks good.

## Features

- **Three sources**: the screen around the mouse pointer (or a fixed square), a webcam, or a video file in a loop
- **Low latency**: the ESP32 asks for each frame, so the PC never sends more than it can draw
- **Good-looking LEDs**: area average to 16×16 (anti-aliasing) and gamma correction
- **On-screen preview** of the frame and of the LEDs
- **Mirror mode** for the webcam, and 4 brightness levels
- Uses the protocol of lovyan03's [ESP32_ScreenShotReceiver](https://github.com/lovyan03/ESP32_ScreenShotReceiver), so its ScreenShotSender works too
- **PC simulator** that runs the image code of the sketch and records the images in this README

## Contents

- [How it works](#how-it-works)
- [Hardware](#hardware)
- [Controls](#controls)
- [Getting started](#getting-started)
- [Sender options](#sender-options)
- [Configuration](#configuration)
- [Simulator](#simulator)
- [Project structure](#project-structure)
- [License](#license)

## How it works

```
 PC (sender)                                     M5StickC Plus
 ───────────                                     ─────────────
 grab screen / webcam / video                    "JPG\n"  ◄── request next frame
 crop centre square, shrink to 128×128     ───►  'JPG' + length + JPEG
 encode JPEG (quality 80)                        decode into the screen sprite
                                                 average to 16×16 ──► gamma ──► FastLED
                                                 draw LED preview, push to the display
```

### 1. Request and send

The ESP32 is a TCP server on port 63333. When the sender connects, the ESP32 sends `JPG\n` and the PC answers with one frame: the three letters `JPG`, the length as a 32-bit little-endian number, and the JPEG data.

The ESP32 asks for the next frame as soon as one arrives, before decoding it. So the PC captures and encodes the next frame while the ESP32 draws the current one. And since the PC only sends when asked, frames never pile up in a buffer: what you see is always recent. If a request gets lost, the ESP32 asks again after one second.

WiFi power saving is turned off (`WiFi.setSleep(false)`), because it adds a lot of delay to every frame.

### 2. Decode

M5GFX decodes the JPEG straight into the sprite of the screen, scaled to fit a square (115×115 on the M5StickC Plus). Frames are small: a 128×128 JPEG at quality 80 is a few KB.

### 3. Shrink to 16×16

Each LED gets the **average of the block of pixels it covers**, about 7×7 here. Picking one pixel per LED instead (nearest neighbour) would make thin lines and small text flicker or disappear as they move. With the average, a line that covers a quarter of a block lights its LED at a quarter of the brightness, so motion stays smooth.

<p align="center">
  <img src="docs/images/pipeline.gif" alt="A smiley with a 16x16 grid on top, the same smiley with one colour per block, and the LED matrix" width="808">
  <br>
  <em>Received frame → one colour per block → LEDs</em>
</p>

### 4. Gamma

A WS2812B at 50 % duty cycle does not look half as bright: it looks much brighter. Without correction dark colours look grey and everything seems washed out. Each channel goes through `255 × (value / 255) ^ 2.2` before going to FastLED. The preview on the screen shows the colours before this correction, which is how your eye sees the LEDs.

The LED index comes from the wiring of the panel. Most 16×16 panels are one strip folded in a zig-zag, down the first column and up the next one:

```cpp
index = x * 16 + (x is odd ? 15 - y : y);
```

## Hardware

| Device | Status |
|---|---|
| M5StickC Plus | 🟡 compiles, not tested on hardware yet |
| M5StickC Plus2 | 🟡 compiles, not tested |
| M5StickC | 🟡 compiles, not tested |
| M5Stack Core2 | 🟡 compiles, not tested |
| M5Stack Core (Basic) | 🟡 compiles, not tested |

Plus a WS2812B LED matrix (16×16 by default) and a 5 V power supply. On the M5StickC models G26 is on the HAT header; on the Core boards it is on the side header. Boards with an ESP32-S3 (CoreS3, AtomS3, Cardputer) use GPIO 26 for their memory, so they need another `LED_DATA_PIN`.

<p align="center">
  <img src="docs/images/wiring.svg" alt="Wiring: G26 to DIN, common GND, 5 V supply to the matrix" width="640">
</p>

| M5StickC Plus | LED matrix | 5 V supply |
|---|---|---|
| G26 | DIN | |
| GND | GND | GND |
| | 5V | +5 V |

> [!WARNING]
> 256 LEDs at full white draw about 15 A. The brightness levels go from 8 to 64 out of 255, but power the matrix from its own 5 V supply and connect the grounds together.

The PC needs Windows (for the screen capture) and the [.NET 10 SDK](https://dotnet.microsoft.com/download). The PC and the ESP32 must be on the same network.

## Controls

| Input | Action |
|---|---|
| Button A | LED brightness: 8, 16, 32, 64 (out of 255) |
| Button B | Mirror the image left-right (useful with a webcam) |

While no frames arrive, the screen shows the IP address of the ESP32 and the matrix shows a rainbow comet going round.

## Getting started

### 1. ESP32 (Arduino IDE)

1. Install the **ESP32 core**. In *File → Preferences → Additional boards manager URLs* add:

   ```
   https://espressif.github.io/arduino-esp32/package_esp32_index.json
   ```

   Then install **esp32** by Espressif Systems from *Tools → Board → Boards Manager*. Built with version **4.0.0**.

2. Install the libraries from *Tools → Manage Libraries*:
   - **M5Unified** by M5Stack, 0.3.1 or newer
   - **M5GFX** by M5Stack, 0.3.1 or newer (installed together with M5Unified)
   - **FastLED**, 3.10.10 or newer (3.5.0 does not compile with ESP32 core 4.x)

3. In the `ScreenToLedMatrix` folder, copy `secrets.example.h` to `secrets.h` and write your WiFi name and password in it. `secrets.h` is in `.gitignore`.

4. Select *Tools → Board → esp32 → M5StickCPlus* (or M5StickCPlus2, M5StickC, M5Core2, M5Core) and the port.

5. Open `ScreenToLedMatrix/ScreenToLedMatrix.ino` and upload. The screen shows the IP address of the ESP32.

With `arduino-cli`:

```
arduino-cli lib install M5Unified M5GFX FastLED
arduino-cli compile -b esp32:esp32:m5stack_stickc_plus ScreenToLedMatrix
arduino-cli upload -b esp32:esp32:m5stack_stickc_plus -p COM3 ScreenToLedMatrix
```

### 2. PC (sender)

From the repository folder, with the IP address shown on the ESP32:

```
dotnet run --project sender/ScreenToLedMatrix.Sender -c Release -- --host 192.168.1.50
```

Move the mouse: the matrix shows the 400×400 square around the pointer. Press Ctrl+C to stop.

## Sender options

```
sender --host <ESP32 IP> [source] [options]
```

| Option | Default | Meaning |
|---|---|---|
| `--host <ip>` | (required) | IP address of the ESP32 |
| `--webcam [index]` | | Use a webcam (0 if no index is given) |
| `--video <file>` | | Play a video file in a loop, in real time |
| `--region <x,y,size>` | | A fixed square of the screen instead of following the mouse |
| `--capture-size <px>` | 400 | Side of the square around the mouse pointer |
| `--size <px>` | 128 | Side of the JPEG sent to the ESP32 |
| `--quality <1-100>` | 80 | JPEG quality |
| `--max-fps <n>` | 30 | Frame rate limit |
| `--port <n>` | 63333 | TCP port of the ESP32 |

Examples:

```
dotnet run --project sender/ScreenToLedMatrix.Sender -c Release -- --host 192.168.1.50 --webcam
dotnet run --project sender/ScreenToLedMatrix.Sender -c Release -- --host 192.168.1.50 --video clip.mp4
dotnet run --project sender/ScreenToLedMatrix.Sender -c Release -- --host 192.168.1.50 --region 100,100,600
```

Webcam and video frames are cropped to their centre square.

## Configuration

Everything is in [`ScreenToLedMatrix/config.h`](ScreenToLedMatrix/config.h):

| Constant | Default | Meaning |
|---|---|---|
| `LED_DATA_PIN` | 26 | Data pin of the matrix |
| `MATRIX_WIDTH` / `MATRIX_HEIGHT` | 16 / 16 | Size of the matrix |
| `MATRIX_COLUMN_MAJOR` | `true` | The strip runs along columns (`false`: along rows) |
| `MATRIX_SERPENTINE` | `true` | Every other column (or row) runs backwards |
| `BRIGHTNESS_LEVELS` | 8, 16, 32, 64 | Brightness levels of button A |
| `LED_GAMMA` | 2.2 | Gamma correction |
| `TCP_PORT` | 63333 | Port the ESP32 listens on |
| `MAX_JPEG_SIZE` | 32 KB | Biggest frame accepted |
| `FRAME_TIMEOUT_MS` | 1000 | Ask for a frame again after this long without data |
| `IDLE_AFTER_MS` | 3000 | Go back to the waiting animation after this long without frames |

If your image appears mirrored, rotated or scrambled on the matrix, change `MATRIX_COLUMN_MAJOR` and `MATRIX_SERPENTINE`.

## Simulator

[`tools/simulator`](tools/simulator) compiles the image code of the sketch (`LedImage.cpp` and `Ui.h`) on a PC, against a small fake of M5Unified, and records the images of this README.

```
cmake -S tools/simulator -B tools/simulator/build
cmake --build tools/simulator/build --config Release
tools/simulator/build/Release/screen_sim docs/images
```

## Project structure

```
ScreenToLedMatrix/              Arduino sketch
├── ScreenToLedMatrix.ino       setup() and loop(): WiFi, buttons, decode, LEDs
├── config.h                    tunable constants
├── secrets.example.h           copy to secrets.h with your WiFi credentials
├── FrameReceiver.h             TCP server and frame protocol
├── LedImage.h/.cpp             16x16 average, gamma, LED index, idle animation
└── Ui.h                        screen layout and LED preview
sender/ScreenToLedMatrix.Sender .NET 10 console app: capture, crop, JPEG, TCP
tools/simulator/                PC simulator that records docs/images
```

## License

[MIT](LICENSE).

Made by [Luis Llamas](https://www.luisllamas.es). Based on [ESP32_ScreenShotReceiver](https://github.com/lovyan03/ESP32_ScreenShotReceiver) by [lovyan03](https://github.com/lovyan03), author of LovyanGFX (the graphics core of M5GFX), whose idea and protocol this project follows.

More about LED matrices on the blog: [WS2812B LED matrix with Arduino](https://www.luisllamas.es/en/ws2812b-led-matrix-arduino/). For drawing on the matrix with sprites, see [DEMO-ESP32-TFT-Sprite-to-WS2812B-matrix](https://github.com/luisllamasbinaburo/DEMO-ESP32-TFT-Sprite-to-WS2812B-matrix).
