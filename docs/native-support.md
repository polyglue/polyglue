# Native support prototype

The C11 header `polyglue/abi.h` and C++20 library provide explicit context controls, native provider ownership tickets and synchronous invocation pins. The repository builds the prototype as the CMake target `PolyGlue::runtime`. C++ callers can link `PolyGlue::cpp` for typed RAII invocation pins. The ABI remains a candidate until the representative foreign-host tests in [the specification](../PROJECT.md#119-physical-abi-baseline) pass.

## Linking

Every C entry point is declared with `POLYGLUE_API` and the `POLYGLUE_CALL` calling convention, which is `__cdecl` on Windows. The runtime builds as a static library by default. Configure CMake with `-DPOLYGLUE_SHARED=ON` to build a shared library instead. It then exports only the `polyglue_` entry points, as a DLL on Windows, and keeps every private symbol hidden. Consumers that link `PolyGlue::runtime` receive the matching import definitions.

## Ownership and invocation

1. Open a context to acquire its unique control ticket. Control tickets authorize closing admission and releasing the drained context.
2. Create a provider with a native function table whose first member is `polyglue_abi_header`. Supply a contract digest, a cookie and a nonthrowing destruction callback. Successful creation takes the cookie's ownership. On failure the caller retains ownership. The table stays immutable and alive until the callback completes.
3. Retain a provider for each independent owner. A copied token preserves the original ticket, so only one release can consume it.
4. Enter an invocation with the expected contract and table size. A provider of a derived interface lists base views in its descriptor, at most `POLYGLUE_PROVIDER_MAX_VIEWS`, each a base contract and the base table embedded in its own table. The runtime copies the view list at creation, and entry with a base contract yields that view's table and the same cookie. `polyglue_provider_supports` checks whether a provider owner or lease offers a contract and table size without entering it, so it needs no executor and consumes no one-shot lease. Success yields a pinned table and cookie for the typed synchronous call. The native caller invokes the function and leaves the pin, or lets the C++ pin leave at scope exit. Borrow the table and cookie for that pin's lifetime.
5. Create a context reference with `polyglue_context_reference` from the control, an open attachment, a provider owner, an async completion, a stream producer or another reference when code must create providers later without holding close authority. `polyglue_provider_create` accepts the control or a reference. Release it with `polyglue_context_reference_release`.
6. Lease a provider for one scope with `polyglue_provider_lease`. A `POLYGLUE_LEASE_SCOPED` lease admits calls until `polyglue_provider_revoke`, and a `POLYGLUE_LEASE_ONE_SHOT` lease admits one call. A lease cannot be retained or released as an owner, and it keeps the provider alive until it is revoked.
7. Close the context to revoke admission. It reports `POLYGLUE_DRAIN_PENDING` while provider owners, context references, invocation pins, async or value tickets, active value reads or outstanding destruction callbacks remain. Release the control after the context drains.

A provider destruction callback runs on the caller of the last provider or invocation release. Its native owner selects a provider that can be destroyed on any participating thread. The runtime releases its internal lock before destruction, so callbacks can reenter it. The consumer supplies valid, aligned, nonoverlapping output storage and closes contexts before unloading code.

The candidate token has a 128-bit runtime origin, a 64-bit context ID and a 64-bit ticket field. The field uses five low bits for kind and a monotonically increasing sequence in the remaining bits. Zero is invalid. Externally owning tickets and internal invocation pins are validated separately and IDs are never reissued within one runtime instance. The prototype uses an origin initialized from native C++ entropy. Cross-image bootstrap and the portable WASM representation still require proof.

## Statuses and error details

Every fallible function returns a `polyglue_status`. `POLYGLUE_OK` is zero and means success or acceptance. `POLYGLUE_STATUS_LAST` is the highest defined status, and `polyglue_status_name` returns the symbolic name of a defined status without allocating, or a null pointer for an unknown value. `POLYGLUE_NOT_READY` reports that a polled operation has no outcome yet and is never terminal.

`polyglue/error-details.h` creates owned details from a failure status and UTF-8 operation, phase and message views of at most `POLYGLUE_MAX_ERROR_DETAIL_BYTES` bytes each. The output pointer must be null on entry. `POLYGLUE_RESOURCE_EXHAUSTED` leaves it null, so the original status survives an allocation failure. Read the copied fields with the accessors and destroy the details once with `polyglue_error_details_destroy`. C++ `polyglue::RuntimeError::what`, Swift `PolyGlueRuntimeError.name`, the Objective-C error description, Kotlin `PolyGlueRuntimeError.name`, Dart `PolyGlueError.name` and JavaScript `PolyGlueError.statusName` report the symbolic name.

## Attachments and shutdown

An attachment is one closable host execution domain inside a context. `polyglue_context_attach` from `polyglue/executor.h` creates one from the context control or a context reference and binds its owner executor. A provider created with the attachment as its scope belongs to it, and every invocation pin counts as an execution of that attachment.

`polyglue_attachment_close` revokes admission: new pins fail with `POLYGLUE_CLOSED_ATTACHMENT` and new providers cannot be created in it. It returns `POLYGLUE_OK` when the attachment has drained and `POLYGLUE_DRAIN_PENDING` while its providers or executions remain. `polyglue_attachment_await_closed` waits up to a timeout in milliseconds and returns `POLYGLUE_DRAIN_PENDING` when the drain is incomplete, so the caller can wait again. `polyglue_attachment_release` frees a closed and drained attachment.

An executor is a host scheduler described by `polyglue_executor`: an affinity test, a submit function and an optional destroy callback. The attachment owns an executor only after a successful attach or bind and destroys it outside the runtime lock when the attachment is released. `polyglue_attachment_bind_executor` adds `main` or a named executor, such as `io-pool`. Names are lowercase identifiers of at most 64 bytes, and `owner` is always the attach executor. `polyglue_attachment_is_current` runs the affinity test, and a headless attachment without `main` reports `POLYGLUE_UNAVAILABLE_PLATFORM`. `polyglue_attachment_submit` transfers a `polyglue_task` to the executor on `POLYGLUE_OK`, and the executor must then run or abandon it exactly once. Any rejection returns `POLYGLUE_SCHEDULER_REJECTED` and leaves the task with the caller. A synchronous `polyglue_provider_enter` into a provider of an attachment whose owner executor is not current fails with `POLYGLUE_WRONG_EXECUTOR` before entry and never blocks.

`polyglue_context_close` is the context shutdown. It closes every attachment of the context as well as the context itself, and `polyglue_context_await_closed` waits for the whole context to drain, including unreleased attachments and context references. Attachment creation either publishes an open attachment or returns a failure with no partial state.

## Owned text and byte values

The candidate C11 API in `polyglue/value.h` provides independent copies of binary bytes and UTF-8 text. A `polyglue_bytes_view` carries an address and an explicit 64-bit byte count. The caller keeps the source range readable and stable for each validation or copy. A zero-length view may use a null address. The prototype uses the specification's 64 MiB individual value limit. Per-context resource configuration remains open. [Generated C and C++ bindings](native-generation.md#text-and-bytes)

- `polyglue_value_validate` checks a view without copying. Text must encode Unicode scalar values as UTF-8, including any embedded zero bytes. Binary data may contain any byte sequence.
- `polyglue_value_copy` creates an owning ticket in an open context, an admitted synchronous invocation or a claimed async delivery before commit. Pass a zero-initialized output. A failed copy transfers no ticket.
- `polyglue_value_read` calls a native reader with a read-only view that is valid only until the reader returns. The reader runs on the calling thread outside the runtime lock. A concurrent release prevents later reads and preserves the allocation for any reader already admitted.
- `polyglue_value_release` frees ownership through the runtime that created the copy. Copying a ticket's bits preserves the same release right. A second release returns `POLYGLUE_STALE_HANDLE`. The context can drain after the last owner and reader are gone.
- `polyglue_value_clear` releases a ticket in an initialized owning slot and resets the slot to zero. Call it on a ticket you own or an empty slot.

## Owned scalar arrays

`polyglue/array.h` exposes contiguous views for booleans, fixed-width integers and IEEE-754 floats. Supply the element kind and count. Keep nonempty input storage valid, aligned and unchanged for the call. Booleans use one `uint8_t` per element with values 0 or 1. Each array is limited to `POLYGLUE_DEFAULT_MAX_VALUE_BYTES`.

`polyglue_array_copy` snapshots the elements into an owning ticket. Pass an empty output token. An invalid descriptor or a failed allocation leaves it empty. `polyglue_array_read` exposes the aligned data only for the duration of its callback. The callback receives the count and may read the data as the requested element type. A mismatched element kind fails before callback entry. Release the ticket with `polyglue_value_release` or `polyglue_value_clear`. [C11 fixture](../tests/native/array-buffer.c)

Generated C, C++, Dart Native, Kotlin, Objective-C, Swift and WebAssembly bindings use these functions for IDL arrays. [C and C++ bindings](native-generation.md#scalar-arrays) · [Dart bindings](dart-generation.md#scalar-arrays) · [Kotlin bindings](kotlin-generation.md#scalar-arrays) · [Objective-C bindings](objc-generation.md#scalar-arrays) · [Swift bindings](swift-generation.md#scalar-arrays) · [WebAssembly bindings](wasm-generation.md#scalar-arrays)

The same functions support scalar lists with the `POLYGLUE_LIST_*` scalar kinds defined in `polyglue/array.h`. These kinds share the element layouts and validation rules of the corresponding `POLYGLUE_SCALAR_*` array kinds. Each owning ticket accepts only the kind that created it. [C and C++ scalar lists](native-generation.md#scalar-lists) · [Swift scalar lists](swift-generation.md#scalar-lists)

## Owned lists of text and bytes

The candidate C11 API in `polyglue/list.h` copies ordered lists of strict UTF-8 text or binary data. Pass an array of `polyglue_bytes_view` descriptors and its element count. Keep the descriptors and their data valid until the copy returns. The list preserves empty elements and duplicates. Use `polyglue_list_payload_limit` to find how many payload bytes fit at a given element count. The 64 MiB value limit includes the internal table and the payload.

`polyglue_list_copy` returns one owning ticket. `polyglue_list_read` admits a scoped reader, and `polyglue_list_count` and `polyglue_list_get` give the reader access to individual items in order. The access pointer and each returned byte view expire when the reader returns. A release during the callback revokes the ticket while the active read still pins its data. Use `polyglue_value_release` or `polyglue_value_clear` to release the ticket. Generated C, C++ and Swift bindings use this API for `list<string>` and `list<bytes>`. [Native list bindings](native-generation.md#lists-of-text-and-bytes) · [Swift list bindings](swift-generation.md#lists-of-text-and-bytes) · [C11 fixture](../tests/native/list-buffer.c)

## Native async operations

The candidate C11 interface in `polyglue/async.h` supports hand-written adapters and [generated C async operations](native-generation.md#c-async-operations). It uses explicit context and provider tickets. The application's thread calls the start callback, and the adapter drives delivery via the claim API. Native adapters can opt into shared cancellation.

1. Call `polyglue_async_prepare` with a fixed provider, its expected ABI contract and table size, the individual operation's contract, an entry callback and an owned argument payload. Success retains the provider and clears the supplied payload descriptor. Failure leaves the descriptor with the caller. Use `{0}` for empty payload descriptors and output tickets or deliveries.
2. Call `polyglue_async_start` once, then release the prepared ticket. The first valid attempt consumes its start right, including when the context has closed or admission runs out of resources. On admission, the runtime reserves the operation, completion, execution and delivery tickets before calling the entry callback outside the runtime lock. A callback returning `POLYGLUE_OK` takes ownership of the completion and execution tickets and may use them inline. A callback returning an error leaves both tickets with the runtime and must have no outstanding access to the invocation resources. The admitted caller receives an operation ticket even when the provider rejects entry.
3. Submit the provider outcome with `polyglue_async_complete`. One submission is recorded. A valid ticket, matching operation contract and valid descriptor transfer the payload even when cancellation, abandonment or an earlier submission prevents publication. A rejected ticket, contract or descriptor leaves ownership with the caller. Use an empty payload for a non-OK outcome. Retain a completion ticket explicitly for each independent owner.
4. After the provider and its delegated work finish accessing the arguments and binding, call `polyglue_async_execution_end` and release the execution ticket. Ending execution without a submitted result records `POLYGLUE_PROVIDER_FAILED` if the operation is still pending. Release every completion ticket independently. Cancellation is cooperative and discoverable via `polyglue_async_execution_cancelled`.
5. Claim the provider outcome with `polyglue_async_delivery_claim` and the matching operation contract. A pending outcome returns `POLYGLUE_NOT_READY`. A successful claim grants one ticket that pins its data through materialization. Call `polyglue_async_delivery_commit` with `POLYGLUE_OK` to commit the provider outcome or with a materialization failure to commit that failure. `polyglue_async_observe` can then read the terminal status. Release the delivery ticket after all access to its data, even if cancellation wins the race against commit.

`polyglue_async_cancel` settles an uncommitted operation as `POLYGLUE_CANCELLED`. Releasing an uncommitted operation discards its delivery without requesting provider cancellation. Closing the context revokes prepared work and pending delivery and requests cooperative cancellation. Captured arguments and the provider remain pinned until actual execution ends. Payload destroy callbacks must be nonthrowing and safe on participating native threads. They run outside the runtime lock.

### Readiness notification

An operation has one optional native wakeup. Call `polyglue_async_watch` with an owning descriptor containing nonnull data, notify and destroy callbacks. `POLYGLUE_OK` transfers ownership and clears the descriptor. Other statuses leave the descriptor with the caller. A second registration or a registration after materialization was claimed returns `POLYGLUE_INVALID_STATE`. A closing context rejects new registrations with `POLYGLUE_CLOSED_CONTEXT`.

The runtime chooses the wakeup exactly once under the same lock that publishes results. If the outcome is already ready, the notify callback may run before registration returns. Otherwise the thread that publishes the provider outcome, cancels the operation or closes the context may call it. Notification and destruction run outside the lock. A wakeup signals that the application can try delivery. It does not commit the result and cancellation can still win before materialization commits.

Both callbacks must be nonthrowing and safe on any participating native thread. The notify callback can signal an application-owned executor or reenter the native API. Work submitted to an executor needs independent ownership of its data and must validate its host context before delivery. Releasing the operation revokes an unadmitted wakeup. A wakeup already admitted may finish after release, and drain includes its callback and destructor. The runtime destroys the descriptor exactly once, whether it fires or is revoked.

## Data references

`polyglue/data.h` provides shared byte buffers. `polyglue_data_allocate` creates zeroed storage, `polyglue_data_copy` copies bytes and `polyglue_data_adopt` takes trusted storage with a deleter, transferring it only on success. Each returns one owner ticket from a context control or reference, up to `POLYGLUE_MAX_OWNED_BUFFER_BYTES`.

- `polyglue_data_retain` adds an owner of the same range, and `polyglue_data_slice` adds an owner of a checked subrange of the same storage. Neither copies.
- `polyglue_data_read` runs a reader with a leased view outside every runtime lock. `polyglue_data_write` runs a writer with a mutable view only for the ticket that created the storage, while it is the only owner and no other access is active. During a write, no new owner, read or release is admitted.
- `polyglue_data_release` drops one owner. The storage and its deleter live until the last owner and the last access end, and the deleter runs outside the runtime lock. A context does not drain while data owners remain.
- `polyglue_data_copy_count` reports how many copies and bytes `polyglue_data_copy` made, so a test can prove that passing a reference copied nothing.

## Streams

`polyglue/stream.h` provides the core stream engine. `polyglue_stream_create` takes a context control or reference and a queue capacity from 1 to `POLYGLUE_STREAM_MAX_CAPACITY`, and returns a producer control and an owning source. The source admits exactly one `polyglue_stream_subscribe`.

- The consumer grants demand with `polyglue_stream_request`, which rejects zero and overflow. The producer's `polyglue_stream_offer` transfers an item only when a demand credit and queue capacity are free. Otherwise it returns `POLYGLUE_NOT_READY` and the producer keeps the item. Nothing is accepted before subscription.
- `polyglue_stream_take` returns items in order and then one `POLYGLUE_STREAM_END` event with the terminal status. `POLYGLUE_NOT_READY` means nothing is available yet.
- `polyglue_stream_watch` and `polyglue_stream_producer_watch` register one-shot wakeups that run outside every runtime lock, at once when progress is already possible. Register again after the next `POLYGLUE_NOT_READY`.
- `polyglue_stream_end` with `POLYGLUE_OK` lets the consumer drain accepted items before the end, and a failure status releases the items not yet taken. `polyglue_stream_cancel` releases pending items, suppresses the consumer wakeup and makes further offers return `POLYGLUE_CANCELLED`.
- `polyglue_stream_release` releases a producer, source or subscription ticket. Releasing an unclaimed source abandons the stream, releasing a live subscription cancels it, and releasing a producer that never ended fails the stream with `POLYGLUE_PROVIDER_FAILED`. A context does not drain while a stream ticket remains.

## Shared cancellation

`polyglue/cancellation.h` exposes a source that belongs to an explicit context. Use `polyglue_cancel_source_token` to obtain an independent observation ticket. Retain a token for each owner and release the tickets explicitly. Only the source can request cancellation. The request is permanent, and releasing the source leaves the existing token state intact.

`polyglue_cancel_token_subscribe` atomically checks that state and registers one owned `polyglue_notification`. If the source already requested cancellation, the callback may run inline before subscription returns. The descriptor transfers only on success. Release the observer even if its callback has already run. Release of a pending observer revokes its callback and destroys its data. If callback execution or destruction has already started, release returns `POLYGLUE_DRAIN_PENDING` and retains the ticket. Retry after the callback and destructor return. Keep callback and destructor code available through that drain. These functions run outside the runtime lock and must be safe on the native threads using the source.

`polyglue_async_start_observing` uses a token from the operation's context. An already requested token rejects the start with `POLYGLUE_CANCELLED` before calling the provider. Otherwise admission installs observation atomically. A later source request cancels uncommitted delivery for all observing operations. The provider can observe it through `polyglue_async_execution_cancelled`. Cancelling a single operation leaves the shared source and its other operations independent. The runtime keeps provider and argument ownership through actual execution in both cases.

Context close rejects new subscriptions and source requests and prevents new callback admission. A callback already admitted may finish. Use the existing tickets for observation and cleanup. Context drain includes outstanding source, token and observer tickets. C and C++ generate the IDL `CancellationToken` parameter, as the [generation guide](native-generation.md#cancellation-tokens) describes. Managed adapters and host executor integration remain open.

## Execute the native tests

```bash
cmake -S tests/native -B build/native -DCMAKE_BUILD_TYPE=Release
cmake --build build/native --parallel
ctest --test-dir build/native --output-on-failure
```

The native tests exercise a handwritten typed function table, synchronous calls racing with close, inline and deferred async completion, cancelled delivery during materialization, start racing with close and allocation failures before and after admission. See [native generation](native-generation.md) for the independent generated C and C++ consumer fixtures.

The Support workflow runs these tests under ASan, UBSan and TSan on macOS. On Linux it generates every C and C++ example and runs its fixtures with Clang under ASan, LeakSanitizer and UBSan, and separately under TSan. Before each Linux run, `tests/sanitizer-faults/run.sh` compiles a seeded fault for each sanitizer and requires its report, so a sanitizer that silently stops working fails the job. MemorySanitizer is not run, because it needs the whole program, including the C++ standard library, to be instrumented.
