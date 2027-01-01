using System;
using System.Linq;
using System.Threading;
using Camera;
using PolyGlue;

namespace LedgerChecks;

// C# lends native DataRef storage to the C++ grayscale as a read view, a write view and a frame field. A byte array enters and leaves only through an explicit copy, so every PolyGlue copy is counted.
public static class CameraChecks
{
    public static void Verify()
    {
        using var processor = ImageProcessor.Create();
        VerifyFixture(processor, new FrameLayout(4, 3, 12, PixelFormat.Rgb8));
        VerifyFixture(processor, new FrameLayout(5, 3, 17, PixelFormat.Rgb8));
        VerifyFixture(processor, new FrameLayout(2, 2, 12, PixelFormat.Rgba8));
        VerifyFixture(processor, new FrameLayout(3, 3, 13, PixelFormat.Bgra8));
        VerifyInvalid(processor);
        VerifyRelease(processor);

        Console.WriteLine("C# camera passed");
    }

    private static void VerifyFixture(ImageProcessor processor, FrameLayout layout)
    {
        byte[] pixels = Fixture(layout);
        byte[] expected = Reference(layout, pixels);

        var inPlace = PolyGlueData.Copy(pixels);
        long before = Copies();
        processor.ProcessInPlace(layout, inPlace);
        Expect.True(Copies() == before && inPlace.ToArray().SequenceEqual(expected), "in place without a copy");

        var source = PolyGlueData.Copy(pixels);
        long viewed = Copies();
        var converted = processor.Process(layout, source);
        Expect.True(Copies() == viewed + 1 && converted.ToArray().SequenceEqual(expected), "one copy from a view");
        Expect.True(source.ToArray().SequenceEqual(pixels), "a read view leaves the source unchanged");

        var frame = new CameraFrame(layout, DateTimeOffset.FromUnixTimeSeconds(1_700_000_000), PolyGlueData.Copy(pixels));
        long framed = Copies();
        var gray = processor.Grayscale(frame);
        Expect.True(Copies() == framed + 1 && gray.Data.ToArray().SequenceEqual(expected) && gray.CapturedAt == frame.CapturedAt, "one copy for a frame");
    }

    // A frame that does not fit its layout is rejected before C++ writes a single byte.
    private static void VerifyInvalid(ImageProcessor processor)
    {
        FrameLayout[] layouts = [new FrameLayout(2, 2, 5, PixelFormat.Rgb8), new FrameLayout(2, 2, 8, PixelFormat.Rgba8), new FrameLayout(0, 1, 3, PixelFormat.Rgb8)];

        foreach (var layout in layouts)
        {
            var owner = PolyGlueData.Allocate(12);
            Expect.True(Status(() => processor.ProcessInPlace(layout, owner)) == PolyGlueStatus.InvalidArgument, "an invalid frame is rejected");
            Expect.True(owner.ToArray().All(value => value == 0), "an invalid frame is never written");
        }
    }

    // Storage accepts a write only while one reference owns it. A slice the check drops keeps the storage shared until the collector finalizes the slice, and Dispose() ends the sharing at once.
    private static void VerifyRelease(ImageProcessor processor)
    {
        var layout = new FrameLayout(4, 3, 12, PixelFormat.Rgb8);
        var owner = PolyGlueData.Copy(Fixture(layout));
        DropSlice(owner);
        var deadline = DateTime.UtcNow.AddSeconds(10);

        while (Status(() => processor.ProcessInPlace(layout, owner)) is not null)
        {
            Expect.True(DateTime.UtcNow < deadline, "Collecting a dropped slice releases its storage reference");
            GC.Collect();
            GC.WaitForPendingFinalizers();
            Thread.Sleep(10);
        }

        var slice = owner.Slice(0, 4);
        Expect.True(Status(() => processor.ProcessInPlace(layout, owner)) == PolyGlueStatus.InvalidState, "a live slice shares the storage");
        slice.Dispose();
        slice.Dispose();
        Expect.True(Status(() => processor.ProcessInPlace(layout, owner)) is null, "Dispose() ends the sharing at once");
        Expect.True(Expect.Throws<ObjectDisposedException>(() => slice.ToArray()) is not null, "a disposed reference can no longer be read");
    }

    // The slice is made in its own frame, so nothing on the caller's stack keeps it reachable.
    private static void DropSlice(PolyGlueData owner)
    {
        Expect.True(owner.Slice(0, 4).Size == 4, "a slice keeps its length");
    }

    private static PolyGlueStatus? Status(Action action)
    {
        try
        {
            action();
            return null;
        }
        catch (PolyGlueException error)
        {
            return error.Status;
        }
    }

    private static long Copies()
    {
        return PolyGlueData.CopyCount().Copies;
    }

    private static byte[] Fixture(FrameLayout layout)
    {
        int channels = layout.Format == PixelFormat.Rgb8 ? 3 : 4;
        int size = layout.Stride * (layout.Height - 1) + layout.Width * channels;
        return Enumerable.Range(0, size).Select(index => (byte)(index * 37 + 11)).ToArray();
    }

    // An independent reference of the conversion: (77 * red + 150 * green + 29 * blue + 128) >> 8, with alpha and row padding unchanged.
    private static byte[] Reference(FrameLayout layout, byte[] pixels)
    {
        byte[] output = (byte[])pixels.Clone();
        int channels = layout.Format == PixelFormat.Rgb8 ? 3 : 4;
        bool bgra = layout.Format == PixelFormat.Bgra8;

        for (int row = 0; row < layout.Height; row++)
        {
            for (int column = 0; column < layout.Width; column++)
            {
                int offset = row * layout.Stride + column * channels;
                int red = output[offset + (bgra ? 2 : 0)];
                int green = output[offset + 1];
                int blue = output[offset + (bgra ? 0 : 2)];
                byte gray = (byte)((77 * red + 150 * green + 29 * blue + 128) >> 8);
                output[offset] = gray;
                output[offset + 1] = gray;
                output[offset + 2] = gray;
            }
        }

        return output;
    }
}
