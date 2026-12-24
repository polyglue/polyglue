# ⚙️ PolyGlue for C

PolyGlue reads your IDL files and writes the C11 header of your module, `calculator.h`, plus a small runtime library in a `support` folder. The header gives you plain C structs for your records, a table of function pointers for each interface, and one call function for each operation. You implement an interface by filling a table with your own functions. You call an interface by passing a handle to the generated call function. Any other language that PolyGlue supports can implement or call the same interface in the same process.

## 🛠️ Generate and Build

Put your IDL file next to a `module.yaml` that declares the `c` target.

📄 **IDL · Describe a Calculator That Adds Two Numbers**

```idl
record Operands {
    leftValue: int32;
    rightValue: int32;
}

record Answer {
    value: int64;
    nonnegativeRight: bool;
    ratio: float32;
    precision: float64;
}

interface Calculator {
    sum(input: Operands): Answer;
    reset(): void;
}
```

📄 **YAML · Declare the Calculator Module**

```yaml
module:
  name: calculator
sources: [calculator.idl]
targets:
  c: {}
```

Run the generator from a checkout of PolyGlue.

💻 **Shell · Generate the C Code**

```bash
uv run --locked polyglue generate --config calculator/module.yaml --target c --output build/generated-c
```

The output folder contains these files.

| Path | What it is |
| --- | --- |
| `calculator.h` | Your bindings. Include this header in your C code. |
| `calculator/` | One header for each record, enum, interface, callback and collection type, which `calculator.h` includes. |
| `support/` | The PolyGlue runtime sources and headers, with a `CMakeLists.txt` that builds them. |
| `polyglue-abi.json` | The size, alignment and field offsets of every generated C type. |
| `polyglue-manifest.json` | The list of generated files with their hashes. PolyGlue uses it to update the folder safely. |

A source file that needs one type can include only the header of that type. Each header includes what it needs, and its name is the IDL name in lowercase with hyphens. All constants of a module are in `calculator/constants.h`. Put only the output folder on the include path, never the `calculator` folder itself, because a record named `Time` creates `calculator/time.h`, which would hide the `time.h` of the system.

⚙️ **C · Include One Record**

```c
#include "calculator/operands.h"
```

Generated names start with the module name, such as `calculator_operands` and `calculator_calculator_add`. Names that start with `polyglue_` belong to the PolyGlue support library. Set `targets.c.prefix` in `module.yaml` to use another prefix, and `targets.c.include_prefix` to publish the header as `include/<prefix>/<module>.h`. See [configuration](../configuration.md) for every setting.

The runtime is written in C++20, so your project needs a C++20 compiler even when all your own code is C. This CMake file is based on [examples/native/CMakeLists.txt](../../examples/native/CMakeLists.txt), which CI builds and runs.

🛠️ **CMake · Add the Generated Code to Your CMake Project**

```cmake
cmake_minimum_required(VERSION 3.25)
project(MyApp LANGUAGES C CXX)

set(POLYGLUE_GENERATED_DIR "" CACHE PATH "Directory containing generated native bindings")
add_subdirectory("${POLYGLUE_GENERATED_DIR}/support" support)

add_executable(app main.c)
set_target_properties(app PROPERTIES C_STANDARD 11 C_STANDARD_REQUIRED ON C_EXTENSIONS OFF)
target_include_directories(app PRIVATE "${POLYGLUE_GENERATED_DIR}")
target_link_libraries(app PRIVATE polyglue::runtime)
```

💻 **Shell · Build the App With CMake**

```bash
cmake -S . -B build/app -DPOLYGLUE_GENERATED_DIR="$PWD/build/generated-c"
cmake --build build/app
```

The runtime builds as a static library by default. Pass `-DPOLYGLUE_SHARED=ON` to build it as a shared library.

