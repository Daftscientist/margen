// Calls from many threads, and the Task variants (docs/BINDINGS.md, section 18). None of these tests runs its body on a
// thread of its own making: xunit's threads, the thread pool and plain Thread objects all call the library directly.
//
// Against the test double, which lets one thread in at a time, these show that the package holds no thread rule of its
// own: a failure reads its own error, a listener runs on the thread that caused it, finalizers release without a queue,
// and an Async call runs in the order it was started. The same file runs against the engine's own thread in the engine
// run (bindings/conformance/run-engine.sh).

using System;
using System.Collections.Generic;
using System.Linq;
using System.Threading;
using System.Threading.Tasks;
using Xunit;

namespace Margen.Tests;

public class ManyThreadTests : EngineTest
{
    private const int Threads = 16;
    private readonly Xunit.Abstractions.ITestOutputHelper _output;

    public ManyThreadTests(Xunit.Abstractions.ITestOutputHelper output) => _output = output;

    [Fact]
    public void WhatACallCostsOnAThreadOfItsOwnAndThroughAnAsyncVariant()
    {
        var document = TestWindows.NewDocument();
        var element = document.CreateElement("div");
        const int calls = 20000;
        for (var i = 0; i < 2000; i++)
            _ = element.TagName;
        var clock = System.Diagnostics.Stopwatch.StartNew();
        for (var i = 0; i < calls; i++)
            _ = element.TagName;
        var syncNs = clock.Elapsed.TotalMilliseconds * 1e6 / calls;
        const int asyncCalls = 2000;
        clock.Restart();
        for (var i = 0; i < asyncCalls; i++)
            element.GetAttributeAsync("a").GetAwaiter().GetResult();
        var asyncNs = clock.Elapsed.TotalMilliseconds * 1e6 / asyncCalls;
        _output.WriteLine($"cost csharp element.TagName: {syncNs:F0} ns; element.GetAttributeAsync awaited: {asyncNs:F0} ns");
        Assert.True(syncNs < 1e6 && asyncNs < 1e7);
        element.Dispose();
        document.Dispose();
    }

    private static void InParallel(int count, Action<int> body)
    {
        var failures = new List<Exception>();
        var threads = Enumerable.Range(0, count).Select(index => new Thread(() =>
        {
            try
            {
                body(index);
            }
            catch (Exception exception)
            {
                lock (failures)
                    failures.Add(exception);
            }
        })).ToList();
        threads.ForEach(thread => thread.Start());
        threads.ForEach(thread => thread.Join());
        Assert.Empty(failures);
    }

    [Fact]
    public void ManyThreadsUseOneDocument()
    {
        var wrong = 0;
        var document = TestWindows.NewDocument();
        var root = document.CreateElement("div");
        var classes = root.ClassList;
        InParallel(Threads, g =>
        {
            for (var n = 0; n < 100; n++)
            {
                var child = document.CreateElement("span");
                child.SetAttribute("data-from", g.ToString());
                root.AppendChild(child);
                classes.Add($"g{g}-n{n}");
                if (child.GetAttribute("data-from") != g.ToString())
                    Interlocked.Increment(ref wrong);
            }
        });
        Assert.Equal(0, wrong);
        Assert.Equal((uint)(Threads * 100), classes.Length);
    }

    [Fact]
    public void AFailureReadsItsOwnError()
    {
        var wrong = 0;
        var document = TestWindows.NewDocument();
        var classes = document.CreateElement("div").ClassList;
        InParallel(Threads, g =>
        {
            for (var n = 0; n < 200; n++)
            {
                // Two different failures, so a message read from another call's error would show.
                if ((g + n) % 2 == 0)
                {
                    if (!Throws<InvalidCharacterError>(() => document.CreateElement("two words")))
                        Interlocked.Increment(ref wrong);
                }
                else if (!Throws<SyntaxError>(() => classes.Add("")))
                {
                    Interlocked.Increment(ref wrong);
                }
            }
        });
        Assert.Equal(0, wrong);
    }

