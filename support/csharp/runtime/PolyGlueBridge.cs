#nullable enable

using System.Runtime.CompilerServices;
using System.Runtime.InteropServices;

namespace PolyGlue;

// The entry points of the native C# bridge, linked into the same native library as the generated glue.
internal static unsafe partial class PolyGlueBridge
{
    internal const uint Abi = 12;

    [LibraryImport(PolyGlueBinary.Name, EntryPoint = "polyglue_csharp_abi")]
    [UnmanagedCallConv(CallConvs = new[] { typeof(CallConvCdecl) })]
    internal static partial uint NativeAbi();

    [LibraryImport(PolyGlueBinary.Name, EntryPoint = "polyglue_csharp_attach")]
    [UnmanagedCallConv(CallConvs = new[] { typeof(CallConvCdecl) })]
    internal static partial uint Attach(delegate* unmanaged[Cdecl]<nint, uint, ulong*, nint, ulong*, nint, uint> dispatch, delegate* unmanaged[Cdecl]<nint, uint, ulong*, nint, nint, ulong*, nint, uint> start, delegate* unmanaged[Cdecl]<nint, void> release, delegate* unmanaged[Cdecl]<nint, void> ready, delegate* unmanaged[Cdecl]<nint, void> signal, delegate* unmanaged[Cdecl]<byte*, nuint, nint, uint> create);

    [LibraryImport(PolyGlueBinary.Name, EntryPoint = "polyglue_csharp_detach")]
    [UnmanagedCallConv(CallConvs = new[] { typeof(CallConvCdecl) })]
    internal static partial uint Detach(ulong timeoutMilliseconds);

    [LibraryImport(PolyGlueBinary.Name, EntryPoint = "polyglue_csharp_hold")]
    [UnmanagedCallConv(CallConvs = new[] { typeof(CallConvCdecl) })]
    internal static partial uint Hold(PolyGlueToken* ticket);

    [LibraryImport(PolyGlueBinary.Name, EntryPoint = "polyglue_csharp_job_finish")]
    [UnmanagedCallConv(CallConvs = new[] { typeof(CallConvCdecl) })]
    internal static partial uint JobFinish(nint job, uint status);

    [LibraryImport(PolyGlueBinary.Name, EntryPoint = "polyglue_csharp_job_watch")]
    [UnmanagedCallConv(CallConvs = new[] { typeof(CallConvCdecl) })]
    internal static partial uint JobWatch(nint job, nint key);

    [LibraryImport(PolyGlueBinary.Name, EntryPoint = "polyglue_csharp_provider_release")]
    [UnmanagedCallConv(CallConvs = new[] { typeof(CallConvCdecl) })]
    internal static partial uint ProviderRelease(PolyGlueToken* owner);

    [LibraryImport(PolyGlueBinary.Name, EntryPoint = "polyglue_csharp_provider_retain")]
    [UnmanagedCallConv(CallConvs = new[] { typeof(CallConvCdecl) })]
    internal static partial uint ProviderRetain(PolyGlueToken* borrowed, PolyGlueToken* retained);

    [LibraryImport(PolyGlueBinary.Name, EntryPoint = "polyglue_csharp_data_allocate")]
    [UnmanagedCallConv(CallConvs = new[] { typeof(CallConvCdecl) })]
    internal static partial uint DataAllocate(ulong size, PolyGlueToken* owner);

    [LibraryImport(PolyGlueBinary.Name, EntryPoint = "polyglue_csharp_data_copy")]
    [UnmanagedCallConv(CallConvs = new[] { typeof(CallConvCdecl) })]
    internal static partial uint DataCopy(byte* data, ulong size, PolyGlueToken* owner);

    [LibraryImport(PolyGlueBinary.Name, EntryPoint = "polyglue_csharp_data_size")]
    [UnmanagedCallConv(CallConvs = new[] { typeof(CallConvCdecl) })]
    internal static partial uint DataSize(PolyGlueToken* owner, ulong* size);

