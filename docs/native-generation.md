# Generate C and C++ bindings

PolyGlue's C and C++ backends accept one source module with public records and synchronous or async interface operations. Fields, arguments and results can use booleans, fixed-width integers, floating-point scalars, closed enums, flags and nonempty records. Synchronous and async operations also accept `string` and `bytes`, including as record fields. Operations can return `void`. Unsupported declarations produce a diagnostic before publication.

Use the [calculator IDL](../examples/native/idl/calculator.idl) to try the implementation.

```bash
uv sync --locked
mkdir -p build
uv run --locked polyglue validate --config examples/native/module.yaml --target cpp
uv run --locked polyglue generate --config examples/native/module.yaml --target cpp --output build/generated-native
cmake -S examples/native -B build/consumer -DPOLYGLUE_GENERATED_DIR="$PWD/build/generated-native" -DPOLYGLUE_CPP_SAMPLE=ON -DCMAKE_BUILD_TYPE=Release
cmake --build build/consumer --parallel
ctest --test-dir build/consumer --output-on-failure
```

The C target emits `polyglue-native.h` with record layouts, typed provider tables and calls. The C++ target includes that header and adds `polyglue-native.hpp` with native records, abstract provider classes and consumers. By default, it derives the C++ namespace from the IDL module in snake case. Set `targets.cpp.namespace` in `module.yaml` to use a public namespace such as `app::async_example`. The IDL name and C contract stay the same. [Async example manifest](../examples/native-async/module.yaml)

Every target also writes `polyglue-abi.json`, a planned ABI inventory with the size, alignment, field offsets, ownership and legal tags of each generated C type for the `p64` and `p32` pointer profiles. The `p32` profile assumes 8-byte `uint64_t` alignment, as on WASM32 and arm64_32. The C header asserts the same values with static assertions, so a compiler with a different layout, such as 32-bit x86 with 4-byte `uint64_t` alignment, rejects the header. The inventory stays planned until the ABI freeze.

C++ providers implement the declared abstract class. `bind` transfers the provider on success. `connect` retains an independent ticket for the returned proxy. C wrappers return `polyglue_status`. C++ proxies translate unsuccessful invocation statuses to `polyglue::RuntimeError`.

The output bundle includes the native [support sources](native-support.md) from the installed generator and a manifest with SHA-256 hashes. Use the bundled `support/CMakeLists.txt` from your native project and link `PolyGlue::runtime` for C or `PolyGlue::cpp` for C++. Native compilation can run independently of the generator.

The C ABI represents IDL `bool` as a `uint8_t` with value `0` or `1`. Generated calls reject other byte values before provider entry, including inside nested records. Invalid bytes in provider results fail the invocation. The C++ facade uses native `bool`. An IDL `uint8` still accepts its full byte range.

The native targets also support closed enums and flags in synchronous and async calls. C represents each enum as an `int32_t` typedef and each flags value as a `uint32_t` typedef, with named constants for the declared members. The C++ facade uses a scoped enum and a typed flags class. The flags class supports bitwise operations, exposes the mask through `bits()` and checks raw masks in `fromBits()`. Zero denotes an empty mask. Generated calls reject unknown enum values and flag bits, including inside nested records. Enum and flag member assignments participate in ABI contract validation.

Choose a dedicated output directory under an existing parent. PolyGlue replaces a bundle only when its manifest identifies the same module and target and its contents are owned. Identical runs preserve existing files. Review edited artifacts before passing `--overwrite-owned`. Use a separate directory when selecting a different target.

## Text and bytes

`string` carries strict UTF-8 with explicit byte length, including embedded NUL. `bytes` carries independent binary data. In C++, use `std::string` and `std::vector<std::uint8_t>` directly in the consumer and provider signatures.

- In C, pass a `polyglue_bytes_view` for each text or binary argument. Keep its range readable and stable until the call returns. The generated wrapper validates and snapshots these arguments before it enters the provider method. The provider's read-only input views expire when the method returns.
- A C provider with a text or binary result calls the generated `submit(result_cookie, value)` callback once on the invocation thread, while its result views are readable and stable. The callback copies the result synchronously. The provider can return the callback's status directly.
- A C consumer zero-initializes its result before calling. On success, read each returned ticket through `polyglue_value_read` with the expected value kind. Clear a single ticket with `polyglue_value_clear` or an owning record with its generated `_clear` function. This releases its tickets through the creating runtime and zeros the output for reuse.

