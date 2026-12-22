// The runtime layer under the generated code: loading the library, strings, handles, errors and callbacks.
// Nothing here is specific to one interface. It implements, for C#, the rules of docs/BINDINGS.md:
//   - strings are UTF-8 with an explicit length, in both directions (section 3);
//   - every object owns one reference and releases it exactly once (section 2);
//   - a failing call returns a status, and the message is read right after it (section 9);
//   - a callback is a function pointer plus user data that the engine frees once (section 8);
//   - any thread may call anything: the library hands a call from another thread to the engine's thread and the caller
//     waits, so a wrapper is released on whichever thread drops it, finalizer thread included (section 18).

using System;
using System.Collections.Concurrent;
using System.Collections.Generic;
using System.Runtime.CompilerServices;
using System.Runtime.InteropServices;
using System.Text;
using System.Threading;
using System.Threading.Tasks;

namespace Margen;

/// <summary>Loading the library and the rules that go with it.</summary>
public static class Library
{
    /// <summary>The version of the C ABI these bindings were written for. The library's <c>margen_abi_version()</c> must equal it.</summary>
    public const int AbiVersion = 1;

    /// <summary>
    /// Names the library file. Call it before the first use; without it the environment variable
    /// <c>MARGEN_LIBRARY</c> is used, then the platform's usual search for <c>margen</c>.
    /// </summary>
    public static void Load(string path) => Native.ExplicitPath = path;

    /// <summary>
    /// Loads the library and checks its ABI version. Called for you on first use; call it yourself to find out early
    /// that the library is missing. Any thread may call anything afterwards: the engine runs on a thread of its own, a
    /// call from another thread is handed to it and the caller waits a few microseconds, and a wrapper is released on
    /// whichever thread drops it, the finalizer thread included (docs/BINDINGS.md, section 18).
    /// </summary>
    public static void Initialize() => Runtime.EnsureInitialized();

    /// <summary>
    /// Runs the releases that were queued with <c>margen_release_later</c>. These bindings never queue one, so a program
    /// has no need to call this; it is here for a program that mixes them with native code that does.
    /// </summary>
    public static void DrainReleaseQueue() => Native.margen_drain_release_queue();

    /// <summary>
    /// Runs <paramref name="call"/> on a thread of the library's own and completes the task with its result, so the
    /// caller (a UI thread, a request handler) does not wait for the engine. Calls started this way run one at a time,
    /// in the order they were started; a listener the call causes runs on that thread. Every generated operation has an
    /// <c>Async</c> variant that is this around the synchronous call; use this for anything else, or to run several
    /// calls in one task. An exception thrown by the call faults the task.
    /// </summary>
    public static Task<T> RunAsync<T>(Func<T> call)
    {
        ArgumentNullException.ThrowIfNull(call);
        Runtime.EnsureInitialized();
        return AsyncCalls.Enqueue(call);
    }

    /// <summary>The same for a call that returns nothing.</summary>
    public static Task RunAsync(Action call)
    {
        ArgumentNullException.ThrowIfNull(call);
        Runtime.EnsureInitialized();
        return AsyncCalls.Enqueue(() =>
        {
            call();
            return true;
        });
    }

    /// <summary>
    /// Where exceptions thrown by callbacks go. An exception must not unwind into the engine. As on the web, where an
    /// exception in a listener is reported and the other listeners still run, it is reported here and dispatch goes on.
    /// The default prints it to standard error.
    /// </summary>
    public static Action<Exception> CallbackExceptionHandler { get; set; } =
        exception => Console.Error.WriteLine("margen: exception in a callback: " + exception);

    internal static void ReportCallbackException(Exception exception)
    {
        try
        {
            CallbackExceptionHandler(exception);
        }
        catch
        {
            // The handler itself failed. Nothing may escape into the engine.
        }
    }
}

internal static unsafe class Runtime
{
    private static readonly object InitializationLock = new();
    private static volatile bool _initialized;

    internal static void EnsureInitialized()
    {
        if (_initialized)
            return;
        lock (InitializationLock)
        {
            if (_initialized)
                return;
            var version = Native.margen_abi_version();
            if (version != Library.AbiVersion)
                throw new InvalidOperationException(
                    $"the Margen library has ABI version {version}, these C# bindings need {Library.AbiVersion}");
            _initialized = true;
        }
    }

    /// <summary>Converts an owned string to a .NET string and frees it. A null string is "".</summary>
    internal static string TakeString(MargenString value)
    {
        if (value.Data == null)
            return "";
        try
        {
            return Encoding.UTF8.GetString(value.Data, checked((int)value.Len));
        }
        finally
        {
            Native.margen_string_free(value);
        }
    }

    internal static string? TakeNullableString(MargenString value)
        => value.Data == null ? null : TakeString(value);

    /// <summary>Throws the matching exception for a failed call. Call it straight after the call: the message is the last error of this thread.</summary>
    internal static void Check(int status)
    {
        if (status == 0)
            return;
        var name = TakeString(Native.margen_last_error_name());
        var message = TakeString(Native.margen_last_error_message());
        throw DomException.For(status, name, message);
    }

