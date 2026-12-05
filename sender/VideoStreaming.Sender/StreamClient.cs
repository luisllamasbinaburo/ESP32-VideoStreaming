using System.Diagnostics;
using System.Net.Sockets;
using System.Text;

namespace VideoStreaming.Sender;

/// <summary>
/// Connects to the ESP32 and answers its requests. The ESP32 sends text lines:
///
///   "SIZE 240x135\n"   once, after connecting: the size of its screen
///   "JPG\n"            send me one frame
///
/// and each frame goes as 'J' 'P' 'G' + uint32 length (little endian) + JPEG data.
/// A frame is only grabbed when the ESP32 asks for it, so what it shows is always recent.
/// </summary>
public sealed class StreamClient(string host, int port, int maxFps, IFrameSource source, FrameEncoder encoder, int? fixedWidth, int? fixedHeight)
{
    // Used until the ESP32 says its size (lovyan03's receiver never does): M5StickC Plus
    private const int DefaultWidth = 240, DefaultHeight = 135;

    private static readonly TimeSpan RetryDelay = TimeSpan.FromSeconds(2);
    private static readonly TimeSpan ReadTimeout = TimeSpan.FromSeconds(5);

    public async Task RunAsync(CancellationToken ct)
    {
        while (!ct.IsCancellationRequested)
        {
            try
            {
                using var tcp = new TcpClient { NoDelay = true };
                Console.WriteLine($"Connecting to {host}:{port}...");
                await tcp.ConnectAsync(host, port, ct);
                Console.WriteLine("Connected");
                await ServeAsync(tcp.GetStream(), ct);
            }
            catch (OperationCanceledException) when (ct.IsCancellationRequested)
            {
                break;
            }
            catch (Exception ex) when (ex is SocketException or IOException or OperationCanceledException)
            {
                Console.WriteLine();
                Console.WriteLine($"Connection lost ({ex.Message}). Retrying...");
                try { await Task.Delay(RetryDelay, ct); } catch (OperationCanceledException) { break; }
            }
        }
    }

    private async Task ServeAsync(NetworkStream stream, CancellationToken ct)
    {
        var width = fixedWidth ?? DefaultWidth;
        var height = fixedHeight ?? DefaultHeight;

        var buffer = new byte[256];
        var text = new StringBuilder();
        var minInterval = TimeSpan.FromSeconds(1.0 / maxFps);
        var lastSent = Stopwatch.StartNew();
        var stats = Stopwatch.StartNew();
        int frames = 0;
        long bytes = 0;

        while (!ct.IsCancellationRequested)
        {
            using (var timeout = CancellationTokenSource.CreateLinkedTokenSource(ct))
            {
                timeout.CancelAfter(ReadTimeout);
                var n = await stream.ReadAsync(buffer, timeout.Token);
                if (n == 0) throw new IOException("closed by the ESP32");
                text.Append(Encoding.ASCII.GetString(buffer, 0, n));
            }

            // Several requests that arrive together are answered with one frame
            var frameRequested = false;
            foreach (var line in TakeLines(text))
            {
                if (line == "JPG")
                {
                    frameRequested = true;
                }
                else if (line.StartsWith("SIZE ") && TryParseSize(line[5..], out var w, out var h))
                {
                    Console.WriteLine($"ESP32 screen: {w}x{h}");
                    if (fixedWidth is null) { width = w; height = h; }
                }
                else
                {
                    Console.WriteLine($"Unknown request \"{line}\", ignored");
                }
            }
            if (!frameRequested) continue;

            var wait = minInterval - lastSent.Elapsed;
            if (wait > TimeSpan.Zero) await Task.Delay(wait, ct);
            lastSent.Restart();

            byte[] jpeg;
            using (var frame = source.Grab((double)width / height))
                jpeg = encoder.Encode(frame, width, height);

            var packet = new byte[7 + jpeg.Length];
            packet[0] = (byte)'J';
            packet[1] = (byte)'P';
            packet[2] = (byte)'G';
            BitConverter.TryWriteBytes(packet.AsSpan(3, 4), (uint)jpeg.Length);  // little endian on x86/x64/ARM
            jpeg.CopyTo(packet, 7);
            await stream.WriteAsync(packet, ct);

            frames++;
            bytes += packet.Length;
            if (stats.ElapsedMilliseconds >= 1000)
            {
                Console.Write($"\r{frames * 1000.0 / stats.ElapsedMilliseconds,5:0.0} fps  {bytes / (double)frames / 1024,5:0.0} KB/frame  {width}x{height}   ");
                frames = 0;
                bytes = 0;
                stats.Restart();
            }
        }
    }

    // Removes the complete lines from the buffer and returns them
    private static List<string> TakeLines(StringBuilder text)
    {
        var lines = new List<string>();
        var all = text.ToString();
        var end = all.LastIndexOf('\n');
        if (end < 0) return lines;

        foreach (var line in all[..end].Split('\n'))
            if (line.Trim() is { Length: > 0 } l) lines.Add(l);
        text.Remove(0, end + 1);
        return lines;
    }

    public static bool TryParseSize(string value, out int width, out int height)
    {
        width = height = 0;
        var parts = value.Trim().Split('x');
        return parts.Length == 2
            && int.TryParse(parts[0], out width) && int.TryParse(parts[1], out height)
            && width is >= 8 and <= 1024 && height is >= 8 and <= 1024;
    }
}
