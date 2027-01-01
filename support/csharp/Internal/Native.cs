#nullable enable

using System.Runtime.InteropServices;

namespace PolyGlue.Internal;

// The functions of the runtime that C# calls. The last parameter of most takes the details of a failure.
internal static unsafe class Native
{
    internal const uint AbiVersion = 5;

    [DllImport(Binary.Name, CallingConvention = CallingConvention.Cdecl, EntryPoint = "polyglue_runtime_context_wire")]
    internal static extern PolyGlueStatus RuntimeContext(Token* context, nint* details);

    [DllImport(Binary.Name, CallingConvention = CallingConvention.Cdecl, EntryPoint = "polyglue_context_attach_wire")]
    internal static extern PolyGlueStatus ContextAttach(Token context, Executor* executor, uint entry, Token* attachment, nint* details);

    [DllImport(Binary.Name, CallingConvention = CallingConvention.Cdecl, EntryPoint = "polyglue_attachment_hold_wire")]
    internal static extern PolyGlueStatus AttachmentHold(Token attachment, Token ticket, nint* details);

    [DllImport(Binary.Name, CallingConvention = CallingConvention.Cdecl, EntryPoint = "polyglue_attachment_close_wire")]
    internal static extern PolyGlueStatus AttachmentClose(Token attachment, nint* details);

    [DllImport(Binary.Name, CallingConvention = CallingConvention.Cdecl, EntryPoint = "polyglue_attachment_await_closed_wire")]
    internal static extern PolyGlueStatus AttachmentAwaitClosed(Token attachment, ulong milliseconds, nint* details);

    [DllImport(Binary.Name, CallingConvention = CallingConvention.Cdecl, EntryPoint = "polyglue_attachment_release_wire")]
    internal static extern PolyGlueStatus AttachmentRelease(Token attachment, nint* details);

    [DllImport(Binary.Name, CallingConvention = CallingConvention.Cdecl, EntryPoint = "polyglue_provider_retain_wire")]
    internal static extern PolyGlueStatus ProviderRetain(Token owner, Token* retained, nint* details);

    [DllImport(Binary.Name, CallingConvention = CallingConvention.Cdecl, EntryPoint = "polyglue_provider_release_wire")]
    internal static extern PolyGlueStatus ProviderRelease(Token owner, nint* details);

    [DllImport(Binary.Name, CallingConvention = CallingConvention.Cdecl, EntryPoint = "polyglue_provider_supports_wire")]
    internal static extern PolyGlueStatus ProviderSupports(Token owner, ContractId contract, uint tableSize, nint* details);

    [DllImport(Binary.Name, CallingConvention = CallingConvention.Cdecl, EntryPoint = "polyglue_provider_weaken_wire")]
    internal static extern PolyGlueStatus ProviderWeaken(Token owner, Token* weak, nint* details);

    [DllImport(Binary.Name, CallingConvention = CallingConvention.Cdecl, EntryPoint = "polyglue_weak_upgrade_wire")]
    internal static extern PolyGlueStatus WeakUpgrade(Token weak, Token* owner, uint* present, nint* details);

    [DllImport(Binary.Name, CallingConvention = CallingConvention.Cdecl, EntryPoint = "polyglue_weak_retain_wire")]
    internal static extern PolyGlueStatus WeakRetain(Token weak, Token* retained, nint* details);

    [DllImport(Binary.Name, CallingConvention = CallingConvention.Cdecl, EntryPoint = "polyglue_weak_release_wire")]
    internal static extern PolyGlueStatus WeakRelease(Token weak, nint* details);

    [DllImport(Binary.Name, CallingConvention = CallingConvention.Cdecl, EntryPoint = "polyglue_service_set_wire")]
    internal static extern PolyGlueStatus ServiceSet(ServiceKey key, Token owner, nint* details);

    [DllImport(Binary.Name, CallingConvention = CallingConvention.Cdecl, EntryPoint = "polyglue_service_get_wire")]
    internal static extern PolyGlueStatus ServiceGet(ServiceKey key, Token* owner, nint* details);

    [DllImport(Binary.Name, CallingConvention = CallingConvention.Cdecl, EntryPoint = "polyglue_service_clear_wire")]
    internal static extern PolyGlueStatus ServiceClear(ServiceKey key, nint* details);

    [DllImport(Binary.Name, CallingConvention = CallingConvention.Cdecl, EntryPoint = "polyglue_service_contains_wire")]
    internal static extern PolyGlueStatus ServiceContains(ServiceKey key, byte* present, nint* details);

    [DllImport(Binary.Name, CallingConvention = CallingConvention.Cdecl, EntryPoint = "polyglue_service_bind_creator_wire")]
    internal static extern PolyGlueStatus ServiceBindCreator(uint language, nint host, delegate* unmanaged[Cdecl]<nint, ServiceKey, BytesView, nint*, PolyGlueStatus> create, nint* details);

