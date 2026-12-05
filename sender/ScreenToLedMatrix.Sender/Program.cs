// Sends your screen, a webcam or a video to the ESP32 as a stream of small JPEGs.
//
//   sender --host 192.168.1.50                   square around the mouse pointer
//   sender --host 192.168.1.50 --region 0,0,800  fixed square of the screen
//   sender --host 192.168.1.50 --webcam 0
//   sender --host 192.168.1.50 --video clip.mp4

using System.Drawing;
using System.Runtime.InteropServices;
using ScreenToLedMatrix.Sender;

// Real pixels in screen captures, also with display scaling (125 %, 150 %...)
SetProcessDpiAwarenessContext(-4);  // DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2

Options options;
try
{
    options = Options.Parse(args);
}
catch (ArgumentException ex)
{
    Console.Error.WriteLine(ex.Message);
    Console.Error.WriteLine();
    Console.Error.WriteLine(Options.Usage);
    return 1;
}

using var cts = new CancellationTokenSource();
Console.CancelKeyPress += (_, e) => { e.Cancel = true; cts.Cancel(); };

using IFrameSource source = options.CreateSource();
var encoder = new FrameEncoder(options.Size, options.Quality);
var client = new StreamClient(options.Host, options.Port, options.MaxFps, source, encoder);

Console.WriteLine($"Sending {source.Description}");
Console.WriteLine($"to {options.Host}:{options.Port} as {options.Size}x{options.Size} JPEG, quality {options.Quality}. Ctrl+C to stop.");

await client.RunAsync(cts.Token);
return 0;

[DllImport("user32.dll")]
static extern bool SetProcessDpiAwarenessContext(nint value);

sealed record Options(string Host, int Port, int Size, int Quality, int MaxFps, string Source, int Camera, string? VideoPath, int CaptureSize, Rectangle? Region)
{
    public const string Usage =
        """
        Usage: sender --host <ESP32 IP> [source] [options]

        Source (the screen around the mouse pointer if none is given):
          --webcam [index]        a webcam (0 by default)
          --video <file>          a video file, in a loop
          --region <x,y,size>     a fixed square of the screen
          --capture-size <px>     size of the square around the mouse pointer (default 400)

        Options:
          --port <n>              TCP port of the ESP32 (default 63333)
          --size <px>             side of the JPEG sent (default 128)
          --quality <1-100>       JPEG quality (default 80)
          --max-fps <n>           frame rate limit (default 30)
        """;

    public static Options Parse(string[] args)
    {
        string? host = null, video = null;
        string source = "screen";
        int port = 63333, size = 128, quality = 80, maxFps = 30, camera = 0, captureSize = 400;
        Rectangle? region = null;

        for (var i = 0; i < args.Length; i++)
        {
            string Next() => i + 1 < args.Length ? args[++i] : throw new ArgumentException($"{args[i]} needs a value");
            int NextInt() => int.TryParse(Next(), out var v) ? v : throw new ArgumentException($"{args[i]} must be a number");

            switch (args[i])
            {
                case "--host": host = Next(); break;
                case "--port": port = NextInt(); break;
                case "--size": size = NextInt(); break;
                case "--quality": quality = NextInt(); break;
                case "--max-fps": maxFps = NextInt(); break;
                case "--capture-size": captureSize = NextInt(); break;
                case "--video": source = "video"; video = Next(); break;
                case "--webcam":
                    source = "webcam";
                    if (i + 1 < args.Length && int.TryParse(args[i + 1], out var index)) { camera = index; i++; }
                    break;
                case "--region":
                    var parts = Next().Split(',');
                    if (parts.Length != 3 || !parts.All(p => int.TryParse(p, out _)))
                        throw new ArgumentException("--region must be x,y,size");
                    var r = parts.Select(int.Parse).ToArray();
                    region = new Rectangle(r[0], r[1], r[2], r[2]);
                    break;
                case "-h":
                case "--help":
                    throw new ArgumentException("");
                default:
                    throw new ArgumentException($"Unknown option {args[i]}");
            }
        }

        if (host is null) throw new ArgumentException("--host is required: the IP address shown on the ESP32 screen");
        if (size < 16 || size > 512) throw new ArgumentException("--size must be between 16 and 512");
        if (quality < 1 || quality > 100) throw new ArgumentException("--quality must be between 1 and 100");
        if (maxFps < 1) throw new ArgumentException("--max-fps must be 1 or more");
        if (captureSize < 16) throw new ArgumentException("--capture-size must be 16 or more");

        return new Options(host, port, size, quality, maxFps, source, camera, video, captureSize, region);
    }

    public IFrameSource CreateSource() => Source switch
    {
        "webcam" => new WebcamSource(Camera),
        "video" => new VideoSource(VideoPath!),
        _ => new ScreenSource(CaptureSize, Region),
    };
}