The generated wrapper limits each value to 64 MiB and the combined input and output payload in an invocation to 256 MiB. The [messages example](../examples/native-values/messages.idl) tests empty values, embedded NUL, Unicode and nested text and byte fields in both call directions.

```bash
mkdir -p build
uv run --locked polyglue generate --config examples/native-values/module.yaml --target cpp --output build/generated-values
cmake -S examples/native-values -B build/value-consumer -DPOLYGLUE_GENERATED_DIR="$PWD/build/generated-values" -DPOLYGLUE_CPP_SAMPLE=ON -DCMAKE_BUILD_TYPE=Release
cmake --build build/value-consumer --parallel
ctest --test-dir build/value-consumer --output-on-failure
```

## Interface references

An interface without async operations can appear as a parameter, a result or a record field. C passes it as a `polyglue_token` provider owner ticket. A parameter borrows the ticket for the call, so a provider that keeps it calls `polyglue_provider_retain`. A result or a field of a returned record transfers an owned ticket, which the caller releases with `polyglue_provider_clear`. Empty tickets are rejected with `POLYGLUE_INVALID_ARGUMENT`.

C++ uses `std::shared_ptr<Interface>`. When a ticket refers back to a C++ provider bound by the same bindings, the caller receives the original object, so a provider passed A→B→A comes back as itself. Other tickets become proxies, and a proxy passed onward forwards its own ticket instead of wrapping itself again. C++ providers and proxies hold a context reference created with `polyglue_context_reference`, so providers returned from calls are bound in the same context. Context close waits for those references like any other owner. See `examples/native-interfaces` for a sanitizer-checked consumer.

`optional<I>`, `list<I>` and `Result<I, E>` also carry references, alone or inside records. C names the wrapper after the interface, such as `polyglue_<module>_optional_interface_greeter` and `polyglue_<module>_list_interface_greeter`. An input view borrows each ticket for the call, and an owned wrapper holds one retained ticket per present reference, which its `_clear` function releases. C++ uses `std::optional<std::shared_ptr<I>>`, `std::vector<std::shared_ptr<I>>` and `polyglue::Result<std::shared_ptr<I>, E>` with the same identity rules. See `examples/native-reference-values`. An async operation also accepts and returns a direct reference to an interface without async operations. The async start retains each reference argument until execution ends, and a returned reference is retained in the completion until delivery retains one for the caller. A C++ provider that completes with its own object exports it in the operation's context, and identity holds in both directions. See `examples/native-async-references`. References nested in async arguments or results, references to interfaces with async operations, callbacks in optionals, lists and `Result`, and references on other targets are not generated yet.

## Callbacks

A synchronous `callback` declaration such as `callback Progress(done: int64, total: int64): bool;` can be a parameter of a synchronous operation. C generates a one-entry table `polyglue_<module>_callback_progress_table`, a bind function and the call function `polyglue_<module>_call_progress_invoke`, and passes the callback as a `polyglue_token` provider owner. C++ maps it to `using Progress = std::function<bool(int64_t, int64_t)>`.

`@ownership` on the parameter selects the lifetime:

| Annotation | Lifetime |
| --- | --- |
| `@ownership("scoped")` or none | The generated C call leases the callback for the call and revokes the lease when the call returns. Later invocations fail with `POLYGLUE_STALE_HANDLE`, and copies cannot extend the lease |
| `@ownership("retained")` | The provider receives the owner ticket and may retain it. A C++ `std::function` keeps one shared reference and releases it once when the last copy is destroyed |
| `@ownership("one-shot")` | The lease admits exactly one invocation. Another fails with `POLYGLUE_INVALID_STATE` |

A callback runs inline in the calling context. A callback bound in an attachment checks that attachment's owner executor, so an invocation from another domain fails with `POLYGLUE_WRONG_EXECUTOR` before entry and never queues or blocks, whatever the affinity of the provider that invokes it. See `examples/native-callbacks`. Async callbacks, callbacks in records, results, optionals and lists, callback signatures that carry interface references or callbacks, and callbacks on other targets are not generated yet.

## Cancellation tokens

