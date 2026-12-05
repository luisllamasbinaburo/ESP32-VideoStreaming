# ScreenToLedMatrix simulator

Runs the image pipeline of the sketch on a PC and records the images used in the main README.

## Build and run

```
cmake -S tools/simulator -B tools/simulator/build
cmake --build tools/simulator/build --config Release
tools/simulator/build/Release/screen_sim docs/images
```

(On Linux or macOS the executable is `tools/simulator/build/screen_sim`.)

It writes:

| File | Content |
|---|---|
| `demo.gif` | 9 s of an M5StickC Plus and the 16x16 matrix: a smiley, a plasma, bouncing balls and scrolling text |
| `pipeline.gif` | received frame with the 16x16 grid → one colour per block → LEDs |

## How it works

- The frames are drawn by `main.cpp` (on the device they come over WiFi as JPEG). From there it is the sketch code: `LedImage::Downscale` averages them to 16x16, and `DrawPreview` (from `Ui.h`) draws the LED preview on the screen.
- `fake/Arduino.h` and `fake/M5Unified.h` replace the real headers: the screen sprite is an RGB565 buffer in RAM.
- The LED glow and the M5StickC Plus body are plain shapes drawn by `main.cpp`.
- `GifWriter.h` is a small GIF encoder. `main.cpp` builds one 255-colour palette for the whole animation (median cut) and writes the pixels that did not change as transparent, which keeps the GIF small.
