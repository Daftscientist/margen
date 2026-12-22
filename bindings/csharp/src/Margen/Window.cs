// The Window: a browser window without the browser (margen/window.h). Hand-written, not generated. This package makes the
// empty window with the default settings; it gives a program its Document, as `window.document` does on the web.

using System;
using System.Runtime.InteropServices;

namespace Margen;

internal static unsafe class WindowNative
{
    [DllImport(Native.Library, CallingConvention = CallingConvention.Cdecl)]
    internal static extern int margen_window_new(IntPtr init, out IntPtr result);

    [DllImport(Native.Library, CallingConvention = CallingConvention.Cdecl)]
    internal static extern IntPtr margen_window_document(IntPtr self);
}

/// <summary>
/// A window: the content, the settings and the engines that a document lives in. Any thread may use a window and
/// everything it makes (docs/BINDINGS.md, section 18). A document outlives the window that made it, so a program may keep
/// the document and let the window go.
/// </summary>
public sealed unsafe class Window : MargenObject
{
    private static readonly IntPtr ReleaseFunction = Native.Export("margen_window_release");

    /// <summary>Makes an empty window with the default settings.</summary>
    public Window() : base(Construct(), ReleaseFunction)
    {
    }

    private static IntPtr Construct()
    {
        Runtime.EnsureInitialized();
        Runtime.Check(WindowNative.margen_window_new(IntPtr.Zero, out var result));
        return result;
    }

    /// <summary><c>window.document</c>: the window's document.</summary>
    public Document Document
    {
        get
        {
            var document = WindowNative.margen_window_document(Handle);
            GC.KeepAlive(this); // or the finalizer could release the window while the call is using it
            return Document.Wrap(document)!;
        }
    }
}