    [LibraryImport(PolyGlueBinary.Name, EntryPoint = "polyglue_csharp_data_slice")]
    [UnmanagedCallConv(CallConvs = new[] { typeof(CallConvCdecl) })]
    internal static partial uint DataSlice(PolyGlueToken* owner, ulong offset, ulong length, PolyGlueToken* slice);

    [LibraryImport(PolyGlueBinary.Name, EntryPoint = "polyglue_csharp_data_read")]
    [UnmanagedCallConv(CallConvs = new[] { typeof(CallConvCdecl) })]
    internal static partial uint DataRead(PolyGlueToken* owner, byte* destination, ulong size);

    [LibraryImport(PolyGlueBinary.Name, EntryPoint = "polyglue_csharp_data_write")]
    [UnmanagedCallConv(CallConvs = new[] { typeof(CallConvCdecl) })]
    internal static partial uint DataWrite(PolyGlueToken* owner, ulong offset, byte* source, ulong size);

    [LibraryImport(PolyGlueBinary.Name, EntryPoint = "polyglue_csharp_data_retain")]
    [UnmanagedCallConv(CallConvs = new[] { typeof(CallConvCdecl) })]
    internal static partial uint DataRetain(PolyGlueToken* borrowed, PolyGlueToken* retained);

    [LibraryImport(PolyGlueBinary.Name, EntryPoint = "polyglue_csharp_data_release")]
    [UnmanagedCallConv(CallConvs = new[] { typeof(CallConvCdecl) })]
    internal static partial uint DataRelease(PolyGlueToken* owner);

    [LibraryImport(PolyGlueBinary.Name, EntryPoint = "polyglue_csharp_weak_weaken")]
    [UnmanagedCallConv(CallConvs = new[] { typeof(CallConvCdecl) })]
    internal static partial uint WeakWeaken(PolyGlueToken* owner, PolyGlueToken* weak);

    [LibraryImport(PolyGlueBinary.Name, EntryPoint = "polyglue_csharp_weak_upgrade")]
    [UnmanagedCallConv(CallConvs = new[] { typeof(CallConvCdecl) })]
    internal static partial uint WeakUpgrade(PolyGlueToken* weak, PolyGlueToken* owner, uint* present);

    [LibraryImport(PolyGlueBinary.Name, EntryPoint = "polyglue_csharp_weak_retain")]
    [UnmanagedCallConv(CallConvs = new[] { typeof(CallConvCdecl) })]
    internal static partial uint WeakRetain(PolyGlueToken* weak, PolyGlueToken* retained);

    [LibraryImport(PolyGlueBinary.Name, EntryPoint = "polyglue_csharp_weak_release")]
    [UnmanagedCallConv(CallConvs = new[] { typeof(CallConvCdecl) })]
    internal static partial uint WeakRelease(PolyGlueToken* weak);

    [LibraryImport(PolyGlueBinary.Name, EntryPoint = "polyglue_csharp_data_copy_count")]
    [UnmanagedCallConv(CallConvs = new[] { typeof(CallConvCdecl) })]
    internal static partial void DataCopyCount(ulong* copies, ulong* bytes);

    [LibraryImport(PolyGlueBinary.Name, EntryPoint = "polyglue_csharp_stream_subscribe")]
    [UnmanagedCallConv(CallConvs = new[] { typeof(CallConvCdecl) })]
    internal static partial uint StreamSubscribe(PolyGlueToken* ticket);

    [LibraryImport(PolyGlueBinary.Name, EntryPoint = "polyglue_csharp_stream_request")]
    [UnmanagedCallConv(CallConvs = new[] { typeof(CallConvCdecl) })]
    internal static partial uint StreamRequest(PolyGlueToken* subscription, ulong count);

    [LibraryImport(PolyGlueBinary.Name, EntryPoint = "polyglue_csharp_stream_watch")]
    [UnmanagedCallConv(CallConvs = new[] { typeof(CallConvCdecl) })]
    internal static partial uint StreamWatch(PolyGlueToken* subscription, nint key);

