// Runs the shared conformance suite (bindings/conformance/cases.json) against the C# package.
//
// The suite lists what every language binding must do; this file is C#'s half: it reads the cases and carries out each
// step with the C# API. The vocabulary is described in bindings/conformance/README.md. The result of every case is
// written to the file named by MARGEN_CONFORMANCE_REPORT (default: build/conformance.txt next to the test project),
// which bindings/conformance/check.py reads.
//
// Every case runs on the document thread, as an application would use the package.

using System;
using System.Collections.Generic;
using System.IO;
using System.Linq;
using System.Runtime.CompilerServices;
using System.Text;
using System.Text.Json;
using System.Threading;
using Xunit;

namespace Margen.Tests;

public sealed class ConformanceTests : EngineTest
{
    private const string Language = "csharp";

    /// <summary>The state of one case: its variables, what its listeners logged, and the exceptions that were reported.</summary>
    private sealed class Scenario
    {
        public readonly Dictionary<string, object?> Vars = new();
        public readonly List<object?> Log = new();
        public readonly List<object?> Errors = new();
        public int LiveCallbacks;
    }

    /// <summary>
    /// Held only by a listener's function, so it is finalized when the library has freed that function: this is how the
    /// suite sees that the callback is gone.
    /// </summary>
    private sealed class CallbackProbe(Scenario scenario)
    {
        public CallbackProbe Counted()
        {
            Interlocked.Increment(ref scenario.LiveCallbacks);
            return this;
        }

        ~CallbackProbe() => Interlocked.Decrement(ref scenario.LiveCallbacks);
    }

    private delegate object? Operation(Scenario scenario, object? on, List<object?> args, JsonElement step);

    // -----------------------------------------------------------------------------------------------------------------
    // Values: the suite's JSON, and what the C# API takes
    // -----------------------------------------------------------------------------------------------------------------

    /// <summary>Plain JSON as .NET values: string, bool, double, null, list.</summary>
    private static object? Plain(JsonElement value) => value.ValueKind switch
    {
        JsonValueKind.Null => null,
        JsonValueKind.True => true,
        JsonValueKind.False => false,
        JsonValueKind.Number => value.GetDouble(),
        JsonValueKind.String => value.GetString(),
        JsonValueKind.Array => value.EnumerateArray().Select(Plain).ToList(),
        _ => value,
    };

    private static object? Resolve(Scenario scenario, JsonElement value)
    {
        if (value.ValueKind == JsonValueKind.String)
        {
            var text = value.GetString()!;
            return text.StartsWith('$') ? scenario.Vars[text] : text;
        }
        if (value.ValueKind == JsonValueKind.Object)
        {
            if (value.TryGetProperty("dict", out var name))
                return MakeDictionary(name.GetString()!, value);
            if (value.TryGetProperty("repeat", out var repeated))
                return string.Concat(Enumerable.Repeat(repeated.GetString()!, value.GetProperty("times").GetInt32()));
            if (value.TryGetProperty("utf16", out var units))
                return new string(units.EnumerateArray().Select(unit => (char)unit.GetInt32()).ToArray());
        }
        return Plain(value);
    }

    private static object MakeDictionary(string name, JsonElement fields)
    {
        bool Flag(string key) => fields.TryGetProperty(key, out var member) && member.GetBoolean();
        switch (name)
        {
            case "EventInit":
                return new EventInit { Bubbles = Flag("bubbles"), Cancelable = Flag("cancelable"), Composed = Flag("composed") };
            case "AddEventListenerOptions":
                var options = new AddEventListenerOptions { Capture = Flag("capture"), Once = Flag("once") };
                if (fields.TryGetProperty("passive", out var passive))
                    options.Passive = passive.GetBoolean();
                return options;
        }
        throw new InvalidOperationException("unknown dictionary " + name);
    }

