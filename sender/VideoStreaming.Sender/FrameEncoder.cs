using OpenCvSharp;

namespace VideoStreaming.Sender;

/// <summary>
/// Crops a frame to the shape of the ESP32 screen (centred), shrinks it to the
/// screen size and encodes it as JPEG.
/// </summary>
public sealed class FrameEncoder(int quality, bool mirror)
{
    private readonly ImageEncodingParam[] _jpegParams = [new(ImwriteFlags.JpegQuality, quality)];

    public byte[] Encode(Mat frame, int width, int height)
    {
        // Largest centred rectangle with the aspect of the screen
        var cropW = frame.Width;
        var cropH = (int)Math.Round((double)cropW * height / width);
        if (cropH > frame.Height)
        {
            cropH = frame.Height;
            cropW = (int)Math.Round((double)cropH * width / height);
        }
        var crop = new Rect((frame.Width - cropW) / 2, (frame.Height - cropH) / 2, cropW, cropH);

        using var cropped = new Mat(frame, crop);
        using var small = new Mat();
        // INTER_AREA averages the pixels: no aliasing or shimmering when shrinking a lot
        Cv2.Resize(cropped, small, new OpenCvSharp.Size(width, height), 0, 0, InterpolationFlags.Area);
        if (mirror) Cv2.Flip(small, small, FlipMode.Y);

        Cv2.ImEncode(".jpg", small, out var jpeg, _jpegParams);
        return jpeg;
    }
}
