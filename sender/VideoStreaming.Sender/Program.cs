// Sends your screen, a webcam or a video to the ESP32 as a stream of JPEG frames.
//
//   sender --host 192.168.1.50                           the screen around the mouse pointer
//   sender --host 192.168.1.50 --region 0,0,1920,1080    a fixed part of the screen
//   sender --host 192.168.1.50 --webcam --mirror
//   sender --host 192.168.1.50 --video clip.mp4

using System.Drawing;
using System.Runtime.InteropServices;
using VideoStreaming.Sender;

// Real pixels in screen captures, also with display scaling (125 %, 150 %...)
SetProcessDpiAwarenessContext(-4);  // DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2

Options options;
try
{
    options = Options.Parse(args);
}
catch (ArgumentException ex)
{
    if (ex.Message.Length > 0) Console.Error.WriteLine(ex.Message + Environment.NewLine);
    Console.Error.WriteLine(Options.Usage);
    return 1;
}

using var cts = new CancellationTokenSource();
Console.CancelKeyPress += (_, e) => { e.Cancel = true; cts.Cancel(); };

using IFrameSource source = options.CreateSource();
var encoder = new FrameEncoder(options.Quality, options.Mirror);
var client = new StreamClient(options.Host, options.Port, options.MaxFps, source, encoder, options.Width, options.Height);

Console.WriteLine($"Sending {source.Description}{(options.Mirror ? ", mirrored" : "")}");
Console.WriteLine($"to {options.Host}:{options.Port} as JPEG, quality {options.Quality}. Ctrl+C to stop.");

await client.RunAsync(cts.Token);
return 0;

[DllImport("user32.dll")]
static extern bool SetProcessDpiAwarenessContext(nint value);

sealed record Options(string Host, int Port, int? Width, int? Height, int Quality, int MaxFps, bool Mirror,
                      string Source, int Camera, string? VideoPath, int CaptureWidth, Rectangle? Region)
{
    public const string Usage =
        """
        Usage: sender --host <ESP32 IP> [source] [options]

        Source (the screen around the mouse pointer if none is given):
          --webcam [index]          a webcam (0 by default)
          --video <file>            a video file, in a loop
          --region <x,y,w,h>        a fixed part of the screen
          --capture-width <px>      width of the area around the mouse pointer (default 480)

        Options:
          --mirror                  flip the image left-right (handy with a webcam)
          --quality <1-100>         JPEG quality (default 80)
          --max-fps <n>             frame rate limit (default 30)
          --size <w>x<h>            frame size (default: the screen size the ESP32 reports)
          --port <n>                TCP port of the ESP32 (default 63333)

        Frames are cropped (centred) to the shape of the ESP32 screen.
        """;

    public static Options Parse(string[] args)
    {
        string? host = null, video = null;
        string source = "screen";
        int port = 63333, quality = 80, maxFps = 30, camera = 0, captureWidth = 480;
        int? width = null, height = null;
        bool mirror = false;
        Rectangle? region = null;

        for (var i = 0; i < args.Length; i++)
        {
            string Next() => i + 1 < args.Length ? args[++i] : throw new ArgumentException($"{args[i]} needs a value");
            int NextInt() => int.TryParse(Next(), out var v) ? v : throw new ArgumentException($"{args[i]} must be a number");

            switch (args[i])
            {
                case "--host": host = Next(); break;
                case "--port": port = NextInt(); break;
                case "--quality": quality = NextInt(); break;
                case "--max-fps": maxFps = NextInt(); break;
                case "--capture-width": captureWidth = NextInt(); break;
                case "--mirror": mirror = true; break;
                case "--video": source = "video"; video = Next(); break;
                case "--webcam":
                    source = "webcam";
                    if (i + 1 < args.Length && int.TryParse(args[i + 1], out var index)) { camera = index; i++; }
                    break;
                case "--size":
                    if (!StreamClient.TryParseSize(Next(), out var w, out var h))
                        throw new ArgumentException("--size must be <width>x<height>, for example 240x135");
                    width = w;
                    height = h;
                    break;
                case "--region":
                    var parts = Next().Split(',');
                    if (parts.Length != 4 || !parts.All(p => int.TryParse(p, out _)))
                        throw new ArgumentException("--region must be x,y,width,height");
                    var r = parts.Select(int.Parse).ToArray();
                    if (r[2] < 8 || r[3] < 8) throw new ArgumentException("--region is too small");
                    region = new Rectangle(r[0], r[1], r[2], r[3]);
                    break;
                case "-h":
                case "--help":
                    throw new ArgumentException("");
                default:
                    throw new ArgumentException($"Unknown option {args[i]}");
            }
        }

        if (host is null) throw new ArgumentException("--host is required: the IP address shown on the ESP32 screen");
        if (quality < 1 || quality > 100) throw new ArgumentException("--quality must be between 1 and 100");
        if (maxFps < 1) throw new ArgumentException("--max-fps must be 1 or more");
        if (captureWidth < 16) throw new ArgumentException("--capture-width must be 16 or more");

        return new Options(host, port, width, height, quality, maxFps, mirror, source, camera, video, captureWidth, region);
    }

    public IFrameSource CreateSource() => Source switch
    {
        "webcam" => new WebcamSource(Camera),
        "video" => new VideoSource(VideoPath!),
        _ => new ScreenSource(CaptureWidth, Region),
    };
}