    private static EventListener MakeListener(Scenario scenario, JsonElement actions)
    {
        var probe = new CallbackProbe(scenario).Counted();
        // The function holds the probe, so the probe lives exactly as long as the library keeps the function.
        return new EventListener(MakeCallback(scenario, actions, probe));
    }

    // In a method of its own so that nothing in the caller's frame keeps the callback reachable.
    [MethodImpl(MethodImplOptions.NoInlining)]
    private static Action<Event> MakeCallback(Scenario scenario, JsonElement actions, CallbackProbe probe)
    {
        var list = actions.EnumerateArray().Select(action => action.Clone()).ToList();
        return event_ =>
        {
            GC.KeepAlive(probe);
            foreach (var action in list)
            {
                if (action.TryGetProperty("log", out var what))
                {
                    switch (what.GetString())
                    {
                        case "type": scenario.Log.Add(event_.Type); break;
                        case "currentTargetIs":
                            scenario.Log.Add(event_.CurrentTarget!.Equals(scenario.Vars[action.GetProperty("var").GetString()!]));
                            break;
                        case "eventClass": scenario.Log.Add(event_.GetType().Name); break;
                        case "text": scenario.Log.Add(action.GetProperty("text").GetString()); break;
                    }
                }
                else if (action.TryGetProperty("keep", out var keep))
                {
                    scenario.Vars[keep.GetString()!] = event_;
                }
                else if (action.TryGetProperty("throw", out var message))
                {
                    throw new InvalidOperationException(message.GetString());
                }
                else if (action.TryGetProperty("appendChild", out var tag))
                {
                    var target = Node.Downcast(event_.CurrentTarget!)!;
                    var document = (Document)scenario.Vars[action.GetProperty("document").GetString()!]!;
                    target.AppendChild(document.CreateElement(tag.GetString()!));
                }
            }
        };
    }

    private static bool IsA(object? value, string name) => name switch
    {
        "EventTarget" => value is EventTarget,
        "Node" => value is Node,
        "Element" => value is Element,
        "Document" => value is Document,
        "Event" => value is Event,
        "EventListener" => value is EventListener,
        "DOMTokenList" => value is DOMTokenList,
        _ => throw new InvalidOperationException("unknown type " + name),
    };

    private static string Text(object? value) => (string)value!;

    private static AddEventListenerOptionsOrBool? UnionArgument(List<object?> args, int index)
    {
        if (index >= args.Count || args[index] is null)
            return null;
        if (args[index] is bool flag)
            return flag;
        if (args[index] is AddEventListenerOptions options)
            return options;
        throw new InvalidOperationException("not a union member: " + args[index]!.GetType());
    }

    // -----------------------------------------------------------------------------------------------------------------
    // The operations of the suite, with the C# API
    // -----------------------------------------------------------------------------------------------------------------

