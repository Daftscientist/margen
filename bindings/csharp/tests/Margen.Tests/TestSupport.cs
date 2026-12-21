// Support for the tests. TEST DOUBLE SUPPORT, not shipped.
//
// The tests run against the C test double (bindings/testdouble), which stands in for the real library. It exports a few
// counters that the real library does not have; they are read here so a test can tell that objects and strings are not
// leaked.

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

internal static class TestDouble
{
    [DllImport("margen")]
    internal static extern int margen_testdouble_live_objects();

    [DllImport("margen")]
    internal static extern int margen_testdouble_live_strings();

    [DllImport("margen")]
    internal static extern int margen_testdouble_pending_releases();

    [DllImport("margen")]
    internal static extern int margen_testdouble_wrong_thread_calls();
}

/// <summary>
/// Every call into the library is made on one thread, as an application would do it (xunit runs each test on whichever
/// thread it likes).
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
        // The thread that initializes the library is its document thread, so every test does it there.
        DocumentThread.Run(Library.Initialize);
        Settle(0, "objects left over from an earlier test");
    }

    public void Dispose()
    {
        Settle(0, "this test leaked objects");
        Assert.Equal(0, TestDouble.margen_testdouble_live_strings());
        Assert.Equal(0, TestDouble.margen_testdouble_wrong_thread_calls());
    }

    /// <summary>Collects garbage until the engine has <paramref name="expected"/> live objects.</summary>
    protected static void Settle(int expected, string what)
    {
        var live = -1;
        for (var attempt = 0; attempt < 200; attempt++)
        {
            GC.Collect();
            GC.WaitForPendingFinalizers();
            DocumentThread.Run(Library.DrainReleaseQueue);
            live = TestDouble.margen_testdouble_live_objects();
            if (live == expected)
                return;
            Thread.Sleep(5);
        }
        Assert.True(false, $"{what}: {live} live engine objects, expected {expected}");
    }

    protected static void OnDocumentThread(Action body) => DocumentThread.Run(body);
}