    private static bool Throws<T>(Action call) where T : DomException
    {
        try
        {
            call();
            return false;
        }
        catch (T)
        {
            return true;
        }
    }

    [Fact]
    public void AListenerRunsOnTheThreadThatCausedIt()
    {
        var wrong = 0;
        var heardTotal = 0;
        var document = TestWindows.NewDocument();
        InParallel(8, g =>
        {
            var caller = Environment.CurrentManagedThreadId;
            var target = document.CreateElement("p");
            var heard = 0;
            // The listener finds its target through the event: holding `target` would make a cycle that nothing frees
            // (docs/BINDINGS.md, section 2).
            target.AddEventListener("ping", new EventListener(e =>
            {
                heard++;
                if (Environment.CurrentManagedThreadId != caller)
                    Interlocked.Increment(ref wrong);
                // A call from inside the listener goes through the same path and succeeds.
                Element.Downcast(e.CurrentTarget!)!.Id = $"heard-{g}";
            }));
            for (var n = 0; n < 50; n++)
                target.DispatchEvent(new Event("ping"));
            Interlocked.Add(ref heardTotal, heard);
            Assert.Equal($"heard-{g}", target.Id);
        });
        Assert.Equal(0, wrong);
        Assert.Equal(8 * 50, heardTotal);
    }

    [Fact]
    public void FinalizersReleaseWithoutAQueue()
    {
        InParallel(4, _ =>
        {
            var document = TestWindows.NewDocument();
            for (var n = 0; n < 250; n++)
                document.CreateElement("i");
        });
        Settle(0, "all 1,004 objects were released by finalizers");
        Assert.Equal(0, TestDouble.margen_testing_pending_releases());
    }

    [Fact]
    public void AWrapperIsNotFinalizedWhileItsCallRuns()
    {
        // Temporaries: after their handle is read nothing refers to these wrappers, while the string arguments are still
        // being converted. Collections forced from another thread must not release an object a call is about to use.
        var document = TestWindows.NewDocument();
        var root = document.CreateElement("div");
        var text = new string('x', 4096);
        using var stop = new CancellationTokenSource();
        var collector = new Thread(() =>
        {
            while (!stop.IsCancellationRequested)
            {
                GC.Collect();
                GC.WaitForPendingFinalizers();
            }
        });
        collector.Start();
        try
        {
            for (var n = 0; n < 500; n++)
            {
                document.CreateElement("p").SetAttribute("data-long", text);
                Assert.Null(document.CreateElement("p").GetAttribute(text));
                var appended = root.AppendChild(document.CreateElement("span"));
                Assert.Equal("SPAN", Element.Downcast(appended)!.TagName);
                Assert.Equal("EM", document.CreateElement("em").TagName);
            }
        }
        finally
        {
            stop.Cancel();
            collector.Join();
        }
    }

    [Fact]
    public void AnObjectMayBeDisposedOnAnyThread()
    {
        var document = TestWindows.NewDocument();
        var element = document.CreateElement("b");
        var thread = new Thread(() => element.Dispose());
        thread.Start();
        thread.Join();
        Assert.Throws<ObjectDisposedException>(() => element.TagName);
        document.Dispose();
        Assert.Equal(0, TestDouble.margen_testing_live_objects());
    }
}

public class AsyncTests : EngineTest, IAsyncLifetime
{
    public Task InitializeAsync() => Task.CompletedTask;

    // The check for leaked objects (EngineTest.Dispose) runs on the runner's thread, which is still inside the call of
    // the test method, and a debug build keeps what that frame touched alive. Settling from a task of its own, after the
    // test's task has completed and its frame is gone, sees what is really left.
    public async Task DisposeAsync()
    {
        await Task.Delay(1);
        await Task.Run(() => Settle(0, "this test leaked objects"));
    }