    /// <summary>Passed to every <c>*_new</c> that takes a callback: drops the <see cref="GCHandle"/> that held the delegate.</summary>
    [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
    internal static void FreeUserData(IntPtr userData)
    {
        try
        {
            GCHandle.FromIntPtr(userData).Free();
        }
        catch
        {
            // Never unwind into the engine.
        }
    }
}

/// <summary>
/// The queue behind <see cref="Library.RunAsync{T}"/>: one background thread that runs the calls in the order they were
/// started. One thread, because the engine runs one call at a time anyway and the order a program starts calls in is the
/// order it expects them to happen in; the thread starts with the first call.
/// </summary>
internal static class AsyncCalls
{
    private static readonly BlockingCollection<Action> Work = new();
    private static readonly object StartLock = new();
    private static Thread? _worker;

    internal static Task<T> Enqueue<T>(Func<T> call)
    {
        // The continuation of an awaiting caller must not run on the worker: it could block the queue.
        var source = new TaskCompletionSource<T>(TaskCreationOptions.RunContinuationsAsynchronously);
        Start();
        Work.Add(() =>
        {
            try
            {
                source.SetResult(call());
            }
            catch (Exception exception)
            {
                source.SetException(exception);
            }
        });
        return source.Task;
    }

    // A method of its own, so that nothing the call captured stays reachable from this thread's stack while it waits for
    // the next one (a debug build keeps a local alive until its method ends, and an engine object that a stale
    // reference keeps alive is never released).
    [MethodImpl(MethodImplOptions.NoInlining)]
    private static void RunNext() => Work.Take()();

    private static void Start()
    {
        if (_worker is not null)
            return;
        lock (StartLock)
        {
            if (_worker is not null)
                return;
            var worker = new Thread(() =>
            {
                while (true)
                    RunNext();
            })
            { IsBackground = true, Name = "margen async calls" };
            worker.Start();
            _worker = worker;
        }
    }
}

/// <summary>
/// Memory that lives for one call: converted strings and the structs that point to them. Dispose it when the call has
/// returned (<c>using var arena = new Arena();</c>).
/// </summary>
internal sealed unsafe class Arena : IDisposable
{
    private readonly List<IntPtr> _blocks = new();

    internal Arena() => Runtime.EnsureInitialized();

    /// <summary>Zeroed memory.</summary>
    internal byte* AllocBytes(nuint size)
    {
        var block = NativeMemory.AllocZeroed(size == 0 ? 1 : size);
        _blocks.Add((IntPtr)block);
        return (byte*)block;
    }

    internal T* Alloc<T>() where T : unmanaged => (T*)AllocBytes((nuint)sizeof(T));

    /// <summary>
    /// Copies a string as UTF-8 (a lone surrogate becomes U+FFFD, as <see cref="Encoding.UTF8"/> does). The copy is one byte
    /// longer than the text so that the empty string has an address, because a NULL address means null. Null is null.
    /// </summary>
    internal MargenStr Str(string? value)
    {
        if (value is null)
            return default;
        var length = Encoding.UTF8.GetByteCount(value);
        var block = AllocBytes((nuint)length + 1);
        Encoding.UTF8.GetBytes(value, new Span<byte>(block, length));
        return new MargenStr { Data = block, Len = (nuint)length };
    }

    internal MargenStrSlice StrSlice(string[] values)
    {
        ArgumentNullException.ThrowIfNull(values);
        var items = (MargenStr*)AllocBytes((nuint)(sizeof(MargenStr) * values.Length));
        for (var i = 0; i < values.Length; i++)
            items[i] = Str(values[i]);
        return new MargenStrSlice { Items = items, Len = (nuint)values.Length };
    }

    public void Dispose()
    {
        foreach (var block in _blocks)
            NativeMemory.Free((void*)block);
        _blocks.Clear();
    }
}

/// <summary>
/// Base class of every interface wrapper: owns one reference to an engine object.
/// </summary>
/// <remarks>
/// Subclasses are generated, one per interface. C#'s inheritance mirrors the IDL's: an <c>Element</c> is a
/// <c>Node</c> is an <c>EventTarget</c>, and since every handle of one object holds the same address
/// (docs/BINDINGS.md, section 12) an <c>Element</c> can be passed anywhere a <c>Node</c> is expected without conversion.
/// The reference is dropped by <see cref="Dispose"/>, or when the garbage collector finalizes the wrapper. Either way the
/// release is a call like any other: it runs on whichever thread drops the wrapper, which waits for the engine's thread.
/// </remarks>
public abstract unsafe class MargenObject : IDisposable
{
    private IntPtr _handle;
    private readonly IntPtr _release;

    internal MargenObject(IntPtr handle, IntPtr release)
    {
        _handle = handle;
        _release = release;
    }

    /// <summary>The engine handle. Throws once the object is disposed.</summary>
    internal IntPtr Handle => _handle != IntPtr.Zero ? _handle : throw new ObjectDisposedException(GetType().Name);

    /// <summary>Drops the reference now, on any thread; the object cannot be used afterwards.</summary>
    public void Dispose()
    {
        Release();
        GC.SuppressFinalize(this);
    }

    ~MargenObject() => Release();

    private void Release()
    {
        var handle = Interlocked.Exchange(ref _handle, IntPtr.Zero);
        if (handle == IntPtr.Zero)
            return;
        ((delegate* unmanaged[Cdecl]<IntPtr, void>)_release)(handle);
    }

    /// <summary>Two wrappers are equal when they name the same engine object.</summary>
    public override bool Equals(object? obj)
        => obj is MargenObject other && _handle != IntPtr.Zero && other._handle == _handle;

    public override int GetHashCode() => _handle.GetHashCode();
}
