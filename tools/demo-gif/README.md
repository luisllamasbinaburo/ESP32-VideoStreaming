# Demo GIF

Draws `docs/images/demo.gif`, the animation at the top of the main README: a PC desktop with the mouse moving around, and an M5StickC Plus showing the part of the screen around the pointer, as the sender does with its default options.

It is an illustration. Everything is drawn procedurally (no frames are captured, encoded or sent), and the output is the same on every run.

## Build and run

```
cmake -S tools/demo-gif -B tools/demo-gif/build
cmake --build tools/demo-gif/build --config Release
tools/demo-gif/build/Release/demo_gif docs/images
```

(On Linux or macOS the executable is `tools/demo-gif/build/demo_gif`.)

## How it works

- The desktop is a function of position and time: wallpaper, four windows (a plasma "video", bouncing balls, text and a smiley) and the pointer.
- The M5StickC Plus screen samples the same function inside the capture area, with 2x2 samples per pixel, like the area-average resize of the sender.
- `GifWriter.h` is a small GIF encoder. `main.cpp` builds one 255-colour palette for the whole animation (median cut) and writes the pixels that did not change as transparent, which keeps the GIF small.