    private static readonly Dictionary<string, Operation> Operations = new()
    {
        ["Document.new"] = (s, on, a, step) => new Document(),
        ["Document.createElement"] = (s, on, a, step) => ((Document)on!).CreateElement(Text(a[0])),
        ["Node.nodeName"] = (s, on, a, step) => ((Node)on!).NodeName,
        ["Node.firstChild"] = (s, on, a, step) => ((Node)on!).FirstChild,
        ["Node.hasChildNodes"] = (s, on, a, step) => ((Node)on!).HasChildNodes(),
        ["Node.appendChild"] = (s, on, a, step) => ((Node)on!).AppendChild((Node)a[0]!),
        ["Element.tagName"] = (s, on, a, step) => ((Element)on!).TagName,
        ["Element.id"] = (s, on, a, step) => ((Element)on!).Id,
        ["Element.setId"] = (s, on, a, step) => { ((Element)on!).Id = Text(a[0]); return null; },
        ["Element.getAttribute"] = (s, on, a, step) => ((Element)on!).GetAttribute(Text(a[0])),
        ["Element.setAttribute"] = (s, on, a, step) => { ((Element)on!).SetAttribute(Text(a[0]), Text(a[1])); return null; },
        ["Element.classList"] = (s, on, a, step) => ((Element)on!).ClassList,
        ["DOMTokenList.add"] = (s, on, a, step) => { ((DOMTokenList)on!).Add(a.Select(Text).ToArray()); return null; },
        ["DOMTokenList.value"] = (s, on, a, step) => ((DOMTokenList)on!).Value,
        ["DOMTokenList.length"] = (s, on, a, step) => (double)((DOMTokenList)on!).Length,
        ["EventTarget.addEventListener"] = (s, on, a, step) =>
        {
            ((EventTarget)on!).AddEventListener(Text(a[0]), (EventListener?)a[1], UnionArgument(a, 2));
            return null;
        },
        ["EventTarget.dispatchEvent"] = (s, on, a, step) => ((EventTarget)on!).DispatchEvent((Event)a[0]!),
        ["Event.new"] = (s, on, a, step) => new Event((Document)a[0]!, Text(a[1]), a.Count > 2 ? (EventInit?)a[2] : null),
        ["Event.type"] = (s, on, a, step) => ((Event)on!).Type,
        ["Event.bubbles"] = (s, on, a, step) => ((Event)on!).Bubbles,
        ["Event.currentTarget"] = (s, on, a, step) => ((Event)on!).CurrentTarget,
        // The listener's actions are read from the step itself, not resolved like other arguments.
        ["EventListener.new"] = (s, on, a, step) => MakeListener(s, step.GetProperty("args")[0]),
        ["Node.downcast"] = (s, on, a, step) => Node.Downcast((EventTarget)a[0]!),
        ["Element.downcast"] = (s, on, a, step) => Element.Downcast((EventTarget)a[0]!),
        ["Document.downcast"] = (s, on, a, step) => Document.Downcast((EventTarget)a[0]!),
        ["sameObject"] = (s, on, a, step) => on is not null && on.Equals(a[0]),
        ["isA"] = (s, on, a, step) => IsA(on, Text(a[0])),
        ["liveObjects"] = (s, on, a, step) => (double)TestDouble.margen_testdouble_live_objects(),
        ["liveStrings"] = (s, on, a, step) => (double)TestDouble.margen_testdouble_live_strings(),
        ["liveCallbacks"] = (s, on, a, step) => (double)Volatile.Read(ref s.LiveCallbacks),
        ["pendingReleases"] = (s, on, a, step) => (double)TestDouble.margen_testdouble_pending_releases(),
        ["wrongThreadCalls"] = (s, on, a, step) => (double)TestDouble.margen_testdouble_wrong_thread_calls(),
        ["drainReleaseQueue"] = (s, on, a, step) => { Library.DrainReleaseQueue(); return null; },
        ["collect"] = (s, on, a, step) => { Collect(); return null; },
        ["abiVersion"] = (s, on, a, step) => (double)Library.AbiVersion,
        ["log"] = (s, on, a, step) => s.Log.ToList(),
        ["reportedErrors"] = (s, on, a, step) => s.Errors.ToList(),
        // These two take the name of a variable, not its value: see RunStep.
        ["release"] = (s, on, a, step) => null,
        ["dropOnOtherThread"] = (s, on, a, step) => null,
    };

    /// <summary>Operations whose result is a count that settles after garbage collection.</summary>
    private static readonly HashSet<string> Settles = new() { "liveObjects", "liveCallbacks" };

    /// <summary>
    /// Makes unreachable wrappers release their engine objects: the finalizer thread queues the releases, and the
    /// document thread (this one) runs them.
    /// </summary>
    private static void Collect()
    {
        GC.Collect();
        GC.WaitForPendingFinalizers();
        Library.DrainReleaseQueue();
        Thread.Sleep(2);
    }

    // -----------------------------------------------------------------------------------------------------------------
    // Running a case
    // -----------------------------------------------------------------------------------------------------------------

