using OpenCvSharp;

namespace ScreenToLedMatrix.Sender;

/// <summary>Crops the centre square of a frame, shrinks it and encodes it as JPEG.</summary>
public sealed class FrameEncoder(int size, int quality)
{
    private readonly ImageEncodingParam[] _jpegParams = [new(ImwriteFlags.JpegQuality, quality)];

    public byte[] Encode(Mat frame)
    {
        var side = Math.Min(frame.Width, frame.Height);
        var square = new Rect((frame.Width - side) / 2, (frame.Height - side) / 2, side, side);

        using var cropped = new Mat(frame, square);
        using var small = new Mat();
        // INTER_AREA averages the pixels: no aliasing or shimmering when shrinking a lot
        Cv2.Resize(cropped, small, new OpenCvSharp.Size(size, size), 0, 0, InterpolationFlags.Area);

        Cv2.ImEncode(".jpg", small, out var jpeg, _jpegParams);
        return jpeg;
    }
}