    [LibraryImport(PolyGlueBinary.Name, EntryPoint = "polyglue_csharp_stream_cancel")]
    [UnmanagedCallConv(CallConvs = new[] { typeof(CallConvCdecl) })]
    internal static partial uint StreamCancel(PolyGlueToken* subscription);

    [LibraryImport(PolyGlueBinary.Name, EntryPoint = "polyglue_csharp_stream_release")]
    [UnmanagedCallConv(CallConvs = new[] { typeof(CallConvCdecl) })]
    internal static partial uint StreamRelease(PolyGlueToken* ticket);

    [LibraryImport(PolyGlueBinary.Name, EntryPoint = "polyglue_csharp_stream_create")]
    [UnmanagedCallConv(CallConvs = new[] { typeof(CallConvCdecl) })]
    internal static partial uint StreamCreate(uint capacity, PolyGlueToken* producer, PolyGlueToken* source);

    [LibraryImport(PolyGlueBinary.Name, EntryPoint = "polyglue_csharp_stream_producer_watch")]
    [UnmanagedCallConv(CallConvs = new[] { typeof(CallConvCdecl) })]
    internal static partial uint StreamProducerWatch(PolyGlueToken* producer, nint key);

    [LibraryImport(PolyGlueBinary.Name, EntryPoint = "polyglue_csharp_stream_producer_cancel_watch")]
    [UnmanagedCallConv(CallConvs = new[] { typeof(CallConvCdecl) })]
    internal static partial uint StreamProducerCancelWatch(PolyGlueToken* producer, nint key);

    [LibraryImport(PolyGlueBinary.Name, EntryPoint = "polyglue_csharp_stream_end")]
    [UnmanagedCallConv(CallConvs = new[] { typeof(CallConvCdecl) })]
    internal static partial uint StreamEnd(PolyGlueToken* producer, uint status);

    [LibraryImport(PolyGlueBinary.Name, EntryPoint = "polyglue_csharp_stream_fail")]
    [UnmanagedCallConv(CallConvs = new[] { typeof(CallConvCdecl) })]
    internal static partial uint StreamFail(PolyGlueToken* producer, uint status, byte* message, nuint messageSize);

    [LibraryImport(PolyGlueBinary.Name, EntryPoint = "polyglue_csharp_values_create")]
    [UnmanagedCallConv(CallConvs = new[] { typeof(CallConvCdecl) })]
    internal static partial nint ValuesCreate(uint count);

    [LibraryImport(PolyGlueBinary.Name, EntryPoint = "polyglue_csharp_values_release")]
    [UnmanagedCallConv(CallConvs = new[] { typeof(CallConvCdecl) })]
    internal static partial void ValuesRelease(nint values);

    [LibraryImport(PolyGlueBinary.Name, EntryPoint = "polyglue_csharp_values_allocate")]
    [UnmanagedCallConv(CallConvs = new[] { typeof(CallConvCdecl) })]
    internal static partial uint ValuesAllocate(nint values, uint index, ulong size, PolyGlueBytesView* output);

    [LibraryImport(PolyGlueBinary.Name, EntryPoint = "polyglue_csharp_values_read")]
    [UnmanagedCallConv(CallConvs = new[] { typeof(CallConvCdecl) })]
    internal static partial uint ValuesRead(nint values, uint index, PolyGlueBytesView* output);

    [LibraryImport(PolyGlueBinary.Name, EntryPoint = "polyglue_csharp_error_message")]
    [UnmanagedCallConv(CallConvs = new[] { typeof(CallConvCdecl) })]
    internal static partial uint ErrorMessage(nint details, PolyGlueBytesView* message);

    [LibraryImport(PolyGlueBinary.Name, EntryPoint = "polyglue_csharp_error_create")]
    [UnmanagedCallConv(CallConvs = new[] { typeof(CallConvCdecl) })]
    internal static partial uint ErrorCreate(uint status, byte* operation, nuint operationSize, byte* message, nuint messageSize, nint details);