    [DllImport(Binary.Name, CallingConvention = CallingConvention.Cdecl, EntryPoint = "polyglue_value_release_wire")]
    internal static extern PolyGlueStatus ValueRelease(Token owner, nint* details);

    [DllImport(Binary.Name, CallingConvention = CallingConvention.Cdecl, EntryPoint = "polyglue_submit_wire")]
    internal static extern PolyGlueStatus Submit(nint reply, BytesView* result, ulong size, nint* details);

    [DllImport(Binary.Name, CallingConvention = CallingConvention.Cdecl, EntryPoint = "polyglue_fail_wire")]
    internal static extern PolyGlueStatus Fail(PolyGlueStatus status, BytesView message, nint* details);

    [DllImport(Binary.Name, CallingConvention = CallingConvention.Cdecl, EntryPoint = "polyglue_async_watch_wire")]
    internal static extern PolyGlueStatus AsyncWatch(Token operation, Notification* notification, nint* details);

    [DllImport(Binary.Name, CallingConvention = CallingConvention.Cdecl, EntryPoint = "polyglue_async_take_wire")]
    internal static extern PolyGlueStatus AsyncTake(Token operation, BytesView* result, ulong size, Token* owner, nint* details);

    [DllImport(Binary.Name, CallingConvention = CallingConvention.Cdecl, EntryPoint = "polyglue_async_cancel_wire")]
    internal static extern PolyGlueStatus AsyncCancel(Token operation, nint* details);

    [DllImport(Binary.Name, CallingConvention = CallingConvention.Cdecl, EntryPoint = "polyglue_async_operation_release_wire")]
    internal static extern PolyGlueStatus AsyncRelease(Token operation, nint* details);

    [DllImport(Binary.Name, CallingConvention = CallingConvention.Cdecl, EntryPoint = "polyglue_async_complete_wire")]
    internal static extern PolyGlueStatus AsyncComplete(Completion completion, BytesView* result, ulong size, nint* details);

    [DllImport(Binary.Name, CallingConvention = CallingConvention.Cdecl, EntryPoint = "polyglue_async_fail_wire")]
    internal static extern PolyGlueStatus AsyncFail(Completion completion, PolyGlueStatus status, BytesView message, nint* details);

    [DllImport(Binary.Name, CallingConvention = CallingConvention.Cdecl, EntryPoint = "polyglue_async_on_cancel_wire")]
    internal static extern PolyGlueStatus AsyncOnCancel(Completion completion, Notification* notification, nint* details);

    [DllImport(Binary.Name, CallingConvention = CallingConvention.Cdecl, EntryPoint = "polyglue_async_end_wire")]
    internal static extern PolyGlueStatus AsyncEnd(Completion completion, nint* details);

    [DllImport(Binary.Name, CallingConvention = CallingConvention.Cdecl, EntryPoint = "polyglue_stream_create_wire")]
    internal static extern PolyGlueStatus StreamCreate(Token context, uint capacity, Token* producer, Token* source, nint* details);

    [DllImport(Binary.Name, CallingConvention = CallingConvention.Cdecl, EntryPoint = "polyglue_stream_subscribe_wire")]
    internal static extern PolyGlueStatus StreamSubscribe(Token source, Token* subscription, nint* details);

    [DllImport(Binary.Name, CallingConvention = CallingConvention.Cdecl, EntryPoint = "polyglue_stream_request_wire")]
    internal static extern PolyGlueStatus StreamRequest(Token subscription, ulong count, nint* details);

    [DllImport(Binary.Name, CallingConvention = CallingConvention.Cdecl, EntryPoint = "polyglue_stream_watch_wire")]
    internal static extern PolyGlueStatus StreamWatch(Token subscription, Notification* notification, nint* details);

    [DllImport(Binary.Name, CallingConvention = CallingConvention.Cdecl, EntryPoint = "polyglue_stream_take_wire")]
    internal static extern PolyGlueStatus StreamTake(Token subscription, byte* present, BytesView* item, ulong size, Token* owner, nint* details);

    [DllImport(Binary.Name, CallingConvention = CallingConvention.Cdecl, EntryPoint = "polyglue_stream_cancel_wire")]
    internal static extern PolyGlueStatus StreamCancel(Token subscription, nint* details);

    [DllImport(Binary.Name, CallingConvention = CallingConvention.Cdecl, EntryPoint = "polyglue_stream_offer_wire")]
    internal static extern PolyGlueStatus StreamOffer(Token producer, BytesView* item, ulong size, nint* details);

