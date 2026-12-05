using System.Diagnostics;
using System.Net.Sockets;

namespace ScreenToLedMatrix.Sender;

/// <summary>
/// Connects to the ESP32 and answers its requests:
///
///   ESP32 -> PC   "JPG\n"                       send me one frame
///   PC -> ESP32   'J' 'P' 'G' + uint32 length   7-byte header, length little endian
///                 JPEG data
///
/// A frame is only grabbed when the ESP32 asks for it, so what it shows is always recent.
/// </summary>
public sealed class StreamClient(string host, int port, int maxFps, IFrameSource source, FrameEncoder encoder)
{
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
                Console.WriteLine($"Connection lost ({ex.Message}). Retrying...");
                try { await Task.Delay(RetryDelay, ct); } catch (OperationCanceledException) { break; }
            }
        }
    }

    private async Task ServeAsync(NetworkStream stream, CancellationToken ct)
    {
        var request = new byte[64];
        var minInterval = TimeSpan.FromSeconds(1.0 / maxFps);
        var lastSent = Stopwatch.StartNew();
        var stats = Stopwatch.StartNew();
        int frames = 0;
        long bytes = 0;

        while (!ct.IsCancellationRequested)
        {
            // Wait for "JPG\n". Several requests that arrive together are answered with one frame.
            using (var timeout = CancellationTokenSource.CreateLinkedTokenSource(ct))
            {
                timeout.CancelAfter(ReadTimeout);
                var n = await stream.ReadAsync(request, timeout.Token);
                if (n == 0) throw new IOException("closed by the ESP32");
                if (n < 4 || request[0] != 'J' || request[1] != 'P' || request[2] != 'G')
                {
                    Console.WriteLine("Unknown request, ignored");
                    continue;
                }
            }

            var wait = minInterval - lastSent.Elapsed;
            if (wait > TimeSpan.Zero) await Task.Delay(wait, ct);
            lastSent.Restart();

            byte[] jpeg;
            using (var frame = source.Grab())
                jpeg = encoder.Encode(frame);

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
                Console.Write($"\r{frames * 1000.0 / stats.ElapsedMilliseconds,5:0.0} fps  {bytes / (double)frames / 1024,5:0.0} KB/frame   ");
                frames = 0;
                bytes = 0;
                stats.Restart();
            }
        }
    }
}
