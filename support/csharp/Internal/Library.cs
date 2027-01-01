#nullable enable

using System;
using System.Collections.Concurrent;
using System.IO;
using System.Runtime.InteropServices;

namespace PolyGlue.Internal;

// The app binary, which the first call opens. A file in the native folder next to the assembly comes first, because on Windows an app assembly can have the same file name. Otherwise the search follows the platform loader.
internal static class Library
{
    private static readonly ConcurrentDictionary<string, nint> Functions = new();
    private static readonly nint Handle = Open();

    internal static bool IsOpen => Handle != 0;

    // A function that the bridge of a module exports.
    internal static nint Function(string name)
    {
        return Functions.GetOrAdd(name, static name => NativeLibrary.GetExport(Handle, name));
    }

    private static nint Open()
    {
        var assembly = typeof(Library).Assembly;
        var path = Path.Combine(AppContext.BaseDirectory, "native", Binary.File);

        if (!File.Exists(path))
        {
            return NativeLibrary.TryLoad(Binary.Name, assembly, null, out var found) ? found : 0;
        }

        if (!NativeLibrary.TryLoad(path, out var handle))
        {
            return 0;
        }

        // The declared functions name the binary without its folder, so they resolve to the file that is open already.
        NativeLibrary.SetDllImportResolver(assembly, (name, _, _) => name == Binary.Name ? handle : 0);
        return handle;
    }
}
