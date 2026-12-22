// Per-call overhead of the C# package: what one crossing into the library costs. Run it with bench/bench.sh. Prints one
// line per case:
//
//     bench csharp <case> <nanoseconds per operation>
//
// The cases are the same in every language (bindings/bench.py explains them). The test double does almost no work, so the
// numbers are the cost of the binding itself: argument conversion, the foreign call and wrapping the result.

using System;
using System.Diagnostics;
using System.Globalization;
using System.Runtime.InteropServices;
using Margen;

internal static class NativeNoOp
{
    // The same kind of call the package makes: P/Invoke with a blittable signature.
    [DllImport("margen", CallingConvention = CallingConvention.Cdecl)]
    internal static extern int margen_abi_version();
}

internal static class Program
{
    private const double TargetMilliseconds = 250;
    private const int Chunk = 20000;

    // Wrappers are released by their finalizers, which queue the release; the document thread drains the queue.
    private static double TimeBatch(Action<int> operation, int count)
    {
        var started = Stopwatch.GetTimestamp();
        for (var done = 0; done < count; done += Chunk)
        {
            operation(Math.Min(Chunk, count - done));
            Library.DrainReleaseQueue();
        }
        return Stopwatch.GetElapsedTime(started).TotalMilliseconds;
    }

    private static double Measure(Action<int> operation)
    {
        var count = Chunk;
        var elapsed = TimeBatch(operation, count);
        while (elapsed < TargetMilliseconds / 4)
        {
            count *= 4;
            elapsed = TimeBatch(operation, count);
        }
        var best = elapsed / count;
        for (var round = 0; round < 3; round++)
            best = Math.Min(best, TimeBatch(operation, count) / count);
        return best * 1e6;
    }

    private static void Main()
    {
        Library.Initialize();   // this thread is the document thread
        var document = new Window().Document;   // an empty window; its document
        var element = document.CreateElement("div");
        document.AppendChild(element);
        var target = document.CreateElement("span");
        target.AddEventListener("ping", new EventListener(_ => { }));
        var evt = new Event("ping");

        var cases = new (string Name, Action<int> Operation)[]
        {
            ("no-op call", count => { for (var i = 0; i < count; i++) NativeNoOp.margen_abi_version(); }),
            ("string round trip", count => { for (var i = 0; i < count; i++) { element.Id = "hello, world"; _ = element.Id; } }),
            ("handle retain and release", count => { for (var i = 0; i < count; i++) _ = document.FirstChild; }),
            ("callback", count => { for (var i = 0; i < count; i++) target.DispatchEvent(evt); }),
        };
        foreach (var (name, operation) in cases)
            Console.WriteLine($"bench csharp {name} {Measure(operation).ToString("F0", CultureInfo.InvariantCulture)}");
        GC.KeepAlive(document);
        GC.KeepAlive(element);
        GC.KeepAlive(target);
    }
}
