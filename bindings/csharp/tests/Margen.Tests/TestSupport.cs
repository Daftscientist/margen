// Support for the tests. TEST DOUBLE SUPPORT, not shipped.
//
// The tests run against the C test double (bindings/testdouble), which stands in for the real library, or against the real
// library (MARGEN_LIBRARY, test/run.sh). Both export the same test counters (margen_testing_*), which are read here so a
// test can tell that objects and strings are not leaked.

using System;
using System.Collections.Concurrent;
using System.Runtime.CompilerServices;
using System.Runtime.ExceptionServices;
using System.Runtime.InteropServices;
using System.Threading;
using Xunit;

// The engine is single threaded: run no two tests at once.
[assembly: CollectionBehavior(DisableTestParallelization = true)]

namespace Margen.Tests;

internal static class TestWindows
{
    /// <summary>The empty document of a new window. The window is disposed at once, so the tests count only what they make: a document outlives its window.</summary>
    internal static Document NewDocument()
    {
        using var window = new Window();
        return window.Document;
    }
}

internal static class TestDouble
{
    [DllImport("margen")]
    private static extern void margen_testing_enable();

    // Nothing is counted until it is enabled (the test double always counts).
    static TestDouble() => margen_testing_enable();

    [DllImport("margen")]
    internal static extern int margen_testing_live_objects();

    [DllImport("margen")]
    internal static extern int margen_testing_live_strings();

    [DllImport("margen")]
    internal static extern int margen_testing_pending_releases();

    [DllImport("margen")]
    internal static extern int margen_testing_wrong_thread_calls();
}

/// <summary>
/// Most tests run their body on one thread of their own, which makes a failure easy to read (xunit runs each test on
/// whichever thread it likes). The library does not need it: ThreadTests.cs calls from many threads.
/// </summary>
internal static class DocumentThread
{
    private static readonly BlockingCollection<Action> Work = new();

    static DocumentThread()
    {
        var thread = new Thread(() =>
        {
            foreach (var action in Work.GetConsumingEnumerable())
                action();
        })
        { IsBackground = true, Name = "document thread" };
        thread.Start();
    }

    /// <summary>Runs body on the document thread and waits for it. An exception in body is thrown here.</summary>
    internal static void Run(Action body)
    {
        Exception? failure = null;
        using var done = new ManualResetEventSlim();
        Work.Add(() =>
        {
            try
            {
                body();
            }
            catch (Exception exception)
            {
                failure = exception;
            }
            finally
            {
                done.Set();
            }
        });
        done.Wait();
        if (failure is not null)
            ExceptionDispatchInfo.Capture(failure).Throw();
    }
}

/// <summary>
/// The base of the test classes: the engine must hold nothing before a test and nothing after it. The objects a test
/// creates live in the lambda it passes to <see cref="DocumentThread.Run"/>, so they are unreachable when it returns
/// (in a debug build a local lives until its method ends, which is why the bodies are lambdas).
/// </summary>
public abstract class EngineTest : IDisposable
{
    protected EngineTest()
    {
        Library.Initialize();
        Settle(0, "objects left over from an earlier test");
    }

    public void Dispose()
    {
        Settle(0, "this test leaked objects");
        Assert.Equal(0, TestDouble.margen_testing_live_strings());
        Assert.Equal(0, TestDouble.margen_testing_wrong_thread_calls());
    }

    /// <summary>Collects garbage until the engine has <paramref name="expected"/> live objects.</summary>
    protected static void Settle(int expected, string what)
    {
        var live = -1;
        for (var attempt = 0; attempt < 200; attempt++)
        {
            GC.Collect();
            GC.WaitForPendingFinalizers();
            live = TestDouble.margen_testing_live_objects();
            if (live == expected)
                return;
            Thread.Sleep(5);
        }
        Assert.True(false, $"{what}: {live} live engine objects, expected {expected}");
    }

    protected static void OnDocumentThread(Action body) => DocumentThread.Run(body);
}
