#ifndef POLYGLUE_ABI_LAYOUT_H
#define POLYGLUE_ABI_LAYOUT_H

/* The frozen layout of every support struct of ABI version 5. The p64 profile covers 64-bit hosts and the p32 profile covers 32-bit hosts, such as armv7, wasm32 and x86, where POLYGLUE_WORD_ALIGN keeps 64-bit members 8-byte aligned. A host with another layout fails to compile, because it would not match the other side of the ABI. */

#include <polyglue/abi.h>
#include <polyglue/async.h>
#include <polyglue/bootstrap.h>
#include <polyglue/bridge.h>
#include <polyglue/data.h>
#include <polyglue/executor.h>
#include <polyglue/notification.h>
#include <polyglue/service.h>
#include <polyglue/stream.h>
#include <polyglue/uuid.h>
#include <polyglue/value.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
#define POLYGLUE_LAYOUT(condition) static_assert(condition, #condition)
#define POLYGLUE_ALIGNOF(type) alignof(type)
#else
#define POLYGLUE_LAYOUT(condition) _Static_assert(condition, #condition)
#define POLYGLUE_ALIGNOF(type) _Alignof(type)
#endif

POLYGLUE_LAYOUT(POLYGLUE_ABI_VERSION == 5u);

#if UINTPTR_MAX == UINT64_MAX
POLYGLUE_LAYOUT(sizeof(polyglue_abi_header) == 8 && POLYGLUE_ALIGNOF(polyglue_abi_header) == 4);
POLYGLUE_LAYOUT(offsetof(polyglue_abi_header, abiVersion) == 0);
POLYGLUE_LAYOUT(offsetof(polyglue_abi_header, structSize) == 4);
POLYGLUE_LAYOUT(sizeof(polyglue_async_delivery) == 48 && POLYGLUE_ALIGNOF(polyglue_async_delivery) == 8);
POLYGLUE_LAYOUT(offsetof(polyglue_async_delivery, owner) == 0);
POLYGLUE_LAYOUT(offsetof(polyglue_async_delivery, status) == 32);
POLYGLUE_LAYOUT(offsetof(polyglue_async_delivery, data) == 40);
POLYGLUE_LAYOUT(sizeof(polyglue_async_invocation) == 88 && POLYGLUE_ALIGNOF(polyglue_async_invocation) == 8);
POLYGLUE_LAYOUT(offsetof(polyglue_async_invocation, completion) == 0);
POLYGLUE_LAYOUT(offsetof(polyglue_async_invocation, execution) == 32);
POLYGLUE_LAYOUT(offsetof(polyglue_async_invocation, table) == 64);
POLYGLUE_LAYOUT(offsetof(polyglue_async_invocation, cookie) == 72);
POLYGLUE_LAYOUT(offsetof(polyglue_async_invocation, arguments) == 80);
POLYGLUE_LAYOUT(sizeof(polyglue_payload) == 24 && POLYGLUE_ALIGNOF(polyglue_payload) == 8);
POLYGLUE_LAYOUT(offsetof(polyglue_payload, data) == 0);
POLYGLUE_LAYOUT(offsetof(polyglue_payload, destroy) == 8);
POLYGLUE_LAYOUT(offsetof(polyglue_payload, size) == 16);
POLYGLUE_LAYOUT(sizeof(polyglue_bootstrap_table) == 816 && POLYGLUE_ALIGNOF(polyglue_bootstrap_table) == 8);
POLYGLUE_LAYOUT(sizeof(polyglue_bytes_view) == 16 && POLYGLUE_ALIGNOF(polyglue_bytes_view) == 8);
POLYGLUE_LAYOUT(offsetof(polyglue_bytes_view, data) == 0);
POLYGLUE_LAYOUT(offsetof(polyglue_bytes_view, size) == 8);
POLYGLUE_LAYOUT(sizeof(polyglue_context_options) == 224 && POLYGLUE_ALIGNOF(polyglue_context_options) == 8);
POLYGLUE_LAYOUT(offsetof(polyglue_context_options, header) == 0);
POLYGLUE_LAYOUT(offsetof(polyglue_context_options, providers) == 8);
POLYGLUE_LAYOUT(offsetof(polyglue_context_options, operations) == 24);
POLYGLUE_LAYOUT(offsetof(polyglue_context_options, values) == 40);
POLYGLUE_LAYOUT(offsetof(polyglue_context_options, references) == 56);
POLYGLUE_LAYOUT(offsetof(polyglue_context_options, attachments) == 72);
POLYGLUE_LAYOUT(offsetof(polyglue_context_options, streams) == 88);
POLYGLUE_LAYOUT(offsetof(polyglue_context_options, data) == 104);
POLYGLUE_LAYOUT(offsetof(polyglue_context_options, ownedBytes) == 120);
POLYGLUE_LAYOUT(offsetof(polyglue_context_options, temporaryBytes) == 136);
POLYGLUE_LAYOUT(offsetof(polyglue_context_options, accessLeases) == 152);
POLYGLUE_LAYOUT(offsetof(polyglue_context_options, attachmentRoots) == 168);
POLYGLUE_LAYOUT(offsetof(polyglue_context_options, attachmentQueuedBytes) == 184);
POLYGLUE_LAYOUT(offsetof(polyglue_context_options, streamQueuedBytes) == 200);
POLYGLUE_LAYOUT(offsetof(polyglue_context_options, traceEnabled) == 216);
POLYGLUE_LAYOUT(offsetof(polyglue_context_options, reserved) == 220);
POLYGLUE_LAYOUT(sizeof(polyglue_context_counts) == 96 && POLYGLUE_ALIGNOF(polyglue_context_counts) == 8);
POLYGLUE_LAYOUT(offsetof(polyglue_context_counts, header) == 0);
POLYGLUE_LAYOUT(offsetof(polyglue_context_counts, providers) == 8);
POLYGLUE_LAYOUT(offsetof(polyglue_context_counts, data) == 56);
POLYGLUE_LAYOUT(offsetof(polyglue_context_counts, ownedBytes) == 64);
POLYGLUE_LAYOUT(offsetof(polyglue_context_counts, temporaryBytes) == 72);
POLYGLUE_LAYOUT(offsetof(polyglue_context_counts, queuedBytes) == 80);
POLYGLUE_LAYOUT(offsetof(polyglue_context_counts, accessLeases) == 88);
POLYGLUE_LAYOUT(sizeof(polyglue_contract_id) == 32 && POLYGLUE_ALIGNOF(polyglue_contract_id) == 1);
POLYGLUE_LAYOUT(offsetof(polyglue_contract_id, digest) == 0);
POLYGLUE_LAYOUT(sizeof(polyglue_executor) == 32 && POLYGLUE_ALIGNOF(polyglue_executor) == 8);
POLYGLUE_LAYOUT(offsetof(polyglue_executor, header) == 0);
POLYGLUE_LAYOUT(offsetof(polyglue_executor, cookie) == 8);
POLYGLUE_LAYOUT(offsetof(polyglue_executor, isCurrent) == 16);
POLYGLUE_LAYOUT(offsetof(polyglue_executor, destroy) == 24);
POLYGLUE_LAYOUT(sizeof(polyglue_limit) == 16 && POLYGLUE_ALIGNOF(polyglue_limit) == 8);
POLYGLUE_LAYOUT(offsetof(polyglue_limit, isSet) == 0);
POLYGLUE_LAYOUT(offsetof(polyglue_limit, reserved) == 4);
POLYGLUE_LAYOUT(offsetof(polyglue_limit, maximum) == 8);
POLYGLUE_LAYOUT(sizeof(polyglue_mutable_bytes_view) == 16 && POLYGLUE_ALIGNOF(polyglue_mutable_bytes_view) == 8);
POLYGLUE_LAYOUT(offsetof(polyglue_mutable_bytes_view, data) == 0);
POLYGLUE_LAYOUT(offsetof(polyglue_mutable_bytes_view, size) == 8);
POLYGLUE_LAYOUT(sizeof(polyglue_notification) == 24 && POLYGLUE_ALIGNOF(polyglue_notification) == 8);
POLYGLUE_LAYOUT(offsetof(polyglue_notification, data) == 0);
POLYGLUE_LAYOUT(offsetof(polyglue_notification, notify) == 8);
POLYGLUE_LAYOUT(offsetof(polyglue_notification, destroy) == 16);
POLYGLUE_LAYOUT(sizeof(polyglue_provider_call) == 48 && POLYGLUE_ALIGNOF(polyglue_provider_call) == 8);
POLYGLUE_LAYOUT(offsetof(polyglue_provider_call, pin) == 0);
POLYGLUE_LAYOUT(offsetof(polyglue_provider_call, table) == 32);
POLYGLUE_LAYOUT(offsetof(polyglue_provider_call, cookie) == 40);
POLYGLUE_LAYOUT(sizeof(polyglue_provider_descriptor) == 80 && POLYGLUE_ALIGNOF(polyglue_provider_descriptor) == 8);
POLYGLUE_LAYOUT(offsetof(polyglue_provider_descriptor, header) == 0);
POLYGLUE_LAYOUT(offsetof(polyglue_provider_descriptor, contract) == 8);
POLYGLUE_LAYOUT(offsetof(polyglue_provider_descriptor, table) == 40);
POLYGLUE_LAYOUT(offsetof(polyglue_provider_descriptor, cookie) == 48);
POLYGLUE_LAYOUT(offsetof(polyglue_provider_descriptor, destroy) == 56);
POLYGLUE_LAYOUT(offsetof(polyglue_provider_descriptor, viewCount) == 64);
POLYGLUE_LAYOUT(offsetof(polyglue_provider_descriptor, views) == 72);
POLYGLUE_LAYOUT(sizeof(polyglue_provider_view) == 40 && POLYGLUE_ALIGNOF(polyglue_provider_view) == 8);
POLYGLUE_LAYOUT(offsetof(polyglue_provider_view, contract) == 0);
POLYGLUE_LAYOUT(offsetof(polyglue_provider_view, table) == 32);
POLYGLUE_LAYOUT(sizeof(polyglue_service_key) == 56 && POLYGLUE_ALIGNOF(polyglue_service_key) == 8);
POLYGLUE_LAYOUT(offsetof(polyglue_service_key, identity) == 0);
POLYGLUE_LAYOUT(offsetof(polyglue_service_key, contract) == 16);
POLYGLUE_LAYOUT(offsetof(polyglue_service_key, tableSize) == 48);
POLYGLUE_LAYOUT(sizeof(polyglue_stream_event) == 32 && POLYGLUE_ALIGNOF(polyglue_stream_event) == 8);
POLYGLUE_LAYOUT(offsetof(polyglue_stream_event, kind) == 0);
POLYGLUE_LAYOUT(offsetof(polyglue_stream_event, status) == 4);
POLYGLUE_LAYOUT(offsetof(polyglue_stream_event, item) == 8);
POLYGLUE_LAYOUT(sizeof(polyglue_token) == 32 && POLYGLUE_ALIGNOF(polyglue_token) == 8);
POLYGLUE_LAYOUT(offsetof(polyglue_token, origin) == 0);
POLYGLUE_LAYOUT(offsetof(polyglue_token, context) == 16);
POLYGLUE_LAYOUT(offsetof(polyglue_token, ticket) == 24);
POLYGLUE_LAYOUT(sizeof(polyglue_trace_event) == 40 && POLYGLUE_ALIGNOF(polyglue_trace_event) == 8);
POLYGLUE_LAYOUT(offsetof(polyglue_trace_event, context) == 0);
POLYGLUE_LAYOUT(offsetof(polyglue_trace_event, attachment) == 8);
POLYGLUE_LAYOUT(offsetof(polyglue_trace_event, operation) == 16);
POLYGLUE_LAYOUT(offsetof(polyglue_trace_event, elapsedNanoseconds) == 24);
POLYGLUE_LAYOUT(offsetof(polyglue_trace_event, transition) == 32);
POLYGLUE_LAYOUT(offsetof(polyglue_trace_event, status) == 36);
POLYGLUE_LAYOUT(sizeof(polyglue_uuid) == 16 && POLYGLUE_ALIGNOF(polyglue_uuid) == 1);
POLYGLUE_LAYOUT(offsetof(polyglue_uuid, bytes) == 0);
#elif UINTPTR_MAX == UINT32_MAX
POLYGLUE_LAYOUT(sizeof(polyglue_abi_header) == 8 && POLYGLUE_ALIGNOF(polyglue_abi_header) == 4);
POLYGLUE_LAYOUT(offsetof(polyglue_abi_header, abiVersion) == 0);
POLYGLUE_LAYOUT(offsetof(polyglue_abi_header, structSize) == 4);
POLYGLUE_LAYOUT(sizeof(polyglue_async_delivery) == 40 && POLYGLUE_ALIGNOF(polyglue_async_delivery) == 8);
POLYGLUE_LAYOUT(offsetof(polyglue_async_delivery, owner) == 0);
POLYGLUE_LAYOUT(offsetof(polyglue_async_delivery, status) == 32);
POLYGLUE_LAYOUT(offsetof(polyglue_async_delivery, data) == 36);
POLYGLUE_LAYOUT(sizeof(polyglue_async_invocation) == 80 && POLYGLUE_ALIGNOF(polyglue_async_invocation) == 8);
POLYGLUE_LAYOUT(offsetof(polyglue_async_invocation, completion) == 0);
POLYGLUE_LAYOUT(offsetof(polyglue_async_invocation, execution) == 32);
POLYGLUE_LAYOUT(offsetof(polyglue_async_invocation, table) == 64);
POLYGLUE_LAYOUT(offsetof(polyglue_async_invocation, cookie) == 68);
POLYGLUE_LAYOUT(offsetof(polyglue_async_invocation, arguments) == 72);
POLYGLUE_LAYOUT(sizeof(polyglue_payload) == 16 && POLYGLUE_ALIGNOF(polyglue_payload) == 8);
POLYGLUE_LAYOUT(offsetof(polyglue_payload, data) == 0);
POLYGLUE_LAYOUT(offsetof(polyglue_payload, destroy) == 4);
POLYGLUE_LAYOUT(offsetof(polyglue_payload, size) == 8);
POLYGLUE_LAYOUT(sizeof(polyglue_bootstrap_table) == 412 && POLYGLUE_ALIGNOF(polyglue_bootstrap_table) == 4);
POLYGLUE_LAYOUT(sizeof(polyglue_bytes_view) == 16 && POLYGLUE_ALIGNOF(polyglue_bytes_view) == 8);
POLYGLUE_LAYOUT(offsetof(polyglue_bytes_view, data) == 0);
POLYGLUE_LAYOUT(offsetof(polyglue_bytes_view, size) == 8);
POLYGLUE_LAYOUT(sizeof(polyglue_context_options) == 224 && POLYGLUE_ALIGNOF(polyglue_context_options) == 8);
POLYGLUE_LAYOUT(offsetof(polyglue_context_options, header) == 0);
POLYGLUE_LAYOUT(offsetof(polyglue_context_options, providers) == 8);
POLYGLUE_LAYOUT(offsetof(polyglue_context_options, operations) == 24);
POLYGLUE_LAYOUT(offsetof(polyglue_context_options, values) == 40);
POLYGLUE_LAYOUT(offsetof(polyglue_context_options, references) == 56);
POLYGLUE_LAYOUT(offsetof(polyglue_context_options, attachments) == 72);
POLYGLUE_LAYOUT(offsetof(polyglue_context_options, streams) == 88);
POLYGLUE_LAYOUT(offsetof(polyglue_context_options, data) == 104);
POLYGLUE_LAYOUT(offsetof(polyglue_context_options, ownedBytes) == 120);
POLYGLUE_LAYOUT(offsetof(polyglue_context_options, temporaryBytes) == 136);
POLYGLUE_LAYOUT(offsetof(polyglue_context_options, accessLeases) == 152);
POLYGLUE_LAYOUT(offsetof(polyglue_context_options, attachmentRoots) == 168);
POLYGLUE_LAYOUT(offsetof(polyglue_context_options, attachmentQueuedBytes) == 184);
POLYGLUE_LAYOUT(offsetof(polyglue_context_options, streamQueuedBytes) == 200);
POLYGLUE_LAYOUT(offsetof(polyglue_context_options, traceEnabled) == 216);
POLYGLUE_LAYOUT(offsetof(polyglue_context_options, reserved) == 220);
POLYGLUE_LAYOUT(sizeof(polyglue_context_counts) == 96 && POLYGLUE_ALIGNOF(polyglue_context_counts) == 8);
POLYGLUE_LAYOUT(offsetof(polyglue_context_counts, header) == 0);
POLYGLUE_LAYOUT(offsetof(polyglue_context_counts, providers) == 8);
POLYGLUE_LAYOUT(offsetof(polyglue_context_counts, data) == 56);
POLYGLUE_LAYOUT(offsetof(polyglue_context_counts, ownedBytes) == 64);
POLYGLUE_LAYOUT(offsetof(polyglue_context_counts, temporaryBytes) == 72);
POLYGLUE_LAYOUT(offsetof(polyglue_context_counts, queuedBytes) == 80);
POLYGLUE_LAYOUT(offsetof(polyglue_context_counts, accessLeases) == 88);
POLYGLUE_LAYOUT(sizeof(polyglue_contract_id) == 32 && POLYGLUE_ALIGNOF(polyglue_contract_id) == 1);
POLYGLUE_LAYOUT(offsetof(polyglue_contract_id, digest) == 0);
POLYGLUE_LAYOUT(sizeof(polyglue_executor) == 20 && POLYGLUE_ALIGNOF(polyglue_executor) == 4);
POLYGLUE_LAYOUT(offsetof(polyglue_executor, header) == 0);
POLYGLUE_LAYOUT(offsetof(polyglue_executor, cookie) == 8);
POLYGLUE_LAYOUT(offsetof(polyglue_executor, isCurrent) == 12);
POLYGLUE_LAYOUT(offsetof(polyglue_executor, destroy) == 16);
POLYGLUE_LAYOUT(sizeof(polyglue_limit) == 16 && POLYGLUE_ALIGNOF(polyglue_limit) == 8);
POLYGLUE_LAYOUT(offsetof(polyglue_limit, isSet) == 0);
POLYGLUE_LAYOUT(offsetof(polyglue_limit, reserved) == 4);
POLYGLUE_LAYOUT(offsetof(polyglue_limit, maximum) == 8);
POLYGLUE_LAYOUT(sizeof(polyglue_mutable_bytes_view) == 16 && POLYGLUE_ALIGNOF(polyglue_mutable_bytes_view) == 8);
POLYGLUE_LAYOUT(offsetof(polyglue_mutable_bytes_view, data) == 0);
POLYGLUE_LAYOUT(offsetof(polyglue_mutable_bytes_view, size) == 8);
POLYGLUE_LAYOUT(sizeof(polyglue_notification) == 12 && POLYGLUE_ALIGNOF(polyglue_notification) == 4);
POLYGLUE_LAYOUT(offsetof(polyglue_notification, data) == 0);
POLYGLUE_LAYOUT(offsetof(polyglue_notification, notify) == 4);
POLYGLUE_LAYOUT(offsetof(polyglue_notification, destroy) == 8);
POLYGLUE_LAYOUT(sizeof(polyglue_provider_call) == 40 && POLYGLUE_ALIGNOF(polyglue_provider_call) == 8);
POLYGLUE_LAYOUT(offsetof(polyglue_provider_call, pin) == 0);
POLYGLUE_LAYOUT(offsetof(polyglue_provider_call, table) == 32);
POLYGLUE_LAYOUT(offsetof(polyglue_provider_call, cookie) == 36);
POLYGLUE_LAYOUT(sizeof(polyglue_provider_descriptor) == 60 && POLYGLUE_ALIGNOF(polyglue_provider_descriptor) == 4);
POLYGLUE_LAYOUT(offsetof(polyglue_provider_descriptor, header) == 0);
POLYGLUE_LAYOUT(offsetof(polyglue_provider_descriptor, contract) == 8);
POLYGLUE_LAYOUT(offsetof(polyglue_provider_descriptor, table) == 40);
POLYGLUE_LAYOUT(offsetof(polyglue_provider_descriptor, cookie) == 44);
POLYGLUE_LAYOUT(offsetof(polyglue_provider_descriptor, destroy) == 48);
POLYGLUE_LAYOUT(offsetof(polyglue_provider_descriptor, viewCount) == 52);
POLYGLUE_LAYOUT(offsetof(polyglue_provider_descriptor, views) == 56);
POLYGLUE_LAYOUT(sizeof(polyglue_provider_view) == 36 && POLYGLUE_ALIGNOF(polyglue_provider_view) == 4);
POLYGLUE_LAYOUT(offsetof(polyglue_provider_view, contract) == 0);
POLYGLUE_LAYOUT(offsetof(polyglue_provider_view, table) == 32);
POLYGLUE_LAYOUT(sizeof(polyglue_service_key) == 56 && POLYGLUE_ALIGNOF(polyglue_service_key) == 8);
POLYGLUE_LAYOUT(offsetof(polyglue_service_key, identity) == 0);
POLYGLUE_LAYOUT(offsetof(polyglue_service_key, contract) == 16);
POLYGLUE_LAYOUT(offsetof(polyglue_service_key, tableSize) == 48);
POLYGLUE_LAYOUT(sizeof(polyglue_stream_event) == 24 && POLYGLUE_ALIGNOF(polyglue_stream_event) == 8);
POLYGLUE_LAYOUT(offsetof(polyglue_stream_event, kind) == 0);
POLYGLUE_LAYOUT(offsetof(polyglue_stream_event, status) == 4);
POLYGLUE_LAYOUT(offsetof(polyglue_stream_event, item) == 8);
POLYGLUE_LAYOUT(sizeof(polyglue_token) == 32 && POLYGLUE_ALIGNOF(polyglue_token) == 8);
POLYGLUE_LAYOUT(offsetof(polyglue_token, origin) == 0);
POLYGLUE_LAYOUT(offsetof(polyglue_token, context) == 16);
POLYGLUE_LAYOUT(offsetof(polyglue_token, ticket) == 24);
POLYGLUE_LAYOUT(sizeof(polyglue_trace_event) == 40 && POLYGLUE_ALIGNOF(polyglue_trace_event) == 8);
POLYGLUE_LAYOUT(offsetof(polyglue_trace_event, context) == 0);
POLYGLUE_LAYOUT(offsetof(polyglue_trace_event, attachment) == 8);
POLYGLUE_LAYOUT(offsetof(polyglue_trace_event, operation) == 16);
POLYGLUE_LAYOUT(offsetof(polyglue_trace_event, elapsedNanoseconds) == 24);
POLYGLUE_LAYOUT(offsetof(polyglue_trace_event, transition) == 32);
POLYGLUE_LAYOUT(offsetof(polyglue_trace_event, status) == 36);
POLYGLUE_LAYOUT(sizeof(polyglue_uuid) == 16 && POLYGLUE_ALIGNOF(polyglue_uuid) == 1);
POLYGLUE_LAYOUT(offsetof(polyglue_uuid, bytes) == 0);
#else
#error "PolyGlue supports only the p64 and p32 layout profiles"
#endif

#undef POLYGLUE_LAYOUT
#undef POLYGLUE_ALIGNOF

#endif
