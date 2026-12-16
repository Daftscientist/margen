// The C ABI's runtime functions and types (docs/BINDINGS.md, sections 2, 3, 9 and 18): what every interface uses.

using System;
using System.Reflection;
using System.Runtime.CompilerServices;
using System.Runtime.InteropServices;

namespace Margen;

/// <summary><c>margen_str</c>: a borrowed UTF-8 string with its length. <c>Data</c> is NULL for null.</summary>
[StructLayout(LayoutKind.Sequential)]
internal unsafe struct MargenStr
{
    public byte* Data;
    public nuint Len;
}

/// <summary><c>margen_string</c>: an owned UTF-8 string returned by the engine. Free it with <c>margen_string_free</c>.</summary>
[StructLayout(LayoutKind.Sequential)]
internal unsafe struct MargenString
{
    public byte* Data;
    public nuint Len;
}

/// <summary><c>margen_str_slice</c>: a borrowed list of strings.</summary>
[StructLayout(LayoutKind.Sequential)]
internal unsafe struct MargenStrSlice
{
    public MargenStr* Items;
    public nuint Len;
}

internal static unsafe class Native
{
    /// <summary>The name P/Invoke looks up: <c>libmargen.so</c>, <c>libmargen.dylib</c> or <c>margen.dll</c>.</summary>
    internal const string Library = "margen";

    /// <summary>Set by <see cref="Margen.Library.Load"/>; takes precedence over the environment.</summary>
    internal static string? ExplicitPath;

    [ModuleInitializer]
    internal static void RegisterResolver() => NativeLibrary.SetDllImportResolver(typeof(Native).Assembly, Resolve);

    // Lets a program name the library file: Library.Load(path), or the environment variable MARGEN_LIBRARY. Without
    // either, the platform's usual search for "margen" applies.
    private static IntPtr Resolve(string name, Assembly assembly, DllImportSearchPath? searchPath)
    {
        if (name != Library)
            return IntPtr.Zero;
        var chosen = ExplicitPath ?? Environment.GetEnvironmentVariable("MARGEN_LIBRARY");
        return string.IsNullOrEmpty(chosen) ? IntPtr.Zero : NativeLibrary.Load(chosen);
    }

    /// <summary>The address of a function of the library, for the places that hand a function to the engine.</summary>
    internal static IntPtr Export(string name)
        => NativeLibrary.GetExport(NativeLibrary.Load(Library, typeof(Native).Assembly, null), name);

    [DllImport(Library, CallingConvention = CallingConvention.Cdecl)]
    internal static extern int margen_abi_version();

    [DllImport(Library, CallingConvention = CallingConvention.Cdecl)]
    internal static extern void margen_string_free(MargenString value);

    [DllImport(Library, CallingConvention = CallingConvention.Cdecl)]
    internal static extern MargenString margen_last_error_name();

    [DllImport(Library, CallingConvention = CallingConvention.Cdecl)]
    internal static extern MargenString margen_last_error_message();

    [DllImport(Library, CallingConvention = CallingConvention.Cdecl)]
    internal static extern void margen_release_later(IntPtr handle, IntPtr release);

    [DllImport(Library, CallingConvention = CallingConvention.Cdecl)]
    internal static extern void margen_drain_release_queue();
}