An operation can declare one `CancellationToken` parameter. C passes the token ticket, which the provider borrows for the call. The generated call checks the token first and returns `POLYGLUE_CANCELLED` without entering the provider when it was already cancelled. An async start retains the token in its arguments until execution ends and observes it, so a later request cancels the operation, unless the caller passed another token to `_observing`. C++ uses `polyglue::CancellationToken`, a copyable owner of one retained ticket with `requested()`, and `polyglue::CancellationSource`, which alone can `cancel()`. Destroying a token or a source never cancels. Tokens in fields, results, optionals, collections, generic arguments and variant payloads, several tokens in one operation and tokens on the managed targets are not generated yet. See `examples/native-cancellation`.

## Overloads

Operations of one interface can share a name when their argument types differ. C gives each overload a stable symbol derived from its argument types, such as `find_uint64`, `find_string` and `find_void` for an overload without arguments, so `polyglue_<module>_call_directory_find_string` calls one of them. `@c.name` chooses another C name. C++ keeps real overloads, such as `find(uint64_t)` and `find(std::string)`. Overloads whose C++ parameters map to the same types, such as `bytes` and `list<uint8>` or two callbacks, fail unless `@cpp.name` separates them. An operation that overloads an inherited name and overloads on the managed targets are not generated yet. See `examples/native-overloads`.

## Explicit names

`@c.name("...")` replaces the derived stem of a C name on a declaration, field, parameter, operation, enum value, variant case or constant. The module prefix and the kind segment stay, so `@c.name("account")` on a record gives `polyglue_<module>_value_account`. Every target includes the C header, so the C name applies to every target. `@cpp.name("...")` replaces the C++ name, including the naming policy's case and affixes, and applies only to the C++ target. Both take a valid C and C++ identifier, and collisions are still reported. Annotations of other targets, such as `@swift.name`, are validated and ignored. See `examples/native-names`.

## Generic records

Each concrete use of a generic record, such as `Page<User>` or `Page<Page<int32>>`, generates one record for the module that owns it, collected from every reachable signature and field. C names it after the definition and its arguments, such as `polyglue_directory_value_page_user`. C++ declares the primary template `template <typename T> struct Page;` and defines each instance as an explicit specialization, so consumers write `Page<User>`. `specialize Page<User> as UserPage;` adds the C typedef `polyglue_directory_value_user_page` and the C++ alias `using UserPage = Page<User>;` without a second record. A private specialization only selects the owner. Instances are part of the contract fingerprints under their canonical name. Instances owned by another module, generic records defined in another module, arguments that are interface references, callbacks, buffers, streams, optionals or lists of records, and generic records on the managed targets are not generated yet. See `examples/native-generics`.

## Interface inheritance

`interface Child : Parent` generates a C table whose `base` member is the parent's table, so a C provider fills the inherited operations inside the nested base tables. `<child>_bind` advertises one base view per ancestor, and callers of an inherited operation use the declaring interface's call function, such as `polyglue_zoo_call_named_name`, with the derived owner. A call through an interface that the provider does not offer fails with `POLYGLUE_INCOMPATIBLE_CONTRACT`. C++ generates `class Child : public Parent`. Passing a derived provider where a base is expected keeps the same provider, and a C++ provider comes back as the original object. `Child::cast(base)` returns the same provider as the derived interface when it offers that view and no value otherwise, using `polyglue_provider_supports` for providers of another language and never guessing from runtime types. A redeclared inherited operation keeps its declaring interface. Inheritance of async interfaces, bases from another module, operations that overload an inherited name and inheritance on the managed targets are not generated yet. See `examples/native-inheritance`.

## Constants

A public `const` of a scalar, `bool`, `string`, enum or flags type, or a list or array of them, becomes an immutable native constant with its value evaluated at generation time. C emits `POLYGLUE_<MODULE>_<NAME>`. Integers, booleans, enums, flags and floats are macros, so they work in `switch` labels, array sizes and static assertions. Integers keep exact int64 and uint64 extremes, and floats are hexadecimal literals that keep their exact bits, including `-0`. Text is a `static const polyglue_bytes_view`, and lists and arrays are `static const` views over private storage, with a null pointer and count zero when empty. C++ emits `inline constexpr` scalars, enums and flags, `inline constexpr std::string_view` text and `inline const std::vector` lists and arrays, named by `targets.cpp.naming.constants`, which defaults to SCREAMING_SNAKE_CASE. Constants are part of the contract fingerprints. Optional, bytes and record constants, and constants on the managed targets, are not generated yet. See `examples/native-constants`.

