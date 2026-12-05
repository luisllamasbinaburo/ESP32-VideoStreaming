using System.Diagnostics;
using System.Drawing;
using System.Drawing.Imaging;
using System.Runtime.InteropServices;
using OpenCvSharp;

namespace VideoStreaming.Sender;

/// <summary>Something that gives one image (BGR) every time it is asked.</summary>
public interface IFrameSource : IDisposable
{
    string Description { get; }

    /// <param name="aspect">width / height of the ESP32 screen. Sources that can
    /// choose their shape use it; the others are cropped later by the encoder.</param>
    Mat Grab(double aspect);
}

/// <summary>
/// A rectangle of the screen. By default it follows the mouse pointer, so you
/// can "point" the ESP32 at anything on your desktop.
/// </summary>
public sealed class ScreenSource : IFrameSource
{
    private readonly Rectangle? _fixedRegion;
    private readonly int _captureWidth;
    private Bitmap? _bitmap;
    private Graphics? _graphics;
    private bool _warned;

    public ScreenSource(int captureWidth, Rectangle? fixedRegion)
    {
        _captureWidth = captureWidth;
        _fixedRegion = fixedRegion;
    }

    public string Description => _fixedRegion is { } r
        ? $"screen region {r.X},{r.Y} {r.Width}x{r.Height}"
        : $"screen, {_captureWidth} px wide around the mouse pointer";

    public Mat Grab(double aspect)
    {
        var region = _fixedRegion ?? AroundCursor(aspect);
        if (_bitmap is null || _bitmap.Width != region.Width || _bitmap.Height != region.Height)
        {
            _graphics?.Dispose();
            _bitmap?.Dispose();
            _bitmap = new Bitmap(region.Width, region.Height, PixelFormat.Format24bppRgb);
            _graphics = Graphics.FromImage(_bitmap);
        }
        try
        {
            _graphics!.CopyFromScreen(region.Location, System.Drawing.Point.Empty, region.Size);
            _warned = false;
        }
        catch (System.ComponentModel.Win32Exception ex)
        {
            // Windows refuses screen captures while the session is locked or on the
            // secure desktop (UAC prompts). Send black frames until it is back.
            if (!_warned) Console.WriteLine($"{Environment.NewLine}Cannot capture the screen ({ex.Message}). Is the session locked?");
            _warned = true;
            _graphics!.Clear(Color.Black);
        }
        return BitmapToMat(_bitmap);
    }

    // Same shape as the ESP32 screen, so nothing has to be cropped
    private Rectangle AroundCursor(double aspect)
    {
        var desktop = SystemInformation.VirtualScreen;
        var w = Math.Min(_captureWidth, desktop.Width);
        var h = Math.Min((int)Math.Round(w / aspect), desktop.Height);
        var cursor = Cursor.Position;
        var x = Math.Clamp(cursor.X - w / 2, desktop.Left, desktop.Right - w);
        var y = Math.Clamp(cursor.Y - h / 2, desktop.Top, desktop.Bottom - h);
        return new Rectangle(x, y, w, h);
    }

    private static Mat BitmapToMat(Bitmap bitmap)
    {
        var data = bitmap.LockBits(new Rectangle(0, 0, bitmap.Width, bitmap.Height), ImageLockMode.ReadOnly, PixelFormat.Format24bppRgb);
        try
        {
            // Copy row by row: the bitmap stride may have padding
            var mat = new Mat(bitmap.Height, bitmap.Width, MatType.CV_8UC3);
            var rowBytes = bitmap.Width * 3;
            var row = new byte[rowBytes];
            for (var y = 0; y < bitmap.Height; y++)
            {
                Marshal.Copy(data.Scan0 + y * data.Stride, row, 0, rowBytes);
                Marshal.Copy(row, 0, mat.Ptr(y), rowBytes);
            }
            return mat;
        }
        finally
        {
            bitmap.UnlockBits(data);
        }
    }

    public void Dispose()
    {
        _graphics?.Dispose();
        _bitmap?.Dispose();
    }
}

/// <summary>A webcam.</summary>
public sealed class WebcamSource : IFrameSource
{
    private readonly VideoCapture _capture;
    private readonly int _index;

    public WebcamSource(int index)
    {
        _index = index;
        _capture = new VideoCapture(index);
        if (!_capture.IsOpened()) throw new InvalidOperationException($"Could not open camera {index}");
        _capture.Set(VideoCaptureProperties.BufferSize, 1);  // always the latest frame, not an old one
    }

    public string Description => $"webcam {_index}";

    public Mat Grab(double aspect)
    {
        var frame = new Mat();
        if (!_capture.Read(frame) || frame.Empty()) throw new InvalidOperationException("The camera did not return a frame");
        return frame;
    }

    public void Dispose() => _capture.Dispose();
}

/// <summary>
/// A video file, played in real time and in a loop. If the ESP32 is slower than
/// the video, frames are skipped instead of playing it in slow motion.
/// </summary>
public sealed class VideoSource : IFrameSource
{
    private readonly VideoCapture _capture;
    private readonly string _path;
    private readonly double _fps;
    private readonly Stopwatch _clock = Stopwatch.StartNew();
    private readonly Mat _frame = new();
    private long _frameNumber = -1;

    public VideoSource(string path)
    {
        _path = path;
        _capture = new VideoCapture(path);
        if (!_capture.IsOpened()) throw new InvalidOperationException($"Could not open {path}");
        _fps = _capture.Fps > 0 ? _capture.Fps : 25;
    }

    public string Description => $"video {Path.GetFileName(_path)} ({_fps:0.#} fps)";

    public Mat Grab(double aspect)
    {
        var wanted = (long)(_clock.Elapsed.TotalSeconds * _fps);
        while (_frameNumber < wanted)
        {
            if (!_capture.Read(_frame) || _frame.Empty())
            {
                if (_frameNumber < 0) throw new InvalidOperationException($"Could not read frames from {_path}");

                // End of the video: start again
                _capture.Set(VideoCaptureProperties.PosFrames, 0);
                _clock.Restart();
                _frameNumber = -1;
                wanted = 0;
                continue;
            }
            _frameNumber++;
        }
        return _frame.Clone();
    }

    public void Dispose()
    {
        _frame.Dispose();
        _capture.Dispose();
    }
}