    [Fact]
    public async Task AnAsyncCallReturnsItsResult()
    {
        var document = TestWindows.NewDocument();
        var element = await document.CreateElementAsync("section");
        await element.SetAttributeAsync("data-x", "héllo");
        Assert.Equal("héllo", await element.GetAttributeAsync("data-x"));
        Assert.Null(await element.GetAttributeAsync("missing"));
        var node = await document.AppendChildAsync(element);
        Assert.True(node.Equals(element));
        Assert.True(await document.HasChildNodesAsync());
    }

    [Fact]
    public async Task AFailedAsyncCallFaultsTheTask()
    {
        var document = TestWindows.NewDocument();
        var failure = await Assert.ThrowsAsync<InvalidCharacterError>(() => document.CreateElementAsync("two words"));
        Assert.Equal("InvalidCharacterError", failure.Name);
        // The queue goes on after a failure.
        Assert.Equal("DIV", (await document.CreateElementAsync("div")).TagName);
    }

    [Fact]
    public async Task AsyncCallsRunInTheOrderTheyWereStarted()
    {
        var document = TestWindows.NewDocument();
        var classes = document.CreateElement("div").ClassList;
        var tasks = Enumerable.Range(0, 200).Select(n => classes.AddAsync($"t{n}")).ToList();
        await Task.WhenAll(tasks);
        Assert.Equal(string.Join(" ", Enumerable.Range(0, 200).Select(n => $"t{n}")), classes.Value);
    }

    [Fact]
    public async Task ACallerWaitsForNothingWhileTheEngineWorks()
    {
        // The caller's thread stays free: a task started with RunAsync is not complete when RunAsync returns, and the
        // caller can do other work (here, start another) before awaiting. The awaiting continuation runs on the caller's
        // context, never on the library's thread.
        var gate = new ManualResetEventSlim();
        var slow = Library.RunAsync(() =>
        {
            gate.Wait();
            return Environment.CurrentManagedThreadId;
        });
        Assert.False(slow.IsCompleted);
        var after = Library.RunAsync(() => Environment.CurrentManagedThreadId);
        gate.Set();
        var slowThread = await slow;
        Assert.Equal(slowThread, await after);
        Assert.NotEqual(Environment.CurrentManagedThreadId, slowThread);
        var continuation = await Task.Run(() => Environment.CurrentManagedThreadId);
        Assert.NotEqual(slowThread, continuation);
    }

    [Fact]
    public async Task AListenerRunsOnTheLibrarysThreadWhenTheCallIsAsync()
    {
        var document = TestWindows.NewDocument();
        var target = document.CreateElement("p");
        var listenerThread = 0;
        target.AddEventListener("ping", new EventListener(_ => listenerThread = Environment.CurrentManagedThreadId));
        var workerThread = await Library.RunAsync(() => Environment.CurrentManagedThreadId);
        Assert.True(await target.DispatchEventAsync(new Event("ping")));
        Assert.Equal(workerThread, listenerThread);
        Assert.NotEqual(Environment.CurrentManagedThreadId, listenerThread);
    }

    [Fact]
    public async Task SeveralCallsInOneTask()
    {
        var document = TestWindows.NewDocument();
        var count = await Library.RunAsync(() =>
        {
            var classes = document.CreateElement("div").ClassList;
            for (var n = 0; n < 100; n++)
                classes.Add($"c{n}");
            return classes.Length;
        });
        Assert.Equal(100u, count);
    }

    [Fact]
    public async Task ManyTasksAtOnceAreAllRun()
    {
        var document = TestWindows.NewDocument();
        var results = await Task.WhenAll(Enumerable.Range(0, 64).Select(async n =>
        {
            var element = await document.CreateElementAsync("em");
            await element.SetAttributeAsync("id", $"e{n}");
            return element.Id;
        }));
        Assert.Equal(Enumerable.Range(0, 64).Select(n => $"e{n}"), results);
    }
}