## Dates, timestamps and durations

`date` crosses as `polyglue_date`, a count of days since 1970-01-01 in the proleptic Gregorian calendar, limited to years 0001 to 9999. `timestamp` crosses as `polyglue_timestamp`, UTC microseconds since 1970-01-01T00:00:00Z without leap seconds. `duration` crosses as `polyglue_duration`, signed nanoseconds. The C call rejects a date outside the range with `POLYGLUE_INVALID_ARGUMENT` on input and `POLYGLUE_INVALID_DESCRIPTOR` on output. C++ uses `std::chrono::year_month_day`, `polyglue::Timestamp`, which is `std::chrono::sys_time<std::chrono::microseconds>`, and `std::chrono::nanoseconds`. An impossible calendar date such as February 30 fails with `POLYGLUE_CONVERSION_FAILED`. No conversion reads the host time zone. The managed targets do not generate these types yet. See `examples/native-time`.

## Variants

A `variant` crosses as its zero-based case tag plus the active payload. C generates a struct with `tag` and a `payload` union, a `POLYGLUE_<MODULE>_VARIANT_<NAME>_<CASE>` constant per case, and an owned form with `initialized` when a payload owns text, bytes or lists. The generated call checks the tag and only the active payload, so an unknown tag fails with `POLYGLUE_INVALID_ARGUMENT` on input and `POLYGLUE_INVALID_DESCRIPTOR` on output. C++ generates a struct whose `value` is a `std::variant` of named case wrappers, such as `Response::Success{user}` or `Response::NotFound{}`. Repeated payload types and several payload-free cases stay distinct, and a payload-free case is never confused with an absent optional. Variants can be fields, parameters, results, optional payloads and list elements. Variant payloads with interface references, callbacks or buffers and variants on the managed targets are not generated yet. See `examples/native-variants`.

## Lists of records

`list<Record>` can be a parameter, a result or a record field. C passes a view of an element pointer and a count, and a result owns an array of owned elements that `_clear` releases. The generated call snapshots every element and its text and bytes before the provider runs. A result copy that fails on one element releases the elements already copied and returns the failure. C++ uses `std::vector<Record>`. Recursive lists, such as a record that lists itself, and lists of records on the managed targets are not generated yet. See `examples/native-record-lists`.

## Sets and maps

`set<K>` and `map<K, V>` take bool, integer, string and enum keys. C passes a set as an array of keys and a map as an array of `_entry` structs with `key` and `value`, named like `polyglue_<module>_set_string` and `polyglue_<module>_map_6_string_int32`, with owned forms that `_clear` releases. The boundary sorts the keys, so a duplicate fails with `POLYGLUE_INVALID_ARGUMENT` on input and `POLYGLUE_INVALID_DESCRIPTOR` on output, with no last-wins policy. Text keys compare by their exact UTF-8 bytes, so differently normalized spellings stay distinct. Map values can be any type a record field can hold except callbacks, cancellation tokens and streams. C++ uses `std::set<K>` and `std::map<K, V>`. Iteration order is not part of the contract. uuid keys and sets and maps on the managed targets are not generated yet. See `examples/native-keyed`.

## Nested collections and optional elements

A list can hold optionals and inner lists, such as `list<optional<int32>>`, `list<optional<string>>`, `list<list<int32>>`, `list<array<bool>>` and `list<list<Record>>`. C uses the same element-array layout as lists of records, named after the element, such as `polyglue_<module>_list_optional_int32` and `polyglue_<module>_list_list_int32`, and an element type is emitted before the list that holds it. An absent element stays absent in both directions. A result copy that fails at a later element releases the elements already copied. C++ uses `std::vector<std::optional<T>>` and `std::vector<std::vector<T>>`. Nested collections on the managed targets are not generated yet. See `examples/native-nested`.

## Buffers

`DataView` and `MutableDataView` are borrowed for one synchronous call. C passes them as `polyglue_bytes_view` and `polyglue_mutable_bytes_view`, and C++ as `std::span<const std::uint8_t>` and `std::span<std::uint8_t>`. Type validation rejects them anywhere else.

