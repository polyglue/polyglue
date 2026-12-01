#nullable enable

using System.Runtime.CompilerServices;
using System.Runtime.InteropServices;

namespace PolyGlue;

// The entry points of the native C# bridge, linked into the same native library as the generated glue.
internal static unsafe partial class PolyGlueBridge
{
    internal const uint Abi = 1;

    [LibraryImport(PolyGlueLibrary.Name, EntryPoint = "polyglue_csharp_abi")]
    [UnmanagedCallConv(CallConvs = new[] { typeof(CallConvCdecl) })]
    internal static partial uint NativeAbi();

    [LibraryImport(PolyGlueLibrary.Name, EntryPoint = "polyglue_csharp_attach")]
    [UnmanagedCallConv(CallConvs = new[] { typeof(CallConvCdecl) })]
    internal static partial uint Attach(delegate* unmanaged[Cdecl]<nint, uint, ulong*, nint, ulong*, nint, uint> dispatch, delegate* unmanaged[Cdecl]<nint, void> release, delegate* unmanaged[Cdecl]<nint, void> ready);

    [LibraryImport(PolyGlueLibrary.Name, EntryPoint = "polyglue_csharp_provider_release")]
    [UnmanagedCallConv(CallConvs = new[] { typeof(CallConvCdecl) })]
    internal static partial uint ProviderRelease(PolyGlueToken* owner);

    [LibraryImport(PolyGlueLibrary.Name, EntryPoint = "polyglue_csharp_provider_retain")]
    [UnmanagedCallConv(CallConvs = new[] { typeof(CallConvCdecl) })]
    internal static partial uint ProviderRetain(PolyGlueToken* borrowed, PolyGlueToken* retained);

    [LibraryImport(PolyGlueLibrary.Name, EntryPoint = "polyglue_csharp_values_create")]
    [UnmanagedCallConv(CallConvs = new[] { typeof(CallConvCdecl) })]
    internal static partial nint ValuesCreate(uint count);

    [LibraryImport(PolyGlueLibrary.Name, EntryPoint = "polyglue_csharp_values_release")]
    [UnmanagedCallConv(CallConvs = new[] { typeof(CallConvCdecl) })]
    internal static partial void ValuesRelease(nint values);

    [LibraryImport(PolyGlueLibrary.Name, EntryPoint = "polyglue_csharp_values_allocate")]
    [UnmanagedCallConv(CallConvs = new[] { typeof(CallConvCdecl) })]
    internal static partial uint ValuesAllocate(nint values, uint index, ulong size, PolyGlueBytesView* output);

    [LibraryImport(PolyGlueLibrary.Name, EntryPoint = "polyglue_csharp_values_read")]
    [UnmanagedCallConv(CallConvs = new[] { typeof(CallConvCdecl) })]
    internal static partial uint ValuesRead(nint values, uint index, PolyGlueBytesView* output);

    [LibraryImport(PolyGlueLibrary.Name, EntryPoint = "polyglue_csharp_error_message")]
    [UnmanagedCallConv(CallConvs = new[] { typeof(CallConvCdecl) })]
    internal static partial uint ErrorMessage(nint details, PolyGlueBytesView* message);

    [LibraryImport(PolyGlueLibrary.Name, EntryPoint = "polyglue_csharp_error_release")]
    [UnmanagedCallConv(CallConvs = new[] { typeof(CallConvCdecl) })]
    internal static partial void ErrorRelease(nint details);

    [LibraryImport(PolyGlueLibrary.Name, EntryPoint = "polyglue_csharp_async_watch")]
    [UnmanagedCallConv(CallConvs = new[] { typeof(CallConvCdecl) })]
    internal static partial uint AsyncWatch(PolyGlueToken* operation, nint key);

    [LibraryImport(PolyGlueLibrary.Name, EntryPoint = "polyglue_csharp_async_cancel")]
    [UnmanagedCallConv(CallConvs = new[] { typeof(CallConvCdecl) })]
    internal static partial uint AsyncCancel(PolyGlueToken* operation);

    [LibraryImport(PolyGlueLibrary.Name, EntryPoint = "polyglue_csharp_async_release")]
    [UnmanagedCallConv(CallConvs = new[] { typeof(CallConvCdecl) })]
    internal static partial uint AsyncRelease(PolyGlueToken* operation);
}