    private static bool Same(object? actual, object? expected)
    {
        if (actual is double || expected is double)
            return actual is double a && expected is double b && a == b;
        if (expected is List<object?> wanted)
            return actual is List<object?> got && got.Count == wanted.Count && got.Zip(wanted).All(pair => Same(pair.First, pair.Second));
        return Equals(actual, expected);
    }

    private static bool Matches(Scenario scenario, object? actual, JsonElement expected)
    {
        if (expected.ValueKind == JsonValueKind.Object && (expected.TryGetProperty("startsWith", out _) || expected.TryGetProperty("endsWith", out _)))
        {
            var prefix = expected.TryGetProperty("startsWith", out var start) ? start.GetString()! : "";
            var suffix = expected.TryGetProperty("endsWith", out var end) ? end.GetString()! : "";
            return actual is string text && text.StartsWith(prefix, StringComparison.Ordinal) && text.EndsWith(suffix, StringComparison.Ordinal);
        }
        return Same(actual, Resolve(scenario, expected));
    }

    private static string Describe(object? value) => value switch
    {
        null => "null",
        string text => "\"" + text + "\"",
        List<object?> list => "[" + string.Join(", ", list.Select(Describe)) + "]",
        _ => Convert.ToString(value, System.Globalization.CultureInfo.InvariantCulture) ?? "?",
    };

    private static void CheckThrown(string op, JsonElement expected, Exception thrown)
    {
        if (thrown is not DomException error)
            throw new InvalidOperationException($"{op} failed with {thrown.GetType().Name}: {thrown.Message}, which is not a DomException");
        foreach (var member in expected.EnumerateObject())
        {
            object? actual = member.Name switch
            {
                "kind" => "DomException",
                "name" => error.Name,
                "code" => (double)error.Code,
                "message" => error.DomMessage,
                _ => throw new InvalidOperationException("unknown error field " + member.Name),
            };
            if (!Same(actual, Plain(member.Value)))
                throw new InvalidOperationException($"{op}: the error's {member.Name} is {Describe(actual)}, expected {Describe(Plain(member.Value))}");
        }
    }

    [MethodImpl(MethodImplOptions.NoInlining)]
    private static void RunStep(Scenario scenario, JsonElement step)
    {
        var op = step.GetProperty("op").GetString()!;
        switch (op)
        {
            case "release":
                scenario.Vars.Remove(step.GetProperty("var").GetString()!);
                Collect();
                return;
            case "dropOnOtherThread":
                // The wrapper is only reachable through the dropped variable; its finalizer runs on the finalizer
                // thread, which must queue the release. Wait until it has.
                scenario.Vars.Remove(step.GetProperty("var").GetString()!);
                for (var attempt = 0; attempt < 200 && TestDouble.margen_testdouble_pending_releases() == 0; attempt++)
                {
                    GC.Collect();
                    GC.WaitForPendingFinalizers();
                    Thread.Sleep(5);
                }
                return;
        }
        var operation = Operations[op];
        var receiver = step.TryGetProperty("on", out var onName) ? scenario.Vars[onName.GetString()!] : null;
        var args = new List<object?>();
        if (step.TryGetProperty("args", out var rawArgs) && op != "EventListener.new")
            args.AddRange(rawArgs.EnumerateArray().Select(arg => Resolve(scenario, arg)));
        if (step.TryGetProperty("throws", out var expectedError))
        {
            try
            {
                operation(scenario, receiver, args, step);
            }
            catch (Exception thrown)
            {
                CheckThrown(op, expectedError, thrown);
                return;
            }
            throw new InvalidOperationException(op + " did not fail");
        }
        var result = operation(scenario, receiver, args, step);
        if (step.TryGetProperty("is", out var expected))
        {
            if (Settles.Contains(op))
            {
                var wanted = Resolve(scenario, expected);
                for (var attempt = 0; attempt < 200 && !Same(result, wanted); attempt++)
                {
                    Collect();
                    result = operation(scenario, receiver, args, step);
                }
            }
            if (!Matches(scenario, result, expected))
                throw new InvalidOperationException($"{op}: got {Describe(result)}, expected {expected.GetRawText()}");
        }
        if (step.TryGetProperty("as", out var name))
            scenario.Vars[name.GetString()!] = result;
    }