`DataRef` is a shared owning buffer reference that can be a parameter, a result or a record field. C passes it as a `polyglue_token` owner: a parameter borrows it, and a result or returned field holds a retained owner that the caller clears with `polyglue_data_clear`. C++ uses `polyglue::DataRef`. Copying the handle retains the same storage, `read` and `write` run scoped access, and `bytes()` is the explicit copy. Passing a reference never copies bytes, which `polyglue_data_copy_count` proves in `examples/native-buffers`. `optional<DataRef>`, `list<DataRef>` and `Result<DataRef, E>`, alone or inside records, hold one retained owner per present reference, released by their `_clear` functions. An async operation retains a direct `DataRef` argument in its arguments until execution ends, and its completion payload retains a `DataRef` result until delivery gives the caller its own owner, so neither copies bytes. See `examples/native-data-values`. `DataRef` nested in async arguments or results, views outside synchronous parameters, and buffers on the managed targets are not generated yet.

## Streams

A synchronous operation can return `Stream<T>` for scalars, enums, flags, text, bytes, lists, optionals and records, including records of a dependency module. The C call returns an owned stream source ticket. `polyglue_<module>_stream_<element>_offer` copies a typed item into the stream, and `_take` returns a typed event that holds either an item or the end with its terminal status. An element with text, bytes or lists is copied into one owned snapshot, which the event keeps until `_event_clear` releases it. The stream releases items it drops, and an abandoned stream releases its queue. Enum and flags items are checked on both sides. A direct `DataRef` or interface element is retained per item and released when the event is cleared or the item is dropped, and a C++ producer exports its own providers in the stream's context. An async operation can return a stream: the completion takes the source, delivery moves it to the caller once, and an unclaimed result releases it. C++ completes such an operation with `completion.complete(std::move(source))`. See `examples/native-async-streams`. Elements with nested references, callbacks, views or streams are not generated yet. The [native support guide](native-support.md#streams) describes demand, capacity and termination.

C++ returns `polyglue::StreamSource<T, Codec>`. `subscribe()` claims the single subscription, `request(n)` grants demand and `next()` waits for the next item, returns no value after a normal end, and throws `polyglue::RuntimeError` for a failure or cancellation. A provider creates a stream with `polyglue::make_stream<Source>(context, capacity)`, returns the source and keeps the `StreamProducer`. `send(value)` waits for demand and capacity, and `end(status)` finishes the stream. See `examples/native-streams`.

Async operations that return streams, stream elements that own text, bytes, lists or interfaces, streams of another module's types and streams on the managed targets are not generated yet.

## C async operations

The [sensor IDL](../examples/native-async/operations.idl) contains async record, text and void operations alongside synchronous operations. Generate and run the C11 fixture with the companion support library.

```bash
mkdir -p build
uv run --locked polyglue generate --config examples/native-async/module.yaml --target c --output build/generated-async
cmake -S examples/native-async -B build/async-consumer -DPOLYGLUE_GENERATED_DIR="$PWD/build/generated-async" -DCMAKE_BUILD_TYPE=Release
cmake --build build/async-consumer --parallel
ctest --test-dir build/async-consumer --output-on-failure
```