    [LibraryImport(PolyGlueBinary.Name, EntryPoint = "polyglue_csharp_error_release")]
    [UnmanagedCallConv(CallConvs = new[] { typeof(CallConvCdecl) })]
    internal static partial void ErrorRelease(nint details);

    [LibraryImport(PolyGlueBinary.Name, EntryPoint = "polyglue_csharp_async_watch")]
    [UnmanagedCallConv(CallConvs = new[] { typeof(CallConvCdecl) })]
    internal static partial uint AsyncWatch(PolyGlueToken* operation, nint key);

    [LibraryImport(PolyGlueBinary.Name, EntryPoint = "polyglue_csharp_async_cancel")]
    [UnmanagedCallConv(CallConvs = new[] { typeof(CallConvCdecl) })]
    internal static partial uint AsyncCancel(PolyGlueToken* operation);

    [LibraryImport(PolyGlueBinary.Name, EntryPoint = "polyglue_csharp_async_release")]
    [UnmanagedCallConv(CallConvs = new[] { typeof(CallConvCdecl) })]
    internal static partial uint AsyncRelease(PolyGlueToken* operation);

    [LibraryImport(PolyGlueBinary.Name, EntryPoint = "polyglue_csharp_cancel_source_create")]
    [UnmanagedCallConv(CallConvs = new[] { typeof(CallConvCdecl) })]
    internal static partial uint CancelSourceCreate(PolyGlueToken* source);

    [LibraryImport(PolyGlueBinary.Name, EntryPoint = "polyglue_csharp_cancel_source_token")]
    [UnmanagedCallConv(CallConvs = new[] { typeof(CallConvCdecl) })]
    internal static partial uint CancelSourceToken(PolyGlueToken* source, PolyGlueToken* token);

    [LibraryImport(PolyGlueBinary.Name, EntryPoint = "polyglue_csharp_cancel_source_request")]
    [UnmanagedCallConv(CallConvs = new[] { typeof(CallConvCdecl) })]
    internal static partial uint CancelSourceRequest(PolyGlueToken* source);

    [LibraryImport(PolyGlueBinary.Name, EntryPoint = "polyglue_csharp_cancel_source_release")]
    [UnmanagedCallConv(CallConvs = new[] { typeof(CallConvCdecl) })]
    internal static partial uint CancelSourceRelease(PolyGlueToken* source);

    [LibraryImport(PolyGlueBinary.Name, EntryPoint = "polyglue_csharp_cancel_token_requested")]
    [UnmanagedCallConv(CallConvs = new[] { typeof(CallConvCdecl) })]
    internal static partial uint CancelTokenRequested(PolyGlueToken* token, byte* requested);

    [LibraryImport(PolyGlueBinary.Name, EntryPoint = "polyglue_csharp_cancel_token_release")]
    [UnmanagedCallConv(CallConvs = new[] { typeof(CallConvCdecl) })]
    internal static partial uint CancelTokenRelease(PolyGlueToken* token);

    [LibraryImport(PolyGlueBinary.Name, EntryPoint = "polyglue_csharp_cancel_token_subscribe")]
    [UnmanagedCallConv(CallConvs = new[] { typeof(CallConvCdecl) })]
    internal static partial uint CancelTokenSubscribe(PolyGlueToken* token, nint key, PolyGlueToken* observer);

    [LibraryImport(PolyGlueBinary.Name, EntryPoint = "polyglue_csharp_service_observation_close")]
    [UnmanagedCallConv(CallConvs = new[] { typeof(CallConvCdecl) })]
    internal static partial uint ServiceObservationClose(PolyGlueToken* observation);

    [LibraryImport(PolyGlueBinary.Name, EntryPoint = "polyglue_csharp_cancel_observer_release")]
    [UnmanagedCallConv(CallConvs = new[] { typeof(CallConvCdecl) })]
    internal static partial uint CancelObserverRelease(PolyGlueToken* observer);
}