    private static int SettleLive(int expected)
    {
        var live = TestDouble.margen_testdouble_live_objects();
        for (var attempt = 0; attempt < 200 && live != expected; attempt++)
        {
            Collect();
            live = TestDouble.margen_testdouble_live_objects();
        }
        return live;
    }

    /// <summary>Runs one case on the document thread. Returns null on success, or what went wrong.</summary>
    [MethodImpl(MethodImplOptions.NoInlining)]
    private static string? RunCase(JsonElement testCase)
    {
        var scenario = new Scenario();
        string? failure = null;
        DocumentThread.Run(() =>
        {
            var live = SettleLive(0);
            if (live != 0)
            {
                failure = $"{live} objects left over from an earlier case";
                return;
            }
            var previousHandler = Library.CallbackExceptionHandler;
            Library.CallbackExceptionHandler = error => scenario.Errors.Add(error.Message);
            try
            {
                var index = 0;
                foreach (var step in testCase.GetProperty("steps").EnumerateArray())
                {
                    index++;
                    try
                    {
                        RunStep(scenario, step);
                    }
                    catch (Exception error)
                    {
                        failure = $"step {index} ({step.GetRawText()}): {error.Message}";
                        return;
                    }
                }
                scenario.Vars.Clear();
                var left = SettleLive(0);
                if (left != 0)
                    failure = $"{left} engine objects leaked";
                else if (TestDouble.margen_testdouble_live_strings() != 0)
                    failure = "strings leaked";
                else if (TestDouble.margen_testdouble_wrong_thread_calls() != 0)
                    failure = "calls were made off the document thread";
            }
            finally
            {
                Library.CallbackExceptionHandler = previousHandler;
                scenario.Vars.Clear();
            }
        });
        return failure;
    }

    private static string FindConformanceDirectory()
    {
        for (var directory = new DirectoryInfo(AppContext.BaseDirectory); directory is not null; directory = directory.Parent)
        {
            var candidate = Path.Combine(directory.FullName, "conformance", "cases.json");
            if (File.Exists(candidate))
                return Path.GetDirectoryName(candidate)!;
        }
        throw new FileNotFoundException("bindings/conformance/cases.json was not found above " + AppContext.BaseDirectory);
    }

    [Fact]
    public void TheSharedConformanceSuite()
    {
        var directory = FindConformanceDirectory();
        using var document = JsonDocument.Parse(File.ReadAllText(Path.Combine(directory, "cases.json")));
        var lines = new List<string>();
        var failed = new List<string>();
        foreach (var testCase in document.RootElement.GetProperty("cases").EnumerateArray())
        {
            var id = testCase.GetProperty("id").GetString()!;
            if (testCase.TryGetProperty("notApplicable", out var skipped) && skipped.TryGetProperty(Language, out var reason))
            {
                lines.Add($"na {id} {reason.GetString()}");
                continue;
            }
            var failure = RunCase(testCase);
            if (failure is null)
            {
                lines.Add("ok " + id);
            }
            else
            {
                var firstLine = failure.Split('\n')[0];
                lines.Add($"not ok {id} {firstLine}");
                failed.Add($"{id}: {failure}");
            }
        }
        var report = Environment.GetEnvironmentVariable("MARGEN_CONFORMANCE_REPORT");
        if (string.IsNullOrEmpty(report))
            report = Path.Combine(directory, "..", "csharp", "build", "conformance.txt");
        Directory.CreateDirectory(Path.GetDirectoryName(Path.GetFullPath(report))!);
        File.WriteAllText(report, string.Join("\n", lines) + "\n", new UTF8Encoding(false));
        Assert.True(failed.Count == 0, string.Join("\n", failed));
    }
}