    [DllImport(Binary.Name, CallingConvention = CallingConvention.Cdecl, EntryPoint = "polyglue_stream_producer_watch_wire")]
    internal static extern PolyGlueStatus StreamProducerWatch(Token producer, Notification* notification, nint* details);

    [DllImport(Binary.Name, CallingConvention = CallingConvention.Cdecl, EntryPoint = "polyglue_stream_producer_cancel_watch_wire")]
    internal static extern PolyGlueStatus StreamProducerCancelWatch(Token producer, Notification* notification, nint* details);

    [DllImport(Binary.Name, CallingConvention = CallingConvention.Cdecl, EntryPoint = "polyglue_stream_end_wire")]
    internal static extern PolyGlueStatus StreamEnd(Token producer, PolyGlueStatus status, nint* details);

    [DllImport(Binary.Name, CallingConvention = CallingConvention.Cdecl, EntryPoint = "polyglue_stream_fail_wire")]
    internal static extern PolyGlueStatus StreamFail(Token producer, nint failure, nint* details);

    [DllImport(Binary.Name, CallingConvention = CallingConvention.Cdecl, EntryPoint = "polyglue_stream_release_wire")]
    internal static extern PolyGlueStatus StreamRelease(Token ticket, nint* details);

    [DllImport(Binary.Name, CallingConvention = CallingConvention.Cdecl, EntryPoint = "polyglue_data_allocate_wire")]
    internal static extern PolyGlueStatus DataAllocate(Token context, ulong size, Token* owner, nint* details);

    [DllImport(Binary.Name, CallingConvention = CallingConvention.Cdecl, EntryPoint = "polyglue_data_copy_wire")]
    internal static extern PolyGlueStatus DataCopy(Token context, BytesView bytes, Token* owner, nint* details);

    [DllImport(Binary.Name, CallingConvention = CallingConvention.Cdecl, EntryPoint = "polyglue_data_lend_wire")]
    internal static extern PolyGlueStatus DataLend(Token context, byte* data, ulong size, byte writable, Token* owner, nint* details);

    [DllImport(Binary.Name, CallingConvention = CallingConvention.Cdecl, EntryPoint = "polyglue_data_revoke_wire")]
    internal static extern PolyGlueStatus DataRevoke(Token owner, nint* details);

    [DllImport(Binary.Name, CallingConvention = CallingConvention.Cdecl, EntryPoint = "polyglue_data_slice_wire")]
    internal static extern PolyGlueStatus DataSlice(Token owner, ulong offset, ulong length, Token* slice, nint* details);

    [DllImport(Binary.Name, CallingConvention = CallingConvention.Cdecl, EntryPoint = "polyglue_data_retain_wire")]
    internal static extern PolyGlueStatus DataRetain(Token owner, Token* retained, nint* details);

    [DllImport(Binary.Name, CallingConvention = CallingConvention.Cdecl, EntryPoint = "polyglue_data_release_wire")]
    internal static extern PolyGlueStatus DataRelease(Token owner, nint* details);

    [DllImport(Binary.Name, CallingConvention = CallingConvention.Cdecl, EntryPoint = "polyglue_data_size_wire")]
    internal static extern PolyGlueStatus DataSize(Token owner, ulong* size, nint* details);

    [DllImport(Binary.Name, CallingConvention = CallingConvention.Cdecl, EntryPoint = "polyglue_data_read_wire")]
    internal static extern PolyGlueStatus DataRead(Token owner, delegate* unmanaged[Cdecl]<nint, BytesView, PolyGlueStatus> reader, nint cookie, nint* details);

    [DllImport(Binary.Name, CallingConvention = CallingConvention.Cdecl, EntryPoint = "polyglue_data_write_wire")]
    internal static extern PolyGlueStatus DataWrite(Token owner, delegate* unmanaged[Cdecl]<nint, BytesView, PolyGlueStatus> writer, nint cookie, nint* details);

    [DllImport(Binary.Name, CallingConvention = CallingConvention.Cdecl, EntryPoint = "polyglue_data_copy_count_wire")]
    internal static extern void DataCopyCount(ulong* copies, ulong* bytes);

    [DllImport(Binary.Name, CallingConvention = CallingConvention.Cdecl, EntryPoint = "polyglue_error_details_publish_wire")]
    internal static extern void ErrorPublish(nint* details, PolyGlueStatus status, BytesView operation, BytesView phase, BytesView message);

    [DllImport(Binary.Name, CallingConvention = CallingConvention.Cdecl, EntryPoint = "polyglue_error_details_message_wire")]
    internal static extern BytesView ErrorMessage(nint details);

    [DllImport(Binary.Name, CallingConvention = CallingConvention.Cdecl, EntryPoint = "polyglue_error_details_destroy_wire")]
    internal static extern void ErrorDestroy(nint details);
}