- The consumer calls the generated `polyglue_<module>_call_<interface>_<method>` with an explicit context, provider, typed arguments and a zero-initialized operation output. The wrapper captures argument values and starts the operation on the calling thread. Success gives the consumer one operation ticket, which it releases with `polyglue_async_operation_release`.
- The provider implements the table entry with typed arguments by value and separate completion and execution tickets. By returning `POLYGLUE_OK` the provider takes responsibility for both tickets. It calls the generated `polyglue_<module>_async_<interface>_<method>_complete` with the typed value or `_fail` with a runtime status. The provider can finish inline or later. Call `polyglue_async_execution_end` after actual work stops, then release the execution and completion tickets. A dispatch failure before the provider takes either ticket is returned to the wrapper and delivered as the accepted operation's outcome.
- Register an optional `polyglue_async_watch` wakeup and call the generated `polyglue_<module>_async_<interface>_<method>_take` to materialize the ready result. `POLYGLUE_NOT_READY` leaves the outcome unclaimed. The output value is written only on success. `polyglue_async_cancel` cancels delivery, and the provider can check for cancellation with `polyglue_async_execution_cancelled`. The application owns when to drive delivery and how to schedule deferred work.
- Use the generated `polyglue_<module>_async_<interface>_<method>_start_completion` to receive the outcome through a typed completion function instead. It takes the context, provider, arguments, a function with the signature `void (void *user, polyglue_status status, Result *result)` and a user pointer. After a successful start, the function runs exactly once on the thread that completes the operation, with the result on `POLYGLUE_OK` and a null result otherwise. It owns an owned result and clears it. The wrapper releases the operation itself, and a failed start never runs the function.
- Use the generated `polyglue_<module>_async_<interface>_<method>_observing` entry to additionally observe a shared cancellation token from the same context. The ordinary call has independent cancellation. The [shared cancellation guide](native-support.md#shared-cancellation) covers the tickets and ownership rules.

When an async operation accepts text or bytes, the generated wrapper copies the input before admission. The C provider can read its input views until it acknowledges execution end. The typed `_complete` call copies its output before returning, so the provider can then reuse its buffers.

Async inputs and results each have a 256 MiB payload limit and a 64 MiB limit per text or byte value.

In C, zero-initialize the owned result before calling `_take`. Once it succeeds, use `polyglue_value_read` for scoped reads. Use `polyglue_value_clear` for a single value or the generated `_clear` function for a record. C++ consumers receive their text and bytes as owning `std::string` and `std::vector<std::uint8_t>` values from `get()`.

The [native support guide](native-support.md#native-async-operations) documents the underlying tickets and cleanup.

## C++ futures and provider completions

The C++20 fixture uses the same IDL and C ABI for calls in both directions between C and C++.

```bash
mkdir -p build
uv run --locked polyglue generate --config examples/native-async/module.yaml --target cpp --output build/generated-cpp-async
cmake -S examples/native-async -B build/cpp-async-consumer -DPOLYGLUE_GENERATED_DIR="$PWD/build/generated-cpp-async" -DPOLYGLUE_CPP_SAMPLE=ON -DCMAKE_BUILD_TYPE=Release
cmake --build build/cpp-async-consumer --parallel
ctest --test-dir build/cpp-async-consumer --output-on-failure
```

- A C++ consumer connects to an async-capable interface using an explicit context and a provider ticket. Calling its declared method captures the arguments and starts the operation before returning a move-only `polyglue::Future<T>`.
- `co_await` a future inside a C++20 coroutine. Awaiting a ready future continues without suspending. Otherwise the coroutine resumes inline on the thread that completes the operation, so no thread is created per call.
- `get()` waits on the calling thread and consumes the result once. `wait()` waits for readiness without taking the result. Use these blocking calls on an application thread that can wait while the provider makes progress. `cancel()` may run on another application thread while `get()` is pending. A cancelled `get()` throws `polyglue::RuntimeError` with `POLYGLUE_CANCELLED`. Keep the future alive and in place until both calls have returned. Dropping the future abandons delivery.
- An implementation of the generated `Sensor::Provider` receives the original arguments and a move-only `polyglue::Completion<T>`. It can call `complete(value)`, `complete()` for `void`, or `fail(status)`. Move the completion into a job owned by the application when work continues beyond the method call. Keep it alive until the job has stopped using the provider and arguments. Destruction acknowledges execution end and releases the tickets. Execution that ends without an outcome reports `POLYGLUE_PROVIDER_FAILED`.

The runtime creates no worker for these calls. A C++ shared-token facade and resuming coroutines on a host executor remain open.

## Business results

C11 and C++20 can return `Result<T, E>` from synchronous and async operations. Both branches support the currently generated scalar, enum, flags, text, bytes and record types. Use `Result<void, E>` for an operation with a payload-free success.

```cpp
const auto outcome = login->login(email, password).get();
if (outcome.isSuccess()) {
    showSession(outcome.value());
} else {
    showLoginError(outcome.error());
}
```

A C++ provider constructs a result with `Result<T, E>::success(value)` or `Result<T, E>::failure(error)`. Use `success()` for void. Use the runtime error path for a failed invocation. The C++ consumer receives those failures as `polyglue::RuntimeError`.

The generated C result uses tag `0` for success and tag `1` for business failure. A separate initialization field distinguishes an empty output slot from either valid branch. Providers use the generated branch factories. Consumers pass a zero-initialized owning output, check the invocation status before reading the tag and call the generated `_clear` function to release the active branch. [Login IDL](../examples/native-result/login.idl) · [C example](../examples/native-result/result-c.c) · [C++ example](../examples/native-result/result-cpp.cpp)

## Optional values

C++ maps `optional<T>` to `std::optional<T>`. Pass `std::nullopt` for absence or provide a value. The operation can complete with an absent result.

```cpp
auto missing = api->lookup(std::nullopt).get();
auto empty = api->lookup(std::string{}).get();
```

C providers use the generated `_none` and `_some` factories. For an owning C result, pass a zero-initialized output and check the call status before reading `present`. Call the generated `_clear` function when finished. [Preferences IDL](../examples/native-optional/preferences.idl) · [C fixture](../examples/native-optional/optional-c.c) · [C++ fixture](../examples/native-optional/managed-fixture.cpp)

For records with declared defaults, the C++ constructor takes required fields first, followed by defaulted and optional fields in IDL order. Omit trailing arguments to use their defaults. Pass `std::nullopt` to set an optional field to absent. C callers supply every field in the ABI record. [Record defaults fixture](../examples/native-optional/record-defaults.cpp)

## Scalar arrays

C++ uses `std::vector<T>` for numeric arrays and `polyglue::BoolArray` for boolean arrays. Arrays work in records, optionals, synchronous and asynchronous calls, and business results. A C++ record can use a literal or private constant as its array default.

```cpp
auto numbers = store->wide({UINT64_MAX, 9007199254740993ULL});
auto readings = store->measure("x", {0.5, -8.0}).get();
```

C inputs use generated descriptors with a typed pointer and element count. Read an owning array result with `polyglue_array_read`, then release it with `polyglue_value_clear` or the enclosing generated record, optional or result cleanup function. [Array IDL](../examples/native-arrays/arrays.idl) · [C fixture](../examples/native-arrays/array-fixture.c) · [C++ fixture](../examples/native-arrays/array-cpp.cpp)

## Lists of text and bytes

`list<string>` maps to `std::vector<std::string>`. `list<bytes>` maps to `std::vector<std::vector<std::uint8_t>>`. The bindings preserve order, duplicates and empty items. UTF-8 strings can contain embedded zero bytes. The lists work in records, optional values, calls and business results. C++ record defaults can use a list literal or a private constant.

```cpp
auto labels = store->names({"first", "", "first"});
auto later = store->later("x", {std::string("a\0b", 3), ""}).get();
```

C inputs use a generated descriptor containing an array of `polyglue_bytes_view` and its element count. The adapter captures the descriptors and their payloads before dispatch. Read an owning result with `polyglue_list_read` and release it with `polyglue_value_clear` or the enclosing value's generated cleanup function. [List IDL](../examples/native-lists/lists.idl) · [C fixture](../examples/native-lists/list-fixture.c) · [C++ fixture](../examples/native-lists/list-cpp.cpp)

## Scalar lists

C++ uses `std::vector<T>` for lists of booleans and fixed-width numbers. A boolean list uses `std::vector<bool>`. The adapter copies each boolean to a checked byte before passing the list to C. Scalar lists support optional values and C++ record defaults.

```cpp
auto choices = store->bits({true, false, true}).get();
auto scalars = store->scalars(lists::Scalars{});
```

C uses a generated descriptor with a typed pointer and count. Read a scalar list ticket with `polyglue_array_read` and the matching `POLYGLUE_LIST_*` kind. A scalar list and an array of the same element type carry distinct kinds. [List IDL](../examples/native-lists/lists.idl) · [Interop fixture](../examples/native-lists/list-cpp.cpp)

## Lists of enums and flags

C++ uses `std::vector<Mode>` and `std::vector<Access>` for `list<Mode>` and `list<Access>`. The C adapter checks every element against the declared enum or flags mask. The interface contract includes the list element declaration.

```cpp
auto modes = choices->confirm({Mode::Pending, Mode::Active, Mode::Pending}).get();
auto report = choices->report({Access::Remote | Access::Write});
```

C descriptors contain a pointer to the declared element type and a count. Read owning enum list tickets with `polyglue_array_read` and `POLYGLUE_LIST_I32`. Use `POLYGLUE_LIST_U32` for flags. Lists work in synchronous and asynchronous calls, records, optional fields, C++ defaults, and both business result branches. [IDL](../examples/native-lists/nominal/choices.idl) · [C fixture](../examples/native-lists/nominal/choices-fixture.c) · [C++ fixture](../examples/native-lists/nominal/choices-cpp.cpp)
