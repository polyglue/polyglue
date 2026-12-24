#ifndef POLYGLUE_BOOTSTRAP_FUNCTIONS_H
#define POLYGLUE_BOOTSTRAP_FUNCTIONS_H

// Adds the optional error details output to a parameter list, and the matching argument to an argument list.
#define POLYGLUE_WITH_DETAILS(...) (__VA_ARGS__, polyglue_error_details** details)
#define POLYGLUE_PASS_DETAILS(...) (__VA_ARGS__, details)

// Every function of the C ABI in the frozen order of polyglue_bootstrap_table. STATUS entries return a status and take the optional error details output as their last parameter, which POLYGLUE_WITH_DETAILS adds. DIRECT entries return a status and list every parameter, VALUE entries name their result type first and VOID entries return nothing. Each entry names the function, its table member, its parameters and its arguments.
#define POLYGLUE_BOOTSTRAP_FUNCTIONS(STATUS, DIRECT, VALUE, VOID) \
    VALUE(const char*, polyglue_status_name, statusName, (polyglue_status status), (status)) \
    STATUS(polyglue_context_open, contextOpen, (const polyglue_context_options* options, polyglue_token* control), (options, control)) \
    STATUS(polyglue_context_close, contextClose, (polyglue_token control), (control)) \
    STATUS(polyglue_context_release, contextRelease, (polyglue_token control), (control)) \
    STATUS(polyglue_context_await_closed, contextAwaitClosed, (polyglue_token control, uint64_t timeoutMilliseconds), (control, timeoutMilliseconds)) \
    STATUS(polyglue_attachment_close, attachmentClose, (polyglue_token attachment), (attachment)) \
    STATUS(polyglue_attachment_await_closed, attachmentAwaitClosed, (polyglue_token attachment, uint64_t timeoutMilliseconds), (attachment, timeoutMilliseconds)) \
    STATUS(polyglue_attachment_release, attachmentRelease, (polyglue_token attachment), (attachment)) \
    STATUS(polyglue_context_reference, contextReference, (polyglue_token ticket, polyglue_token* reference), (ticket, reference)) \
    STATUS(polyglue_context_reference_release, contextReferenceRelease, (polyglue_token reference), (reference)) \
    STATUS(polyglue_provider_create, providerCreate, (polyglue_token scope, const polyglue_provider_descriptor* descriptor, polyglue_token* owner), (scope, descriptor, owner)) \
    STATUS(polyglue_provider_retain, providerRetain, (polyglue_token owner, polyglue_token* retained), (owner, retained)) \
    STATUS(polyglue_provider_release, providerRelease, (polyglue_token owner), (owner)) \
    STATUS(polyglue_provider_lease, providerLease, (polyglue_token owner, uint32_t flags, polyglue_token* lease), (owner, flags, lease)) \
    STATUS(polyglue_provider_weaken, providerWeaken, (polyglue_token owner, polyglue_token* weak), (owner, weak)) \
    STATUS(polyglue_weak_upgrade, weakUpgrade, (polyglue_token weak, polyglue_token* owner, uint32_t* present), (weak, owner, present)) \
    STATUS(polyglue_weak_retain, weakRetain, (polyglue_token weak, polyglue_token* retained), (weak, retained)) \
    STATUS(polyglue_weak_release, weakRelease, (polyglue_token weak), (weak)) \
    STATUS(polyglue_provider_revoke, providerRevoke, (polyglue_token lease), (lease)) \
    DIRECT(polyglue_provider_enter, providerEnter, (polyglue_token owner, polyglue_contract_id contract, uint32_t tableSize, polyglue_provider_call* call, polyglue_error_details** details), (owner, contract, tableSize, call, details)) \
    STATUS(polyglue_provider_leave, providerLeave, (polyglue_token pin), (pin)) \
    STATUS(polyglue_provider_supports, providerSupports, (polyglue_token owner, polyglue_contract_id contract, uint32_t tableSize), (owner, contract, tableSize)) \
    DIRECT(polyglue_error_details_create, errorDetailsCreate, (polyglue_status code, polyglue_bytes_view operation, polyglue_bytes_view phase, polyglue_bytes_view message, polyglue_error_details** details), (code, operation, phase, message, details)) \
    DIRECT(polyglue_error_details_code, errorDetailsCode, (const polyglue_error_details* details), (details)) \
    VALUE(polyglue_bytes_view, polyglue_error_details_operation, errorDetailsOperation, (const polyglue_error_details* details), (details)) \
    VALUE(polyglue_bytes_view, polyglue_error_details_phase, errorDetailsPhase, (const polyglue_error_details* details), (details)) \
    VALUE(polyglue_bytes_view, polyglue_error_details_message, errorDetailsMessage, (const polyglue_error_details* details), (details)) \
    VOID(polyglue_error_details_destroy, errorDetailsDestroy, (polyglue_error_details* details), (details)) \
    VOID(polyglue_error_details_copy, errorDetailsCopy, (const polyglue_error_details* source, polyglue_error_details** details), (source, details)) \
    VOID(polyglue_error_details_publish, errorDetailsPublish, (polyglue_error_details** details, polyglue_status code, polyglue_bytes_view operation, polyglue_bytes_view phase, polyglue_bytes_view message), (details, code, operation, phase, message)) \
    STATUS(polyglue_runtime_context, runtimeContext, (polyglue_token* context), (context)) \
    STATUS(polyglue_service_set, serviceSet, (polyglue_service_key key, polyglue_token provider), (key, provider)) \
    STATUS(polyglue_service_clear, serviceClear, (polyglue_service_key key), (key)) \
    STATUS(polyglue_service_get, serviceGet, (polyglue_service_key key, polyglue_token* owner), (key, owner)) \
    STATUS(polyglue_service_contains, serviceContains, (polyglue_service_key key, uint8_t* present), (key, present)) \
    STATUS(polyglue_service_notify, serviceNotify, (polyglue_service_key key), (key)) \
    STATUS(polyglue_service_observe, serviceObserve, (polyglue_token scope, polyglue_service_key key, polyglue_notification* notification, polyglue_token* observation), (scope, key, notification, observation)) \
    STATUS(polyglue_service_observation_close, serviceObservationClose, (polyglue_token observation), (observation)) \
    STATUS(polyglue_service_declare, serviceDeclare, (polyglue_service_key key, uint32_t language, polyglue_bytes_view implementation), (key, language, implementation)) \
    STATUS(polyglue_service_declare_function, serviceDeclareFunction, (polyglue_service_key key, uint32_t language, polyglue_bytes_view implementation, polyglue_service_function create, polyglue_service_dispatch dispatch), (key, language, implementation, create, dispatch)) \
    STATUS(polyglue_service_bind_creator, serviceBindCreator, (uint32_t language, void* host, polyglue_service_creator create), (language, host, create)) \
    STATUS(polyglue_service_reset_creation, serviceResetCreation, (polyglue_service_key key), (key)) \
    STATUS(polyglue_context_attach, contextAttach, (polyglue_token scope, const polyglue_executor* owner, polyglue_entry entry, polyglue_token* attachment), (scope, owner, entry, attachment)) \
    STATUS(polyglue_attachment_bind_executor, attachmentBindExecutor, (polyglue_token attachment, polyglue_bytes_view name, const polyglue_executor* executor), (attachment, name, executor)) \
    STATUS(polyglue_attachment_is_current, attachmentIsCurrent, (polyglue_token attachment, polyglue_bytes_view name, uint8_t* current), (attachment, name, current)) \
    STATUS(polyglue_attachment_submit, attachmentSubmit, (polyglue_token attachment, polyglue_bytes_view name, polyglue_task task), (attachment, name, task)) \
    STATUS(polyglue_cancel_source_create, cancelSourceCreate, (polyglue_token context, polyglue_token* source), (context, source)) \
    STATUS(polyglue_cancel_source_token, cancelSourceToken, (polyglue_token source, polyglue_token* token), (source, token)) \
    STATUS(polyglue_cancel_source_request, cancelSourceRequest, (polyglue_token source), (source)) \
    STATUS(polyglue_cancel_source_release, cancelSourceRelease, (polyglue_token source), (source)) \
    STATUS(polyglue_cancel_token_retain, cancelTokenRetain, (polyglue_token token, polyglue_token* retained), (token, retained)) \
    STATUS(polyglue_cancel_token_requested, cancelTokenRequested, (polyglue_token token, uint8_t* requested), (token, requested)) \
    STATUS(polyglue_cancel_token_subscribe, cancelTokenSubscribe, (polyglue_token token, polyglue_notification* notification, polyglue_token* observer), (token, notification, observer)) \
    STATUS(polyglue_cancel_token_release, cancelTokenRelease, (polyglue_token token), (token)) \
    STATUS(polyglue_cancel_observer_release, cancelObserverRelease, (polyglue_token observer), (observer)) \
    STATUS(polyglue_async_binding_validate, asyncBindingValidate, (polyglue_token control, polyglue_token provider, polyglue_contract_id contract, uint32_t tableSize), (control, provider, contract, tableSize)) \
    STATUS(polyglue_async_prepare, asyncPrepare, (polyglue_token control, polyglue_token provider, polyglue_contract_id contract, uint32_t tableSize, polyglue_contract_id operationContract, polyglue_async_entry entry, polyglue_async_payload* arguments, polyglue_token* prepared), (control, provider, contract, tableSize, operationContract, entry, arguments, prepared)) \
    STATUS(polyglue_async_start, asyncStart, (polyglue_token prepared, polyglue_token* operation), (prepared, operation)) \
    STATUS(polyglue_async_start_observing, asyncStartObserving, (polyglue_token prepared, polyglue_token cancellation, polyglue_token* operation), (prepared, cancellation, operation)) \
    STATUS(polyglue_async_prepared_release, asyncPreparedRelease, (polyglue_token prepared), (prepared)) \
    STATUS(polyglue_async_cancel, asyncCancel, (polyglue_token operation), (operation)) \
    STATUS(polyglue_async_observe, asyncObserve, (polyglue_token operation, polyglue_status* terminal), (operation, terminal)) \
    STATUS(polyglue_async_watch, asyncWatch, (polyglue_token operation, polyglue_notification* notification), (operation, notification)) \
    STATUS(polyglue_async_operation_release, asyncOperationRelease, (polyglue_token operation), (operation)) \
    STATUS(polyglue_async_complete, asyncComplete, (polyglue_token completion, polyglue_contract_id operationContract, polyglue_status status, polyglue_async_payload* payload), (completion, operationContract, status, payload)) \
    STATUS(polyglue_async_fail, asyncFail, (polyglue_token completion, polyglue_contract_id operationContract, polyglue_error_details* failure), (completion, operationContract, failure)) \
    STATUS(polyglue_async_completion_retain, asyncCompletionRetain, (polyglue_token completion, polyglue_token* retained), (completion, retained)) \
    STATUS(polyglue_async_completion_release, asyncCompletionRelease, (polyglue_token completion), (completion)) \
    STATUS(polyglue_async_execution_cancelled, asyncExecutionCancelled, (polyglue_token execution, uint8_t* cancelled), (execution, cancelled)) \
    STATUS(polyglue_async_execution_end, asyncExecutionEnd, (polyglue_token execution), (execution)) \
    STATUS(polyglue_async_execution_watch, asyncExecutionWatch, (polyglue_token execution, polyglue_notification* notification), (execution, notification)) \
    STATUS(polyglue_async_execution_release, asyncExecutionRelease, (polyglue_token execution), (execution)) \
    STATUS(polyglue_async_delivery_claim, asyncDeliveryClaim, (polyglue_token operation, polyglue_contract_id operationContract, polyglue_async_delivery* delivery), (operation, operationContract, delivery)) \
    STATUS(polyglue_async_delivery_commit, asyncDeliveryCommit, (polyglue_token delivery, polyglue_status materialized), (delivery, materialized)) \
    STATUS(polyglue_async_delivery_release, asyncDeliveryRelease, (polyglue_token delivery), (delivery)) \
    STATUS(polyglue_stream_create, streamCreate, (polyglue_token scope, uint32_t capacity, polyglue_token* producer, polyglue_token* source), (scope, capacity, producer, source)) \
    STATUS(polyglue_stream_subscribe, streamSubscribe, (polyglue_token source, polyglue_token* subscription), (source, subscription)) \
    STATUS(polyglue_stream_request, streamRequest, (polyglue_token subscription, uint64_t count), (subscription, count)) \
    STATUS(polyglue_stream_watch, streamWatch, (polyglue_token subscription, polyglue_notification* notification), (subscription, notification)) \
    STATUS(polyglue_stream_take, streamTake, (polyglue_token subscription, polyglue_stream_event* event), (subscription, event)) \
    STATUS(polyglue_stream_cancel, streamCancel, (polyglue_token subscription), (subscription)) \
    STATUS(polyglue_stream_offer, streamOffer, (polyglue_token producer, polyglue_async_payload* item), (producer, item)) \
    STATUS(polyglue_stream_producer_watch, streamProducerWatch, (polyglue_token producer, polyglue_notification* notification), (producer, notification)) \
    STATUS(polyglue_stream_producer_cancel_watch, streamProducerCancelWatch, (polyglue_token producer, polyglue_notification* notification), (producer, notification)) \
    STATUS(polyglue_stream_end, streamEnd, (polyglue_token producer, polyglue_status status), (producer, status)) \
    STATUS(polyglue_stream_release, streamRelease, (polyglue_token ticket), (ticket)) \
    STATUS(polyglue_data_allocate, dataAllocate, (polyglue_token scope, uint64_t size, polyglue_token* owner), (scope, size, owner)) \
    STATUS(polyglue_data_copy, dataCopy, (polyglue_token scope, polyglue_bytes_view bytes, polyglue_token* owner), (scope, bytes, owner)) \
    STATUS(polyglue_data_adopt, dataAdopt, (polyglue_token scope, uint8_t* data, uint64_t size, polyglue_data_deleter deleter, void* cookie, polyglue_token* owner), (scope, data, size, deleter, cookie, owner)) \
    STATUS(polyglue_data_lend, dataLend, (polyglue_token scope, uint8_t* data, uint64_t size, uint8_t writable, polyglue_token* owner), (scope, data, size, writable, owner)) \
    STATUS(polyglue_data_revoke, dataRevoke, (polyglue_token owner), (owner)) \
    STATUS(polyglue_data_slice, dataSlice, (polyglue_token owner, uint64_t offset, uint64_t length, polyglue_token* slice), (owner, offset, length, slice)) \
    STATUS(polyglue_data_retain, dataRetain, (polyglue_token owner, polyglue_token* retained), (owner, retained)) \
    STATUS(polyglue_data_release, dataRelease, (polyglue_token owner), (owner)) \
    STATUS(polyglue_data_size, dataSize, (polyglue_token owner, uint64_t* size), (owner, size)) \
    STATUS(polyglue_data_read, dataRead, (polyglue_token owner, polyglue_data_reader reader, void* cookie), (owner, reader, cookie)) \
    STATUS(polyglue_data_write, dataWrite, (polyglue_token owner, polyglue_data_writer writer, void* cookie), (owner, writer, cookie)) \
    VOID(polyglue_data_copy_count, dataCopyCount, (uint64_t* copies, uint64_t* bytes), (copies, bytes)) \
    STATUS(polyglue_value_validate, valueValidate, (polyglue_value_kind kind, polyglue_bytes_view view), (kind, view)) \
    STATUS(polyglue_value_copy, valueCopy, (polyglue_token scope, polyglue_value_kind kind, polyglue_bytes_view view, polyglue_token* owner), (scope, kind, view, owner)) \
    STATUS(polyglue_value_read, valueRead, (polyglue_token owner, polyglue_value_kind kind, polyglue_value_reader reader, void* cookie), (owner, kind, reader, cookie)) \
    STATUS(polyglue_value_release, valueRelease, (polyglue_token owner), (owner)) \
    STATUS(polyglue_array_validate, arrayValidate, (polyglue_scalar_kind kind, polyglue_array_view view), (kind, view)) \
    STATUS(polyglue_array_copy, arrayCopy, (polyglue_token scope, polyglue_scalar_kind kind, polyglue_array_view view, polyglue_token* owner), (scope, kind, view, owner)) \
    STATUS(polyglue_array_read, arrayRead, (polyglue_token owner, polyglue_scalar_kind kind, polyglue_array_reader reader, void* cookie), (owner, kind, reader, cookie)) \
    STATUS(polyglue_array_measure, arrayMeasure, (polyglue_scalar_kind kind, polyglue_array_view view, uint64_t* total), (kind, view, total)) \
    VALUE(polyglue_array_view, polyglue_array_capture, arrayCapture, (polyglue_scalar_kind kind, polyglue_array_view view, uint8_t** cursor), (kind, view, cursor)) \
    STATUS(polyglue_list_payload_limit, listPayloadLimit, (uint64_t count, uint64_t* limit), (count, limit)) \
    STATUS(polyglue_list_validate, listValidate, (polyglue_list_kind kind, polyglue_list_view view), (kind, view)) \
    STATUS(polyglue_list_copy, listCopy, (polyglue_token scope, polyglue_list_kind kind, polyglue_list_view view, polyglue_token* owner), (scope, kind, view, owner)) \
    STATUS(polyglue_list_read, listRead, (polyglue_token owner, polyglue_list_kind kind, polyglue_list_reader reader, void* cookie), (owner, kind, reader, cookie)) \
    VALUE(uint64_t, polyglue_list_count, listCount, (const polyglue_list_access* access), (access)) \
    STATUS(polyglue_list_get, listGet, (const polyglue_list_access* access, uint64_t index, polyglue_bytes_view* item), (access, index, item)) \
    STATUS(polyglue_list_measure, listMeasure, (polyglue_list_kind kind, polyglue_list_view view, uint64_t* total), (kind, view, total)) \
    VALUE(polyglue_list_view, polyglue_list_capture, listCapture, (polyglue_list_view view, uint8_t** cursor), (view, cursor)) \
    STATUS(polyglue_list_pack, listPack, (polyglue_list_kind kind, polyglue_list_view view, polyglue_list_packed_allocator allocate, void* cookie), (kind, view, allocate, cookie)) \
    STATUS(polyglue_list_unpack, listUnpack, (polyglue_list_kind kind, polyglue_bytes_view bytes, polyglue_list_reader reader, void* cookie), (kind, bytes, reader, cookie)) \
    STATUS(polyglue_list_read_packed, listReadPacked, (polyglue_token owner, polyglue_list_kind kind, polyglue_value_reader reader, void* cookie), (owner, kind, reader, cookie)) \
    STATUS(polyglue_context_counts_read, contextCountsRead, (polyglue_token control, polyglue_context_counts* counts), (control, counts)) \
    STATUS(polyglue_stream_fail, streamFail, (polyglue_token producer, polyglue_error_details* failure), (producer, failure)) \
    STATUS(polyglue_context_trace_read, contextTraceRead, (polyglue_token control, polyglue_trace_event* events, uint32_t capacity, uint32_t* count, uint64_t* dropped), (control, events, capacity, count, dropped)) \
    STATUS(polyglue_transfer_create, transferCreate, (polyglue_token owner, polyglue_token destination, polyglue_token* transfer), (owner, destination, transfer)) \
    STATUS(polyglue_transfer_claim, transferClaim, (polyglue_token transfer, polyglue_token destination, polyglue_token* owner), (transfer, destination, owner)) \
    STATUS(polyglue_transfer_abandon, transferAbandon, (polyglue_token transfer), (transfer)) \
    STATUS(polyglue_attachment_hold, attachmentHold, (polyglue_token attachment, polyglue_token ticket), (attachment, ticket)) \
    STATUS(polyglue_runtime_attachment, runtimeAttachment, (polyglue_token* attachment), (attachment)) \
    STATUS(polyglue_runtime_attachment_close, runtimeAttachmentClose, (uint64_t timeoutMilliseconds), (timeoutMilliseconds))

#endif