The bundle also has a `polyglue-integration.cmake`. Instead of adding the support folder yourself, include that file and call `polyglue_attach(app)`. The [C++ guide](cpp.md#-use-the-integration-file) shows it.

## 💾 Contexts and Providers

Everything in PolyGlue happens inside a context. A context owns the providers and handles that you create in it. You open it once, use it, and close it at the end.

A provider is your implementation of an interface. You write one C function per operation, put the functions in the generated table, and bind the table. Binding gives you an owner handle of type `polyglue_token`. You pass that handle to the generated call functions. When you release the last owner handle, PolyGlue calls your `destroy` function with your cookie.

A `polyglue_token` is a small value that stands for an object PolyGlue owns, such as a context or a provider. C cannot hold a C++ object, so it holds the token and passes it to every call. Start each token empty with `POLYGLUE_TOKEN_INIT`, let a call fill it in, and release it when you are done, because C has no collector to do it for you.

Every function returns a `polyglue_status`, because C has no exceptions. `POLYGLUE_OK` means success. Any other value names what failed, and `polyglue_status_name` turns it into a readable name. The runtime functions and the generated calls also take a last `polyglue_error_details**` output that receives the reason for a failure, as [Error details](#-error-details) explains. Pass `NULL` when the status is enough.

`polyglue_context_open` takes the context options first. Pass `NULL` for a context without limits. To bound how many objects of a kind the context may hold at once, fill `polyglue_context_options` and set the limits you need. A limit counts only when `isSet` is 1, and a set limit must be at least 1. An unset limit leaves that kind unbounded. Creating one more object than a limit allows fails with `POLYGLUE_RESOURCE_EXHAUSTED` and creates nothing, and releasing an object frees its place again.

⚙️ **C · Open a Context With Limits**

```c
polyglue_context_options options = {{POLYGLUE_ABI_VERSION, sizeof(polyglue_context_options)}};
options.providers = (polyglue_limit){1, 0, 16};
options.operations = (polyglue_limit){1, 0, 64};

polyglue_token context = POLYGLUE_TOKEN_INIT;
polyglue_status status = polyglue_context_open(&options, &context, NULL);
```

The limits on live objects are `providers`, `operations`, `cancellations`, `values`, `references`, `attachments`, `streams` and `data`. Six more limits bound memory and access:

| Limit | What it bounds |
| --- | --- |
| `ownedBytes` | The bytes of all shared buffers. Slices and extra owners of a buffer add nothing, and memory you lend is yours. |
| `temporaryBytes` | The bytes of the live value buffers, which carry text, bytes and lists between languages. |
| `accessLeases` | The calls in progress, the leases and the reads and writes of shared buffers. |
| `attachmentRoots` | The implementations that one attachment keeps alive. |
| `attachmentQueuedBytes` | The arguments of the async operations that one attachment has not finished. |
| `streamQueuedBytes` | The items that wait in one stream. |

⚙️ **C · Limit the Memory of a Context**

```c
polyglue_context_options options = {{POLYGLUE_ABI_VERSION, sizeof(polyglue_context_options)}};
options.ownedBytes = (polyglue_limit){1, 0, 64 * 1024 * 1024};
options.streamQueuedBytes = (polyglue_limit){1, 0, 1024 * 1024};

polyglue_token context = POLYGLUE_TOKEN_INIT;
polyglue_status status = polyglue_context_open(&options, &context, NULL);
```

A full stream never loses an item. The offer returns `POLYGLUE_NOT_READY`, and `polyglue_stream_producer_watch` tells the producer when there is space for it. `polyglue_stream_producer_cancel_watch` tells the producer that its reader left, even while the producer waits for its own source. Only an item larger than the whole limit fails, with `POLYGLUE_RESOURCE_EXHAUSTED`.

To check that a test released everything it created, read the live objects of each kind with `polyglue_context_counts_read`. Fill the header, and the call fills one count per kind, with the same names as the limits, and also the bytes in use in `ownedBytes`, `temporaryBytes` and `queuedBytes` and the accesses in `accessLeases`. `polyglue_runtime_context` gives the context of the process runtime, which holds the service slots.

⚙️ **C · Read the Live Objects of a Context**

```c
polyglue_context_counts counts = {{POLYGLUE_ABI_VERSION, sizeof(polyglue_context_counts)}};
polyglue_status status = polyglue_context_counts_read(context, &counts, NULL);
```

To see what happened in a context, open it with `traceEnabled` set to 1. The context then keeps the last 1024 transitions: context opened and closing, attachment opened and closing, provider created, and async operation started, cancelling and completed. Each event has the context, attachment and operation IDs, the elapsed time since the context opened in nanoseconds and the completion status. It never holds a value or a handle. `polyglue_context_trace_read` moves the oldest events out and reports how many events the full log could not keep. Tracing is off by default.

⚙️ **C · Read the Trace of a Context**

```c
polyglue_context_options options = {{POLYGLUE_ABI_VERSION, sizeof(polyglue_context_options)}};
options.traceEnabled = 1;

polyglue_token context = POLYGLUE_TOKEN_INIT;
polyglue_status status = polyglue_context_open(&options, &context, NULL);

polyglue_trace_event events[64];
uint32_t count = 0;
uint64_t dropped = 0;
status = polyglue_context_trace_read(context, events, 64, &count, &dropped, NULL);

for (uint32_t index = 0; index < count; ++index) {
    printf("%llu %u %u\n", (unsigned long long)events[index].elapsedNanoseconds, events[index].transition, events[index].status);
}
```

This complete program implements the calculator above in C and calls it from C. It is a short version of [examples/native/calculator-fixture.c](../../examples/native/calculator-fixture.c) and [examples/native/calculator-c.c](../../examples/native/calculator-c.c).

⚙️ **C · Implement the Calculator and Call It**

```c
#include <stdio.h>

#include "calculator.h"

static polyglue_status POLYGLUE_CALL sum(void *cookie, calculator_operands input, calculator_answer *result, polyglue_error_details **details) {
    (void)cookie;
    (void)details;

    if (input.leftValue < 0) {
        return POLYGLUE_PROVIDER_FAILED;
    }

    result->value = (int64_t)input.leftValue + input.rightValue;
    result->nonnegativeRight = input.rightValue >= 0;
    result->ratio = 0.0f;
    result->precision = 0.0;
    return POLYGLUE_OK;
}

static polyglue_status POLYGLUE_CALL reset(void *cookie, polyglue_error_details **details) {
    (void)cookie;
    (void)details;
    return POLYGLUE_OK;
}

static void POLYGLUE_CALL destroy(void *cookie) {
    (void)cookie;
}

int main(void) {
    static const calculator_calculator_table table = {
        {POLYGLUE_ABI_VERSION, sizeof(calculator_calculator_table)},
        sum,
        reset,
    };
    polyglue_token context = POLYGLUE_TOKEN_INIT;
    polyglue_token calculator = POLYGLUE_TOKEN_INIT;

    if (polyglue_context_open(NULL, &context, NULL) != POLYGLUE_OK) {
        return 1;
    }

    if (calculator_calculator_bind(context, &table, NULL, destroy, &calculator) != POLYGLUE_OK) {
        return 1;
    }

    const calculator_operands input = {40, 2};
    calculator_answer answer = {0};
    const polyglue_status status = calculator_calculator_sum(calculator, input, &answer, NULL);

    if (status == POLYGLUE_OK) {
        printf("%lld\n", (long long)answer.value);
    } else {
        printf("failed: %s\n", polyglue_status_name(status));
    }

    polyglue_provider_release(calculator, NULL);
    polyglue_context_close(context, NULL);
    polyglue_context_release(context, NULL);
    return status == POLYGLUE_OK ? 0 : 1;
}
```

The same pattern applies to every interface.

| Generated name | Use |
| --- | --- |
| `<module>_<interface>_table` | The table you fill with your functions. The first member is always `{POLYGLUE_ABI_VERSION, sizeof(table)}`. |
| `<module>_<interface>_bind` | Creates a provider from your table, cookie and `destroy` function. |
| `<module>_<interface>_contract` | Returns the contract ID of the interface. |
| `<module>_<interface>_service_key` | Returns the key of the interface's service slot. |
| `<module>_<interface>_<operation>` | Calls one operation through an owner handle. |

The handle can point to a provider written in any language, not only C. A failed call leaves your output zeroed. A provider returns `POLYGLUE_PROVIDER_FAILED` to report a failure, and the caller receives that status. Release every provider before you close the context, then release the context.

## 🗂️ Share Services with Service Slots

You can pass provider handles around directly. When one part of a program provides a service and another part needs to find it, use the service slots from `polyglue/service.h`.

Every interface has one service slot for the whole process. Any language can set an implementation in it, and the last one set wins. The generated `_service_key` function names the slot. It holds the interface name as `<module>.<Interface>`, so a service set from Swift, Kotlin or C++ is found from C.

The slots live in the process runtime. `polyglue_runtime_attachment` attaches your code to it and creates it the first time you call it. Bind your provider in that attachment, set it, and release your handle. The slot keeps its own reference.

⚙️ **C · Put the Calculator in Its Service Slot**

```c
#include <polyglue/service.h>

const polyglue_service_key key = calculator_calculator_service_key();
polyglue_token attachment = POLYGLUE_TOKEN_INIT;
polyglue_token provider = POLYGLUE_TOKEN_INIT;

polyglue_runtime_attachment(&attachment, NULL);
calculator_calculator_bind(attachment, &table, NULL, destroy, &provider);
polyglue_service_set(key, provider, NULL);
polyglue_provider_release(provider, NULL);
```

`polyglue_service_get` returns a handle that reaches the current implementation on every call. You can get it before anything is set. A call fails with `POLYGLUE_MISSING_SERVICE` while the slot is empty. Release the handle with `polyglue_provider_release` when you are done.

⚙️ **C · Get the Calculator From Its Slot and Call It**

```c
polyglue_token calculator = POLYGLUE_TOKEN_INIT;
calculator_answer answer = {0};
const calculator_operands input = {40, 2};

polyglue_service_get(key, &calculator, NULL);
calculator_calculator_sum(calculator, input, &answer, NULL);
polyglue_provider_release(calculator, NULL);
```

| Function | Behavior |
| --- | --- |
| `polyglue_service_set` | Puts the implementation in the slot. The previous one is released after its running calls finish. |
| `polyglue_service_clear` | Empties the slot. It never brings back an earlier implementation. |
| `polyglue_service_contains` | Writes 1 when the slot holds an implementation right now. |
| `polyglue_service_notify` | Tells every observer that the service's data changed. |
| `polyglue_service_observe` | Calls your function after every set, clear and notify of the slot. |
| `polyglue_service_observation_close` | Stops the observation. |

An observer is a `polyglue_notification` with your `data`, a `notify` function and a `destroy` function. `notify` runs on the thread that changed the slot. It never runs twice at the same time for one observation, and several changes can arrive as one call. Read the new data through the service's operations. `destroy` runs once, after the last `notify` returns, so you can free `data` there. Pass the attachment as the scope.

⚙️ **C · Hear When the Calculator Service Changes**

```c
static void POLYGLUE_CALL calculator_changed(void *data) {
    ++*(int *)data;
}

static void POLYGLUE_CALL observer_released(void *data) {
    (void)data;
}

static int changes = 0;
polyglue_notification notification = {&changes, calculator_changed, observer_released};
polyglue_token observation = POLYGLUE_TOKEN_INIT;

polyglue_service_observe(attachment, key, &notification, &observation, NULL);
polyglue_service_notify(key, NULL);
polyglue_service_observation_close(observation, NULL);
```

Closing never waits for a `notify` that is running, so `notify` may close its own observation. The full example is [examples/native-registry/registry-c.c](../../examples/native-registry/registry-c.c), and [tests/native/service-slots.c](../../tests/native/service-slots.c) covers every case. [Call code across languages](../cross-layer-calls.md#-service-slots) implements a media player in C with a pthread mutex.

### 🚪 Close the Attachment

C and C++ share one attachment in the process runtime. Most programs keep it until the process ends. A plugin that unloads earlier closes it, so nothing calls into code that is gone.

A handle works after the close unless the attachment holds it. Hold each handle you keep, such as a provider, a service, a callback, a weak reference or a stream. A handle has one holder, so holding it from another attachment fails with `POLYGLUE_INVALID_ORIGIN`. A stream you have not subscribed to is the exception: it moves to the attachment that holds it last.

An async operation has no holder. Release every operation you started before you close, because one that still runs calls its `notify` when it completes.

⚙️ **C · Hold the Calculator You Keep**

```c
polyglue_token kept = POLYGLUE_TOKEN_INIT;

polyglue_service_get(key, &kept, NULL);
polyglue_attachment_hold(attachment, kept, NULL);
```

⚙️ **C · Close the Attachment**

```c
polyglue_runtime_attachment_close(5000, NULL);
polyglue_provider_release(kept, NULL);
```

The close clears the services C and C++ set, ends their observations and waits until the other languages release their objects. The number is the longest wait in milliseconds, and `POLYGLUE_DRAIN_PENDING` means one object is still held. A call through a held handle then fails with `POLYGLUE_CLOSED_ATTACHMENT`, and only its release still works. The next `polyglue_runtime_attachment` opens a new attachment. [Detach a Language](../threading.md#-detach-a-language) shows every language.

## 🔢 Types

The table uses the default prefix, the module name. `<name>` is the IDL name in snake case.

| IDL type | C type |
| --- | --- |
| `bool` | `uint8_t`, only `0` or `1` |
| `int8`, `int16`, `int32`, `int64` | `int8_t`, `int16_t`, `int32_t`, `int64_t` |
| `uint8`, `uint16`, `uint32`, `uint64` | `uint8_t`, `uint16_t`, `uint32_t`, `uint64_t` |
| `float32`, `float64` | `float`, `double` |
| `string` | `polyglue_bytes_view` as input, an owned `polyglue_token` as result. Always UTF-8. |
| `bytes` | `polyglue_bytes_view` as input, an owned `polyglue_token` as result |
| `date` | `polyglue_date`, days since 1970-01-01 |
| `timestamp` | `polyglue_timestamp`, UTC microseconds since 1970-01-01T00:00:00Z |
| `duration` | `polyglue_duration`, nanoseconds |
| `uuid` | `polyglue_uuid`, 16 bytes in network order |
| `enum` | `<module>_<name>`, an `int32_t`. Its values are `<MODULE>_<NAME>_<VALUE>` |
| `flags` | `<module>_<name>`, a `uint32_t` |
| `record` | `<module>_<name>`, and `<module>_<name>_owned` for results that own text, bytes or lists |
| `variant` | `<module>_<name>` |
| `optional<T>` | `<module>_optional_<T>` |
| `array<T>` | `<module>_array_<T>` as input, an owned `polyglue_token` as result |
| `list<T>` | `<module>_list_<T>` as input. The result is an owned `polyglue_token` for scalars, enums, flags, text and bytes, and an owned struct for records. |
| `set<K>`, `map<K, V>` | `<module>_set_<K>` and `<module>_map_<n>_<K>_<V>`, with owned forms |
| `Result<T, E>` | `<module>_result_<n>_<T>_<E>`, with an owned form |
| interface, `callback`, `CancellationToken`, `Stream<T>`, `DataRef` | `polyglue_token` |
| `DataView`, `MutableDataView` | `polyglue_bytes_view`, `polyglue_mutable_bytes_view` |

Some generated names contain a number, such as `result_6_string_load_error`. Copy the exact name from `calculator.h`.

Two rules apply to every type. First, zero-initialize every output before a call. A call refuses an output that still holds a value and returns `POLYGLUE_INVALID_ARGUMENT`. Second, every owned result has a cleanup function, such as `polyglue_value_clear` or a generated `_clear` function. The cleanup releases what the value owns and zeroes it, so you can reuse the variable.

## ✨ Features

The examples below use a module named `demo`, unless they say otherwise. The variables `context` and `store` are an open context and a bound provider of the interface in the IDL.

### 📦 Records and Field Defaults

A record becomes a C struct with the same fields in the same order, named in camelCase like every PolyGlue variable and field.

📄 **IDL · Describe Settings With Default Values**

```idl
record Settings {
    retries: int32 = 3;
    name: string = "main";
}

interface Store {
    echo(input: Settings): Settings;
}
```

⚙️ **C · Send Settings and Read Them Back**

```c
const demo_settings input = {3, {(const uint8_t *)"main", 4}};
demo_settings_owned output = {0};

if (demo_store_echo(store, input, &output, NULL) == POLYGLUE_OK) {
    printf("retries: %d\n", output.retries);
}

demo_settings_owned_clear(&output);
```

C has no default values, so you always set every field yourself. A record that only holds scalars, like `Answer` in the calculator, has no owned form and no cleanup.

### 🔤 Text and Bytes

`string` is UTF-8 text and `bytes` is binary data. Both may contain zero bytes, because the length is explicit.

📄 **IDL · Describe a Store That Echoes Text and Bytes**

```idl
interface Store {
    echo(text: string): string;
    copy(data: bytes): bytes;
}
```

A provider returns text through the `submit` function it receives. `submit` copies the value right away.

⚙️ **C · Implement Echo by Returning the Same Text**

```c
static polyglue_status POLYGLUE_CALL echo(void *cookie, polyglue_bytes_view text, demo_store_echo_submit submit, void *resultCookie, polyglue_error_details **details) {
    (void)cookie;
    (void)details;
    return submit(resultCookie, text);
}
```

A caller receives a `polyglue_token` and reads it with `polyglue_value_read`.

⚙️ **C · Print the Text That Comes Back**

```c
static polyglue_status POLYGLUE_CALL print_text(void *cookie, polyglue_bytes_view view) {
    (void)cookie;
    printf("%.*s\n", (int)view.size, (const char *)view.data);
    return POLYGLUE_OK;
}

const polyglue_bytes_view hello = {(const uint8_t *)"hello", 5};
polyglue_token reply = POLYGLUE_TOKEN_INIT;

if (demo_store_echo(store, hello, &reply, NULL) == POLYGLUE_OK) {
    polyglue_value_read(reply, POLYGLUE_VALUE_UTF8, print_text, NULL, NULL);
}

polyglue_value_clear(&reply);
```

Your input view only needs to stay valid until the call returns. Invalid UTF-8 is rejected with `POLYGLUE_INVALID_ARGUMENT`, and a single value is limited to 64 MiB. Use `POLYGLUE_VALUE_BYTES` to read a `bytes` result.

### 🏷️ Enums

An enum becomes an `int32_t` type with one constant per member.

📄 **IDL · Describe Whether Someone Is Busy or Idle**

```idl
enum Availability { Idle = 0, Busy = 1 }

interface Store {
    availability(input: Availability): Availability;
}
```

⚙️ **C · Pass and Receive an Availability**

```c
demo_availability next = DEMO_AVAILABILITY_IDLE;
polyglue_status status = demo_store_availability(store, DEMO_AVAILABILITY_IDLE, &next, NULL);
```

An unknown value fails with `POLYGLUE_INVALID_ARGUMENT` when you pass it, and with `POLYGLUE_INVALID_DESCRIPTOR` when a provider returns it.

### 🚩 Flags

Flags become a `uint32_t` type with one constant per member. Combine them with `|`.

📄 **IDL · Describe Read and Write Sharing Rights**

```idl
flags Sharing { Read = 1, Write = 2 }

interface Store {
    sharing(input: Sharing): Sharing;
}
```

⚙️ **C · Ask for Read and Write Sharing Together**

```c
const demo_sharing wanted = DEMO_SHARING_READ | DEMO_SHARING_WRITE;
demo_sharing granted = 0;
polyglue_status status = demo_store_sharing(store, wanted, &granted, NULL);
```

Zero is the empty set. A bit that the IDL does not declare is rejected like an unknown enum value.

### ❔ Optionals

`optional<T>` becomes a struct with `present` and `value`. The generated `_some` and `_none` functions build one.

📄 **IDL · Describe a Store That May Find a Number**

```idl
interface Store {
    find(key: optional<string>): optional<int32>;
}
```

⚙️ **C · Look Up a Number That May Be Missing**

```c
const polyglue_bytes_view key = {(const uint8_t *)"apple", 5};
demo_optional_int32_owned found = {0};

if (demo_store_find(store, demo_optional_string_some(key), &found, NULL) == POLYGLUE_OK && found.present) {
    printf("found %d\n", found.value);
}

demo_optional_int32_owned_clear(&found);
```

A provider returns absence with `submit(result_cookie, demo_optional_int32_none())`. See [examples/native-optional/optional-c.c](../../examples/native-optional/optional-c.c) for optional records and fields.

### 📋 Arrays

`array<T>` is a sequence of numbers or booleans. You pass a pointer and a count.

📄 **IDL · Describe a Store That Sums Numbers**

```idl
interface Store {
    sum(values: array<int32>): array<int32>;
}
```

⚙️ **C · Print the Numbers That Come Back**

```c
static polyglue_status POLYGLUE_CALL print_numbers(void *cookie, polyglue_array_view view) {
    const int32_t *numbers = view.data;
    (void)cookie;

    for (uint64_t index = 0; index < view.count; ++index) {
        printf("%d\n", numbers[index]);
    }

    return POLYGLUE_OK;
}

const int32_t numbers[] = {1, 2, 3};
const demo_array_int32 input = {numbers, 3};
polyglue_token output = POLYGLUE_TOKEN_INIT;

if (demo_store_sum(store, input, &output, NULL) == POLYGLUE_OK) {
    polyglue_array_read(output, POLYGLUE_SCALAR_I32, print_numbers, NULL, NULL);
}

polyglue_value_clear(&output);
```

Each element type has its own kind constant, from `POLYGLUE_SCALAR_BOOL` to `POLYGLUE_SCALAR_F64`, defined in `polyglue/array.h`.

### 📋 Lists

`list<T>` holds scalars, enums, flags, text, bytes, records, optionals or other lists. Lists of text and bytes are read with `polyglue_list_read`.

📄 **IDL · Describe a Store That Echoes a List of Names**

```idl
interface Store {
    echo(values: list<string>): list<string>;
}
```

⚙️ **C · Print Each Name in a Returned List**

```c
static polyglue_status POLYGLUE_CALL print_names(void *cookie, const polyglue_list_access *list) {
    (void)cookie;

    for (uint64_t index = 0; index < polyglue_list_count(list); ++index) {
        polyglue_bytes_view name = {0};
        polyglue_list_get(list, index, &name, NULL);
        printf("%.*s\n", (int)name.size, (const char *)name.data);
    }

    return POLYGLUE_OK;
}

const polyglue_bytes_view names[] = {{(const uint8_t *)"ana", 3}, {(const uint8_t *)"bob", 3}};
const demo_list_string input = {names, 2};
polyglue_token output = POLYGLUE_TOKEN_INIT;

if (demo_store_echo(store, input, &output, NULL) == POLYGLUE_OK) {
    polyglue_list_read(output, POLYGLUE_LIST_UTF8, print_names, NULL, NULL);
}

polyglue_value_clear(&output);
```

A list of records returns an owned struct with an `items` array and a `count`.

📄 **IDL · Describe a List of Items**

```idl
record Item { id: int32; }

interface Store {
    echo(values: list<Item>): list<Item>;
}
```

⚙️ **C · Send Two Items and Read Them Back**

```c
const demo_item items[] = {{1}, {2}};
const demo_list_item input = {items, 2};
demo_list_item_owned output = {0};

if (demo_store_echo(store, input, &output, NULL) == POLYGLUE_OK) {
    for (uint64_t index = 0; index < output.count; ++index) {
        printf("%d\n", output.items[index].id);
    }
}

demo_list_item_owned_clear(&output);
```

Read a list of numbers with `polyglue_array_read` and a list kind such as `POLYGLUE_LIST_I32`, which differs from the array kind. A list of enums uses `POLYGLUE_LIST_I32` and a list of flags uses `POLYGLUE_LIST_U32`.

A record or a variant can list itself, directly or through others. Clearing the owned root clears the whole tree. This example comes from [examples/native-recursive-records](../../examples/native-recursive-records/garden-c.c).

📄 **IDL · Describe Branches That Hold More Branches**

```idl
record Branch {
    name: string;
    children: list<Branch>;
}

interface Garden {
    graft(tree: Branch): Branch;
}
```

⚙️ **C · Graft a Small Tree and Read It Back**

```c
demo_branch leaves[2] = {{text("a"), {NULL, 0}}, {text("b"), {NULL, 0}}};
const demo_branch root = {text("r"), {leaves, 2}};
demo_branch_owned copy = {0};

if (demo_garden_graft(garden, root, &copy, NULL) == POLYGLUE_OK) {
    printf("%llu children\n", (unsigned long long)copy.children.count);
}

demo_branch_owned_clear(&copy);
```

A record must reach itself through a list. Holding itself through an optional or a map value is rejected.

### 🗺️ Sets and Maps

A set is an array of keys. A map is an array of entries with `key` and `value`. Keys can be `bool`, integers, `string` or enums.

📄 **IDL · Describe a Store That Counts Tags**

```idl
interface Store {
    tags(values: set<string>): map<string, int32>;
}
```

⚙️ **C · Send a Set of Colors and Read the Counts**

```c
const polyglue_bytes_view words[] = {{(const uint8_t *)"red", 3}, {(const uint8_t *)"blue", 4}};
const demo_set_string input = {words, 2};
demo_map_6_string_int32_owned output = {0};

if (demo_store_tags(store, input, &output, NULL) == POLYGLUE_OK) {
    for (uint64_t index = 0; index < output.count; ++index) {
        printf("value %d\n", output.items[index].value);
    }
}

demo_map_6_string_int32_owned_clear(&output);
```

A duplicate key fails with `POLYGLUE_INVALID_ARGUMENT`, and PolyGlue never keeps the last one silently. Do not rely on the order of the entries. In the owned result, each text key is a `polyglue_token`.

### 🔀 Variants

A variant holds exactly one of its cases. C uses a `tag` and a `payload` union, with one constant per case.

📄 **IDL · Describe a Shape That Can Be a Circle, a Square or Empty**

```idl
variant Shape {
    Circle: float64;
    Square: float64;
    Empty;
}

interface Store {
    echo(input: Shape): Shape;
}
```

⚙️ **C · Send a Circle and Read the Shape Back**

```c
demo_shape circle = {0};
circle.tag = DEMO_SHAPE_CIRCLE;
circle.payload.circle = 2.5;
demo_shape echoed = {0};

if (demo_store_echo(store, circle, &echoed, NULL) == POLYGLUE_OK) {
    switch (echoed.tag) {
        case DEMO_SHAPE_CIRCLE:
            printf("circle %f\n", echoed.payload.circle);
            break;
        case DEMO_SHAPE_SQUARE:
            printf("square %f\n", echoed.payload.square);
            break;
        case DEMO_SHAPE_EMPTY:
            printf("empty\n");
            break;
    }
}
```

An unknown tag fails with `POLYGLUE_INVALID_ARGUMENT`. When a case holds text, bytes or lists, PolyGlue also generates an owned form with a `_clear` function.

### 📅 Date and Time

`date`, `timestamp` and `duration` are 64-bit integers with a fixed meaning. No conversion uses the local time zone.

📄 **IDL · Describe a Store That Uses Dates and Times**

```idl
interface Store {
    echo(day: date, at: timestamp, wait: duration): timestamp;
}
```

⚙️ **C · Add a Wait to a Moment in Time**

```c
const polyglue_date day = 19723;
const polyglue_timestamp at = INT64_C(1704067200000000);
const polyglue_duration wait = INT64_C(1500000000);
polyglue_timestamp later = 0;
polyglue_status status = demo_store_echo(store, day, at, wait, &later, NULL);
```

Here `day` is 2024-01-01, `at` is midnight UTC on that day, and `wait` is 1.5 seconds. A date outside the years 0001 to 9999 fails with `POLYGLUE_INVALID_ARGUMENT`.

### 📌 Constants

A public `const` becomes a C constant named `<MODULE>_<NAME>`. This example uses the `quotas` module from [examples/native-constants](../../examples/native-constants/limits-c.c).

📄 **IDL · Describe a Size Limit, a Name and a List of Primes**

```idl
const MaxItems: uint32 = 128;
const Name: string = "Olá \"PolyGlue\" ??=";
const Primes: list<int32> = [2, 3, 5, 7];
```

⚙️ **C · Use the Size Limit, the Name and the Primes**

```c
uint8_t buffer[QUOTAS_MAX_ITEMS] = {0};
printf("%.*s\n", (int)QUOTAS_NAME.size, (const char *)QUOTAS_NAME.data);

for (uint64_t index = 0; index < QUOTAS_PRIMES.count; ++index) {
    printf("%d\n", QUOTAS_PRIMES.data[index]);
}
```

Numbers, booleans, enums and flags are macros, so they work in array sizes and `switch` labels. Text is a `polyglue_bytes_view`, and lists and arrays are views over read-only data.

A `bytes` constant is written as a list of numbers from 0 to 255 and becomes a `polyglue_bytes_view`. An optional constant becomes the module's optional struct, with `present` and `value`. This example comes from [examples/native-value-constants](../../examples/native-value-constants/settings-c.c).

📄 **IDL · Describe a Signature, Retries and a Missing Value**

```idl
const Signature: bytes = [80, 0, 255];
const Retries: optional<int32> = 3;
const Silence: optional<string> = null;
```

⚙️ **C · Read the Retries and the Signature Size**

```c
if (SETTINGS_RETRIES.present) {
    printf("%d retries, %llu signature bytes\n", SETTINGS_RETRIES.value, (unsigned long long)SETTINGS_SIGNATURE.size);
}
```

### 🔌 Interfaces

An interface is a table of operations. The [Contexts and providers](#-contexts-and-providers) section shows a full sync interface. These rules decide the signature of each table entry.

| Result | Provider function receives | Caller passes |
| --- | --- | --- |
| None (`void`) | Only the arguments | Only the arguments |
| A scalar, enum, flags, date or time value, or a record or variant made only of those | A result pointer to fill | A pointer to a zeroed variable |
| Anything else, such as text, bytes, optionals, arrays, lists, results or interface references | A `submit` function and a `result_cookie` | A pointer to a zeroed variable of the owned type |

A provider calls `submit` at most once, on the same thread, before it returns. A second `submit` fails with `POLYGLUE_INVALID_DESCRIPTOR`.

### ⏳ Async Operations and Cancellation

An `async` operation starts work and finishes it later. The caller gets an operation handle, and the provider gets a completion handle and an execution handle. The async snippets in this section are based on [examples/native-async/completion-c.c](../../examples/native-async/completion-c.c).

📄 **IDL · Describe a Store That Loads Text Later**

```idl
interface Store {
    async load(id: int32): string;
}
```

The provider completes the operation, either right away or later. Then it ends the execution and releases both handles.

⚙️ **C · Finish Loading by Completing the Operation**

```c
static polyglue_status POLYGLUE_CALL load(void *cookie, polyglue_token completion, polyglue_token execution, int32_t id) {
    (void)cookie;
    (void)id;
    const polyglue_bytes_view text = {(const uint8_t *)"loaded", 6};
    demo_store_load_complete(completion, text);
    polyglue_async_execution_end(execution, NULL);
    polyglue_async_execution_release(execution, NULL);
    polyglue_async_completion_release(completion, NULL);
    return POLYGLUE_OK;
}
```

The caller starts the operation with the context and the provider, then takes the result. `_take` returns `POLYGLUE_NOT_READY` until the provider has completed.

⚙️ **C · Start Loading and Wait for the Text**

```c
polyglue_token operation = POLYGLUE_TOKEN_INIT;
polyglue_token text = POLYGLUE_TOKEN_INIT;

if (demo_store_load(context, store, 7, &operation) == POLYGLUE_OK) {
    if (demo_store_load_take(operation, &text, NULL) == POLYGLUE_OK) {
        polyglue_value_read(text, POLYGLUE_VALUE_UTF8, print_text, NULL, NULL);
        polyglue_value_clear(&text);
    }

    polyglue_async_operation_release(operation, NULL);
}
```

To get a call instead of polling, use `_start_completion`. Your function runs once, on the thread that completes the operation. It owns the result and clears it.

⚙️ **C · Get the Text in a Function When Loading Ends**

```c
static void POLYGLUE_CALL loaded(void *user, polyglue_status status, polyglue_token *result, const polyglue_error_details *details) {
    (void)user;

    if (status == POLYGLUE_OK) {
        polyglue_value_read(*result, POLYGLUE_VALUE_UTF8, print_text, NULL, NULL);
        polyglue_value_clear(result);
    } else if (details) {
        const polyglue_bytes_view message = polyglue_error_details_message(details);
        printf("Loading failed: %.*s\n", (int)message.size, (const char *)message.data);
    }
}

demo_store_load_start_completion(context, store, 7, loaded, NULL);
```

A provider reports a failure with `demo_store_load_fail(completion, status)`, or with `demo_store_load_fail_details(completion, details)` to send a message the caller can show. The caller receives those details: `_take` writes them to its last argument when it is not `NULL`, and you release them with `polyglue_error_details_destroy`. The completion function borrows them for the call. PolyGlue never creates a thread for you. If the provider works in the background, your code owns that thread or queue. You can also register a wakeup with `polyglue_async_watch` instead of polling.

To cancel one operation, call `polyglue_async_cancel(operation, NULL)`. Its `_take` then returns `POLYGLUE_CANCELLED`. The provider sees the request through `polyglue_async_execution_cancelled(execution, &cancelled, NULL)`, or registers a one-shot wakeup with `polyglue_async_execution_watch(execution, &notification, NULL)`, which runs when the caller cancels or the context closes, and is dropped unrun when the execution ends. Cancelling only stops delivery. The provider still decides when its work stops, and it still ends the execution.

To cancel many calls together, add a `CancellationToken` parameter. This snippet follows [examples/native-cancellation/downloads-c.c](../../examples/native-cancellation/downloads-c.c).

📄 **IDL · Describe a Load That Can Be Cancelled**

```idl
interface Store {
    async load(id: int32, cancel: CancellationToken): string;
}
```

⚙️ **C · Cancel a Load in Progress**

```c
polyglue_token source = POLYGLUE_TOKEN_INIT;
polyglue_token token = POLYGLUE_TOKEN_INIT;
polyglue_token operation = POLYGLUE_TOKEN_INIT;
polyglue_cancel_source_create(context, &source, NULL);
polyglue_cancel_source_token(source, &token, NULL);

demo_store_load(context, store, 7, token, &operation);
polyglue_cancel_source_request(source, NULL);

polyglue_async_operation_release(operation, NULL);
polyglue_cancel_token_release(token, NULL);
polyglue_cancel_source_release(source, NULL);
```

A call that starts with an already cancelled token returns `POLYGLUE_CANCELLED` without entering the provider. Sync operations can take a token too, and the provider checks it with `polyglue_cancel_token_requested`. `polyglue_context_close` returns `POLYGLUE_DRAIN_PENDING` while async work is still running.

### ⏳ Interfaces Inside Async Values

An async operation also takes and returns interfaces and `DataRef` values inside a list, a record, an optional, a map, a `Result` or a variant. The start retains every reference and `DataRef` owner the value names, so you can release yours right after it returns. The provider can use them until its execution ends. The completed value holds its own references until you take it, and your copy is yours to clear. This code is based on [examples/native-async-references/agents-c.c](../../examples/native-async-references/agents-c.c).

📄 **IDL · Describe a Crew That Gathers Agents**

```idl
interface Crew {
    async gather(agents: list<Agent>): list<Agent>;
}
```

⚙️ **C · Gather an Agent and Release It at Once**

```c
const demo_list_agent members = {&scout, 1};
demo_crew_gather(context, crew, members, &operation);
polyglue_provider_release(scout, NULL); /* The operation keeps the agent alive. */
```

⚙️ **C · Take the Gathered Agents and Clear Your Copy**

```c
demo_list_agent_owned gathered = {NULL, 0};

if (demo_crew_gather_take(operation, &gathered, NULL) == POLYGLUE_OK) {
    demo_list_agent_owned_clear(&gathered);
}

polyglue_async_operation_release(operation, NULL);
```

### ⏳ Static Async Operations

An interface marked `+cpp` can declare a `static async` operation. C calls it without a context or a provider, because the static operations run on one provider in the process runtime. This snippet comes from [examples/native-async-statics](../../examples/native-async-statics).

📄 **IDL · Describe a Weather Station That Forecasts Later**

```idl
interface Weather +cpp {
    static async forecast(city: string, days: int32): string;
}
```

The function keeps the operation name and takes the arguments, then the same completion function as an instance operation. `_take`, `_observing` and the plain start that returns an operation handle work the same way.

⚙️ **C · Ask for a Forecast and Get It in a Function**

```c
static void POLYGLUE_CALL forecasted(void *user, polyglue_status status, polyglue_token *result, const polyglue_error_details *details) {
    (void)user;
    (void)details;

    if (status == POLYGLUE_OK) {
        polyglue_value_read(*result, POLYGLUE_VALUE_UTF8, print_text, NULL, NULL);
        polyglue_value_clear(result);
    }
}

const polyglue_bytes_view city = {(const uint8_t *)"Porto", 5};
demo_weather_forecast_start_completion(city, 2, forecasted, NULL);
```

### 🌐 Static Factories

A synchronous `static` operation of a `+cpp` interface is a C function that writes the result to its first output. A factory can return an interface with async operations. `create()` writes a new object, and `shared()` writes the one object the C++ code keeps. The [C++ guide](cpp.md#-static-factories) shows both factories.

📄 **IDL · Describe an HTTP Client**

```idl
interface HttpClient +cpp {
    static create(): HttpClient;
    static shared(): HttpClient;
    async fetch(url: string): HttpResponse;
}
```

The result is a provider handle that you own. Start the operation in the process runtime context, then release your handle. The operation keeps its own reference until it completes. The completion function owns the response and clears it.

⚙️ **C · Fetch a Page With the Shared Client**

```c
static void POLYGLUE_CALL fetched(void *user, polyglue_status status, demo_http_response_owned *response, const polyglue_error_details *details) {
    (void)user;
    (void)details;

    if (status == POLYGLUE_OK) {
        printf("%d\n", response->status);
        demo_http_response_owned_clear(response);
    }
}

polyglue_token context = POLYGLUE_TOKEN_INIT;
polyglue_token client = POLYGLUE_TOKEN_INIT;
polyglue_error_details *details = NULL;
const char *url = "https://example.com";

if (demo_http_client_shared(&client, &details) != POLYGLUE_OK) {
    const polyglue_bytes_view message = polyglue_error_details_message(details);
    fprintf(stderr, "%.*s\n", (int)message.size, (const char *)message.data);
    polyglue_error_details_destroy(details);
    return 1;
}

polyglue_runtime_context(&context, NULL);
demo_http_client_fetch_start_completion(context, client, (polyglue_bytes_view){(const uint8_t *)url, strlen(url)}, fetched, NULL);
polyglue_provider_release(client, NULL);
```

`demo_http_client_create(&client, &details)` writes a new client in the same way.

### 🧾 Results

`Result<T, E>` returns either a success value or a business error. C uses `tag` 0 for success and `tag` 1 for failure.

📄 **IDL · Describe a Load That Can Fail With Missing**

```idl
enum LoadError { Missing = 1 }

interface Store {
    load(id: int32): Result<string, LoadError>;
}
```

The provider builds the result with the generated `_success` or `_failure` function.

⚙️ **C · Return a Missing Error for an Unknown Id**

```c
static polyglue_status POLYGLUE_CALL load(void *cookie, int32_t id, demo_store_load_submit submit, void *resultCookie, polyglue_error_details **details) {
    (void)cookie;
    (void)details;

    if (id != 1) {
        return submit(resultCookie, demo_result_6_string_load_error_failure(DEMO_LOAD_ERROR_MISSING));
    }

    const polyglue_bytes_view text = {(const uint8_t *)"first", 5};
    return submit(resultCookie, demo_result_6_string_load_error_success(text));
}
```

⚙️ **C · Tell a Loaded Text From a Missing Error**

```c
demo_result_6_string_load_error_owned outcome = {0};

if (demo_store_load(store, 2, &outcome, NULL) == POLYGLUE_OK) {
    if (outcome.tag == 0) {
        /* outcome.payload.success is an owned text ticket. */
    } else if (outcome.payload.failure == DEMO_LOAD_ERROR_MISSING) {
        printf("missing\n");
    }
}

demo_result_6_string_load_error_owned_clear(&outcome);
```

Check the call status first. A business error is a successful call with `tag` 1, while a failed call returns a status other than `POLYGLUE_OK`. Results also work in async operations, as [examples/native-result/result-c.c](../../examples/native-result/result-c.c) shows. An operation can take a `Result` as a parameter too, built with the same `_success` and `_failure` helpers, as [examples/native-result-parameters/outcomes-c.c](../../examples/native-result-parameters/outcomes-c.c) shows. A record field, an optional and a list can hold a `Result` as well: you lend them with the same helpers, and a returned value owns its results until you call its `_owned_clear` function.

### 🔌 Interface References

An operation can take or return another interface. C passes it as a provider handle.

📄 **IDL · Describe a Store That Returns an Item**

```idl
interface Item {
    name(): string;
}

interface Store {
    find(id: int32): Item;
}
```

⚙️ **C · Get an Item and Ask Its Name**

```c
polyglue_token item = POLYGLUE_TOKEN_INIT;
polyglue_token text = POLYGLUE_TOKEN_INIT;

if (demo_store_find(store, 1, &item, NULL) == POLYGLUE_OK) {
    demo_item_name(item, &text, NULL);
    polyglue_value_clear(&text);
}

polyglue_provider_clear(&item);
```

A returned handle belongs to you, so release it with `polyglue_provider_clear`. A handle you receive as a parameter is only borrowed for the call, so call `polyglue_provider_retain` to keep it longer. References also work in optionals, lists, `Result` and record fields. See [examples/native-reference-values/registry-c.c](../../examples/native-reference-values/registry-c.c).

### 🧬 Inheritance

`interface Dog : Animal` puts the parent table inside the child table as `base`. One provider then answers calls for both interfaces.

📄 **IDL · Describe a Dog That Is Also an Animal**

```idl
interface Animal {
    name(): string;
}

interface Dog : Animal {
    bark(): string;
}
```

⚙️ **C · Implement a Dog With Its Animal Part**

```c
static const demo_dog_table table = {
    {POLYGLUE_ABI_VERSION, sizeof(demo_dog_table)},
    {{POLYGLUE_ABI_VERSION, sizeof(demo_animal_table)}, dog_name},
    bark,
};
polyglue_token dog = POLYGLUE_TOKEN_INIT;
polyglue_token text = POLYGLUE_TOKEN_INIT;
demo_dog_bind(context, &table, NULL, destroy, &dog);

demo_animal_name(dog, &text, NULL);
polyglue_value_clear(&text);
demo_dog_bark(dog, &text, NULL);
polyglue_value_clear(&text);
```

`dog_name` and `bark` are your provider functions. Call an inherited operation with the call function of the interface that declares it. Calling `bark` on a provider that is only an `Animal` fails with `POLYGLUE_INCOMPATIBLE_CONTRACT`. See [examples/native-inheritance/zoo-c.c](../../examples/native-inheritance/zoo-c.c).

### 🔁 Overloads

Operations can share a name when their parameter types differ. C adds the parameter types to each name.

📄 **IDL · Describe Two Ways to Put a Value**

```idl
interface Store {
    put(value: int32): void;
    put(value: string): void;
}
```

⚙️ **C · Put a Number and Then a Word**

```c
const polyglue_bytes_view text = {(const uint8_t *)"seven", 5};
demo_store_put_int32(store, 7, NULL);
demo_store_put_string(store, text, NULL);
```

The table has the matching members `putInt32` and `putString`. An overload without parameters ends in `_void`. See [examples/native-overloads/directory-c.c](../../examples/native-overloads/directory-c.c).

A derived interface can overload an operation it inherits. The inherited operation keeps its name, and only the new one gets the parameter types.

📄 **IDL · Describe a Dog With a Formal Name**

```idl
interface Animal {
    name(): string;
}

interface Dog : Animal {
    name(formal: bool): string;
}
```

⚙️ **C · Read Both Names of a Dog**

```c
polyglue_token name = POLYGLUE_TOKEN_INIT;
polyglue_token formal = POLYGLUE_TOKEN_INIT;
demo_animal_name(dog, &name, NULL);
demo_dog_name_bool(dog, 1, &formal, NULL);
```

See [examples/native-inheritance/zoo-c.c](../../examples/native-inheritance/zoo-c.c).

### 🧪 Generics

Each concrete use of a generic record becomes its own struct. `specialize` adds a shorter typedef for the same struct.

📄 **IDL · Describe a Page That Holds Any Kind of Item**

```idl
record Page<T> {
    items: list<T>;
    next: optional<string>;
}

specialize Page<int32> as NumberPage;

interface Store {
    first(): NumberPage;
}
```

⚙️ **C · Return a Page of Numbers**

```c
static polyglue_status POLYGLUE_CALL first(void *cookie, demo_store_first_submit submit, void *resultCookie, polyglue_error_details **details) {
    static const int32_t numbers[] = {1, 2, 3};
    (void)cookie;
    (void)details;
    const demo_number_page page = {{numbers, 3}, demo_optional_string_none()};
    return submit(resultCookie, page);
}

demo_page_int32_owned page = {0};
demo_store_first(store, &page, NULL);
demo_page_int32_owned_clear(&page);
```

`demo_number_page` is a typedef of `demo_page_int32`. See [examples/native-generics/pages-c.c](../../examples/native-generics/pages-c.c).

### 📞 Callbacks

A `callback` is a single function that a caller passes to an operation. In C, you bind a one-entry table, like a small provider.

📄 **IDL · Describe a Download That Reports Progress**

```idl
callback Progress(done: int32): void;

interface Store {
    download(progress: Progress): void;
}
```

The caller binds the callback, passes its handle and releases it after the call.

⚙️ **C · Print the Progress of a Download**

```c
static polyglue_status POLYGLUE_CALL on_progress(void *cookie, int32_t done, polyglue_error_details **details) {
    (void)cookie;
    (void)details;
    printf("%d%%\n", done);
    return POLYGLUE_OK;
}

static const demo_progress_table table = {{POLYGLUE_ABI_VERSION, sizeof(demo_progress_table)}, on_progress};
polyglue_token progress = POLYGLUE_TOKEN_INIT;

if (demo_progress_bind(context, &table, NULL, destroy, &progress) == POLYGLUE_OK) {
    demo_store_download(store, progress, NULL);
    polyglue_provider_release(progress, NULL);
}
```

The provider invokes the callback through the generated call function.

⚙️ **C · Report Progress While Downloading**

```c
static polyglue_status POLYGLUE_CALL download(void *cookie, polyglue_token progress, polyglue_error_details **details) {
    (void)cookie;
    (void)details;

    for (int32_t done = 0; done <= 100; done += 50) {
        const polyglue_status status = demo_progress_invoke(progress, done, NULL);

        if (status != POLYGLUE_OK) {
            return status;
        }
    }

    return POLYGLUE_OK;
}
```

By default the callback is valid only during the call, and a later invocation fails with `POLYGLUE_STALE_HANDLE`. Mark the parameter `@ownership("retained")` to let the provider keep it, or `@ownership("one-shot")` to allow exactly one invocation.

An async operation takes callbacks too. Its `_start` retains each callback argument with `polyglue_provider_retain` and releases it when the execution ends, so the provider may invoke it from any thread until it completes. A retained callback stays valid as long as the provider holds its own reference. A one-shot callback works once until the execution ends, because the start passes the provider a one-shot lease of the owner it retains. An async operation also takes optional callbacks and completes with a callback that the caller owns.

A callback can take and return interface references. A reference it receives is lent for the invocation, so call `polyglue_provider_retain` to keep it. This code comes from [progress-c.c](../../examples/native-callbacks/progress-c.c).

📄 **IDL · Describe a Receipt That a Callback Inspects**

```idl
interface Receipt {
    total(): int64;
}

callback Inspect(receipt: Receipt): bool;

interface Downloader {
    audit(total: int64, inspect: Inspect): bool;
}
```

🇨 **C · Read the Receipt the Downloader Lends**

```c
static polyglue_status POLYGLUE_CALL demo_check_inspect(void* cookie, polyglue_token receipt, uint8_t* result, polyglue_error_details** details) {
    (void)cookie;
    int64_t total = 0;
    const polyglue_status status = demo_receipt_total(receipt, &total, details);
    *result = status == POLYGLUE_OK && total == 4 ? 1 : 0;
    return status;
}
```

An operation can return a callback. The caller owns the token it receives, may call it with `demo_progress_invoke` as long as it likes, and releases it with `polyglue_provider_release`.

📄 **IDL · Describe a Downloader That Returns a Pacer**

```idl
callback Progress(done: int64, total: int64): bool;

interface Downloader {
    pacer(step: int64): Progress;
}
```

🇨 **C · Call the Returned Pacer and Release It**

```c
polyglue_token pacer = {0};
uint8_t goesOn = 0;
demo_downloader_pacer(downloader, 2, &pacer, NULL);
demo_progress_invoke(pacer, 1, 3, &goesOn, NULL);
polyglue_provider_release(pacer, NULL);
```

A synchronous operation can take an optional callback. Pass `demo_optional_progress_none()` for no callback, or `demo_optional_progress_some(progress)` for one. A present callback has the lifetime of its parameter.

📄 **IDL · Describe a Download With an Optional Progress Callback**

```idl
interface Downloader {
    maybe(size: int64, progress: optional<Progress>): int64;
}
```

🇨 **C · Download With and Without Progress**

```c
int64_t done = 0;
demo_downloader_maybe(downloader, 2, demo_optional_progress_none(), &done, NULL);
demo_downloader_maybe(downloader, 2, demo_optional_progress_some(progress), &done, NULL);
```

A callback can take a callback or return one. A callback it receives lasts for that call, and a callback it returns belongs to the caller. In C, the progress token a survey receives is a lease for that call.

📄 **IDL · Describe a Survey and a Brand**

```idl
callback Progress(done: int64, total: int64): bool;
callback Label(value: string): string;
callback Survey(size: int64, progress: Progress): int64;
callback Brand(prefix: string): Label;

interface Downloader {
    survey(size: int64, survey: Survey): int64;
    brand(brand: Brand): string;
}
```

🇨 **C · Survey With the Lent Progress Callback**

```c
static polyglue_status POLYGLUE_CALL demo_check_survey(void* cookie, int64_t size, polyglue_token lentProgress, int64_t* result, polyglue_error_details** details) {
    (void)cookie;
    int64_t done = 0;
    uint8_t goesOn = 1;

    while (done < size && goesOn) {
        const polyglue_status status = demo_progress_invoke(lentProgress, done + 1, size, &goesOn, details);

        if (status != POLYGLUE_OK) {
            return status;
        }

        done += goesOn ? 1 : 0;
    }

    *result = done;
    return POLYGLUE_OK;
}
```

🇨 **C · Pass the Survey**

```c
int64_t surveyed = 0;
demo_downloader_survey(downloader, 4, survey, &surveyed, NULL);
```

Records, lists, optional values and `Result` values can hold callbacks, also in async operations. Whoever reads the value owns its callbacks, so it may keep them and call them later. A C record holds the callback token, and native code retains it when it keeps the value.

📄 **IDL · Describe a Task That Holds Its Progress Callback**

```idl
record Task {
    name: string;
    progress: Progress;
    later: optional<Progress>;
}

interface Downloader {
    start(task: Task): int64;
    forget(): void;
}
```

🇨 **C · Pass a Task That Holds the C Progress Callback**

```c
const demo_task task = {{(const uint8_t*)"fetch", 5}, progress, demo_optional_progress_none()};
int64_t started = 0;
demo_downloader_start(downloader, task, &started, NULL);
demo_downloader_forget(downloader, NULL);
```

The downloader keeps the task, so it holds the C progress callback until it forgets the task. Close the C attachment only after that.

A variant case and a map value hold callbacks too. Set the tag and the payload member of a variant, and the key and value of each map entry.

📄 **IDL · Describe a Plan and a Board Paced by a Callback**

```idl
variant Plan {
    Fixed: int64;
    Paced: Progress;
}

interface Downloader {
    chart(plan: Plan): int64;
    board(progress: map<string, Progress>): int64;
    forget(): void;
}
```

🇨 **C · Pass a Plan and a Board That Hold the C Progress Callback**

```c
demo_plan plan = {0};
plan.tag = DEMO_PLAN_PACED;
plan.payload.paced = progress;
int64_t charted = 0;
demo_downloader_chart(downloader, plan, &charted, NULL);
demo_map_6_string_progress_entry entries[1] = {{{(const uint8_t*)"fetch", 5}, progress}};
const demo_map_6_string_progress board = {entries, 1};
int64_t boarded = 0;
demo_downloader_board(downloader, board, &boarded, NULL);
demo_downloader_forget(downloader, NULL);
```

### 🌊 Streams

An operation can return `Stream<T>`, a sequence of items that arrive over time. The provider creates the stream, returns the source and keeps the producer.

📄 **IDL · Describe a Store That Sends a Stream of Numbers**

```idl
interface Store {
    watch(): Stream<int32>;
}
```

⚙️ **C · Send Numbers Into the Stream**

```c
static polyglue_token producer = POLYGLUE_TOKEN_INIT;

static polyglue_status POLYGLUE_CALL watch(void *cookie, demo_store_watch_submit submit, void *resultCookie, polyglue_error_details **details) {
    const polyglue_token *context = cookie;
    polyglue_token source = POLYGLUE_TOKEN_INIT;
    (void)details;
    const polyglue_status status = polyglue_stream_create(*context, POLYGLUE_STREAM_DEFAULT_CAPACITY, &producer, &source, NULL);

    if (status != POLYGLUE_OK) {
        return status;
    }

    return submit(resultCookie, source);
}
```

The consumer subscribes and asks for a number of items. The producer offers items and ends the stream.

⚙️ **C · Subscribe and Read Each Number**

```c
polyglue_token source = POLYGLUE_TOKEN_INIT;
polyglue_token subscription = POLYGLUE_TOKEN_INIT;
demo_store_watch(store, &source, NULL);
polyglue_stream_subscribe(source, &subscription, NULL);
polyglue_stream_request(subscription, 2, NULL);

demo_stream_int32_offer(producer, 1);
demo_stream_int32_offer(producer, 2);
polyglue_stream_end(producer, POLYGLUE_OK, NULL);
polyglue_stream_release(producer, NULL);

demo_stream_int32_event event;

while (demo_stream_int32_take(subscription, &event) == POLYGLUE_OK) {
    if (event.kind == POLYGLUE_STREAM_END) {
        printf("end: %s\n", polyglue_status_name(event.status));
        demo_stream_int32_event_clear(&event);
        break;
    }

    printf("item %d\n", event.value);
    demo_stream_int32_event_clear(&event);
}

polyglue_stream_clear(&subscription);
polyglue_stream_clear(&source);
```

A producer that cannot go on ends the stream with `polyglue_stream_fail` and owned error details whose code is the failure status. The call takes the details in every case. The end event then holds them in `event.details` until you clear the event, so always clear an end event too.

⚙️ **C · Fail the Stream With a Message**

```c
polyglue_error_details *failure = NULL;
polyglue_error_details_publish(&failure, POLYGLUE_PROVIDER_FAILED, polyglue_error_text(""), polyglue_error_text("provider"), polyglue_error_text("The store is closed"));

if (failure != NULL) {
    polyglue_stream_fail(producer, failure, NULL);
} else {
    polyglue_stream_end(producer, POLYGLUE_PROVIDER_FAILED, NULL);
}
```

⚙️ **C · Read the Message of a Failed End**

```c
if (event.kind == POLYGLUE_STREAM_END && event.details != NULL) {
    const polyglue_bytes_view message = polyglue_error_details_message(event.details);
    printf("failed: %.*s\n", (int)message.size, (const char *)message.data);
}

demo_stream_int32_event_clear(&event);
```

`_offer` returns `POLYGLUE_NOT_READY` when the consumer has not asked for more items or the queue is full, and the producer then keeps the item. `_take` returns `POLYGLUE_NOT_READY` when nothing has arrived yet. Register a wakeup with `polyglue_stream_watch` instead of polling. Its `polyglue_notification` needs `data`, `notify` and `destroy`, and the stream calls `notify` once, when an item arrives or the stream ends, so the reader takes what has arrived and watches again, as `read_readings` in [examples/native-streams/readings-c.c](../../examples/native-streams/readings-c.c) does. Async operations can return streams too, as [examples/native-async-streams/ticker-c.c](../../examples/native-async-streams/ticker-c.c) shows.

An item can also hold interfaces and `DataRef` values inside a record, an optional, a list, a map, a `Result` or a variant. `_offer` retains every owner the item names, so you can release your own right after it. The item keeps them until the consumer clears its event or the stream drops it.

📄 **IDL · Describe a Press That Streams Pages**

```idl
record Page {
    cover: optional<DataRef>;
    chunks: list<DataRef>;
}

interface Press {
    pages(): Stream<Page>;
}
```

⚙️ **C · Offer a Page and Release Your Own Owner**

```c
polyglue_token cover = POLYGLUE_TOKEN_INIT;
polyglue_data_retain(photo, &cover, NULL);
const demo_page page = {{1, cover}, {&cover, 1}};
demo_stream_page_offer(producer, page);
polyglue_data_clear(&cover);
```

This comes from [archive-c.c](../../examples/native-data-values/archive-c.c).

### 🧱 Buffers

`DataView` and `MutableDataView` lend your memory to the provider for one sync call, without a copy. `DataRef` is a shared buffer that many owners can hold.

📄 **IDL · Describe a Store That Reads and Fills Bytes**

```idl
interface Store {
    checksum(data: DataView): uint32;
    fill(target: MutableDataView): void;
}
```

⚙️ **C · Add Up and Fill a Small Buffer**

```c
uint8_t buffer[4] = {1, 2, 3, 4};
uint32_t sum = 0;
const polyglue_bytes_view input = {buffer, sizeof(buffer)};
const polyglue_mutable_bytes_view output = {buffer, sizeof(buffer)};
demo_store_checksum(store, input, &sum, NULL);
demo_store_fill(store, output, NULL);
```

The provider must not keep a view after it returns. Views are allowed only as parameters of sync operations.

📄 **IDL · Describe a Store That Returns Shared Bytes**

```idl
interface Store {
    load(): DataRef;
}
```

⚙️ **C · Copy Bytes Into Shared Data**

```c
const uint8_t bytes[] = {1, 2, 3};
const polyglue_bytes_view view = {bytes, sizeof(bytes)};
polyglue_token stored = POLYGLUE_TOKEN_INIT;
polyglue_data_copy(context, view, &stored, NULL);

polyglue_token data = POLYGLUE_TOKEN_INIT;
uint64_t size = 0;

if (demo_store_load(store, &data, NULL) == POLYGLUE_OK) {
    polyglue_data_size(data, &size, NULL);
}

polyglue_data_clear(&data);
polyglue_data_clear(&stored);
```

Here the provider returns `stored` with `submit(result_cookie, stored)`. Passing a `DataRef` never copies the bytes. Read or change the contents with `polyglue_data_read` and `polyglue_data_write`, which give your function a view for the duration of the call. Each owner releases its own handle with `polyglue_data_clear`. `polyglue/data.h` also has `polyglue_data_allocate`, `polyglue_data_adopt` and `polyglue_data_slice`. See [examples/native-data-values/archive-c.c](../../examples/native-data-values/archive-c.c).

### ✏️ Names

`@c.name("...")` replaces the derived part of a C name. The prefix and the kind part such as `_value_` stay. This example uses the `names` module from [examples/native-names](../../examples/native-names/accounts-c.c).

📄 **IDL · Describe a User With Custom C Names**

```idl
@c.name("account")
record UserRecord {
    @c.name("accountId") id: uint64;
    name: string;
}

interface Store {
    @c.name("fetch")
    find(id: uint64): UserRecord;
}

@c.name("limit")
const MaxItems: int32 = 4;
```

⚙️ **C · Read a Field by Its Custom Name**

```c
names_account_owned account = {0};

if (names_store_fetch(store, 9, &account, NULL) == POLYGLUE_OK) {
    printf("%llu\n", (unsigned long long)account.accountId);
}

names_account_owned_clear(&account);
```

The constant becomes `NAMES_LIMIT`. Every PolyGlue target uses the C header, so `@c.name` changes the C symbol for all of them. The C target ignores `@cpp.name` and other language annotations.

## 🚨 Error Details

Every generated operation takes a last `polyglue_error_details **details` output. Pass `NULL` when you only need the status. When the call fails, it fills the output with the failing operation, the phase and a safe UTF-8 message of at most 4096 bytes, and you release it with `polyglue_error_details_destroy`. A successful call leaves it empty.

The runtime functions, such as `polyglue_context_open` and `polyglue_service_get`, take the same output. Their operation is the name of the function, their phase is `runtime` and their message says what the status means. A poll that has no outcome yet returns `POLYGLUE_NOT_READY` and fills nothing, because it has not failed.

⚙️ **C · Print Why a Runtime Function Failed**

```c
polyglue_error_details *details = NULL;

if (polyglue_provider_release(owner, &details) != POLYGLUE_OK) {
    const polyglue_bytes_view operation = polyglue_error_details_operation(details);
    const polyglue_bytes_view message = polyglue_error_details_message(details);
    fprintf(stderr, "%.*s: %.*s\n", (int)operation.size, (const char *)operation.data, (int)message.size, (const char *)message.data);
    polyglue_error_details_destroy(details);
}
```

The generated helpers that bind an implementation, start or complete an async operation, or move a stream element return only a status.

⚙️ **C · Print Why a Call Failed**

```c
polyglue_error_details *details = NULL;

if (calculator_calculator_sum(owner, invalid, &answer, &details) != POLYGLUE_OK) {
    const polyglue_bytes_view message = polyglue_error_details_message(details);
    fprintf(stderr, "%.*s\n", (int)message.size, (const char *)message.data);
    polyglue_error_details_destroy(details);
}
```

A C provider receives the same output as its last argument and explains its failure with `polyglue_error_details_publish`. Publishing never changes the status: it keeps details that a nested call already published, and an allocation failure leaves the output empty.

⚙️ **C · Report Why Your Implementation Failed**

```c
polyglue_error_details_publish(details, POLYGLUE_PROVIDER_FAILED, polyglue_error_text("calculator.Calculator.sum"), polyglue_error_text("provider"), polyglue_error_text("Negative operands are rejected"));
return POLYGLUE_PROVIDER_FAILED;
```

## 🪶 Weak References

A `WeakRef<T>` parameter, result or record field is a `polyglue_token` weak ticket. It never keeps the implementation alive.

⚙️ **C · Keep a Weak Reference and Check It Later**

```c
polyglue_token weak = POLYGLUE_TOKEN_INIT;
polyglue_token owner = POLYGLUE_TOKEN_INIT;
uint32_t present = 0;

polyglue_provider_weaken(listener, &weak, NULL);
polyglue_weak_upgrade(weak, &owner, &present, NULL);
```

`polyglue_weak_upgrade` sets `present` to 1 and returns a new owner while some owner still holds the implementation, and sets it to 0 after the last owner has gone. Release the owner with `polyglue_provider_release`, copy a weak ticket with `polyglue_weak_retain` and release it with `polyglue_weak_release`. A token of another kind fails with `POLYGLUE_WRONG_HANDLE_KIND` and a token from another process with `POLYGLUE_INVALID_ORIGIN`, never as absence.

Weak tickets also cross in lists, map values, results, async operations and streams. A list of weak references to `Housemate` is `<prefix>_list_weak_housemate`.

📄 **IDL · Describe a Doorbell That Gathers Housemates Weakly**

```idl
interface Doorbell {
    gather(housemates: list<WeakRef<Housemate>>): list<WeakRef<Housemate>>;
}
```

⚙️ **C · Keep Only the Housemates That Still Answer**

```c
const polyglue_token items[] = {weakAnna, weakBen};
const demo_list_weak_housemate input = {items, 2};
demo_list_weak_housemate_owned present = {0};

if (demo_doorbell_gather(doorbell, input, &present, NULL) == POLYGLUE_OK) {
    printf("%llu housemates answer\n", (unsigned long long)present.count);
}

demo_list_weak_housemate_owned_clear(&present);
```

The `_owned_clear` function releases every weak ticket the list owns. An async operation retains each weak ticket it carries, including those inside records and lists, and releases them when it ends. Each stream item retains its own weak tickets until you clear its event.

## 🚀 Next Steps

- [IDL feature guide](../idl-feature-guide.md) explains every IDL construct.
- [Cross-layer calls](../cross-layer-calls.md) shows how C code calls code in other languages and how other languages call C.
- [Configuration](../configuration.md) lists every `module.yaml` setting and CLI option.
- [Getting started](../getting-started.md) walks through a first project from start to finish.
