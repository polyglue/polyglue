# PolyGlue for C

PolyGlue reads your IDL files and writes one C11 header, `polyglue-native.h`, plus a small runtime library in a `support` folder. The header gives you plain C structs for your records, a table of function pointers for each interface, and one call function for each operation. You implement an interface by filling a table with your own functions. You call an interface by passing a handle to the generated call function. Any other language that PolyGlue supports can implement or call the same interface in the same process.

## Generate and build

Put your IDL file next to a `module.yaml` that declares the `c` target.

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

```yaml
module:
  name: calculator
sources: [calculator.idl]
targets:
  c: {}
```

Run the generator from a checkout of PolyGlue.

```bash
uv run --locked polyglue generate --config calculator/module.yaml --target c --output build/generated-c
```

The output folder contains these files.

| Path | What it is |
| --- | --- |
| `polyglue-native.h` | Your bindings. Include this header in your C code. |
| `support/` | The PolyGlue runtime sources and headers, with a `CMakeLists.txt` that builds them. |
| `polyglue-abi.json` | The size, alignment and field offsets of every generated C type. |
| `polyglue-manifest.json` | The list of generated files with their hashes. PolyGlue uses it to update the folder safely. |

Generated names start with `polyglue_` followed by the module name, such as `polyglue_calculator_`. Set `targets.c.prefix` in `module.yaml` to use another prefix, and `targets.c.include_prefix` to publish the header as `include/<prefix>/<module>.h`. See [configuration](../configuration.md) for every setting.

The runtime is written in C++20, so your project needs a C++20 compiler even when all your own code is C. This CMake file is based on [examples/native/CMakeLists.txt](../../examples/native/CMakeLists.txt), which CI builds and runs.

```cmake
cmake_minimum_required(VERSION 3.25)
project(MyApp LANGUAGES C CXX)

set(POLYGLUE_GENERATED_DIR "" CACHE PATH "Directory containing generated native bindings")
add_subdirectory("${POLYGLUE_GENERATED_DIR}/support" support)

add_executable(app main.c)
set_target_properties(app PROPERTIES C_STANDARD 11 C_STANDARD_REQUIRED ON C_EXTENSIONS OFF)
target_include_directories(app PRIVATE "${POLYGLUE_GENERATED_DIR}")
target_link_libraries(app PRIVATE PolyGlue::runtime)
```

```bash
cmake -S . -B build/app -DPOLYGLUE_GENERATED_DIR="$PWD/build/generated-c"
cmake --build build/app
```

The runtime builds as a static library by default. Pass `-DPOLYGLUE_SHARED=ON` to build it as a shared library.

The bundle also has a `polyglue-integration.cmake`. Instead of adding the support folder yourself, include that file and call `polyglue_attach_generated(app)`. The [C++ guide](cpp.md#use-the-integration-file) shows it.

## Contexts and providers

Everything in PolyGlue happens inside a context. A context owns the providers and handles that you create in it. You open it once, use it, and close it at the end.

A provider is your implementation of an interface. You write one C function per operation, put the functions in the generated table, and bind the table. Binding gives you an owner handle of type `polyglue_token`. You pass that handle to the generated call functions. When you release the last owner handle, PolyGlue calls your `destroy` function with your cookie.

Every function returns a `polyglue_status`. `POLYGLUE_OK` means success. `polyglue_status_name` turns any status into a readable name.

`polyglue_context_open` takes the context options first. Pass `NULL` for a context without limits. To bound how many objects of a kind the context may hold at once, fill `polyglue_context_options` and set the limits you need. A limit counts only when `isSet` is 1, and a set limit must be at least 1. An unset limit leaves that kind unbounded. Creating one more object than a limit allows fails with `POLYGLUE_RESOURCE_EXHAUSTED` and creates nothing, and releasing an object frees its place again.

```c
polyglue_context_options options = {{POLYGLUE_ABI_VERSION, sizeof(polyglue_context_options)}};
options.providers = (polyglue_limit){1, 0, 16};
options.operations = (polyglue_limit){1, 0, 64};

polyglue_token context = {0};
polyglue_status status = polyglue_context_open(&options, &context);
```

The limits are `providers`, `operations`, `cancellations`, `values`, `references`, `attachments`, `streams` and `data`.

This complete program implements the calculator above in C and calls it from C. It is a short version of [examples/native/calculator-fixture.c](../../examples/native/calculator-fixture.c) and [examples/native/calculator-c.c](../../examples/native/calculator-c.c).

```c
#include <stdio.h>

#include "polyglue-native.h"

static polyglue_status POLYGLUE_CALL sum(void *cookie, polyglue_calculator_value_operands input, polyglue_calculator_value_answer *result) {
    (void)cookie;

    if (input.leftValue < 0) {
        return POLYGLUE_PROVIDER_FAILED;
    }

    result->value = (int64_t)input.leftValue + input.rightValue;
    result->nonnegativeRight = input.rightValue >= 0;
    result->ratio = 0.0f;
    result->precision = 0.0;
    return POLYGLUE_OK;
}

static polyglue_status POLYGLUE_CALL reset(void *cookie) {
    (void)cookie;
    return POLYGLUE_OK;
}

static void POLYGLUE_CALL destroy(void *cookie) {
    (void)cookie;
}

int main(void) {
    static const polyglue_calculator_interface_calculator_table table = {
        {POLYGLUE_ABI_VERSION, sizeof(polyglue_calculator_interface_calculator_table)},
        sum,
        reset,
    };
    polyglue_token context = {0};
    polyglue_token calculator = {0};

    if (polyglue_context_open(NULL, &context) != POLYGLUE_OK) {
        return 1;
    }

    if (polyglue_calculator_interface_calculator_bind(context, &table, NULL, destroy, &calculator) != POLYGLUE_OK) {
        return 1;
    }

    const polyglue_calculator_value_operands input = {40, 2};
    polyglue_calculator_value_answer answer = {0};
    const polyglue_status status = polyglue_calculator_call_calculator_sum(calculator, input, &answer);

    if (status == POLYGLUE_OK) {
        printf("%lld\n", (long long)answer.value);
    } else {
        printf("failed: %s\n", polyglue_status_name(status));
    }

    polyglue_provider_release(calculator);
    polyglue_context_close(context);
    polyglue_context_release(context);
    return status == POLYGLUE_OK ? 0 : 1;
}
```

The same pattern applies to every interface.

| Generated name | Use |
| --- | --- |
| `polyglue_<module>_interface_<interface>_table` | The table you fill with your functions. The first member is always `{POLYGLUE_ABI_VERSION, sizeof(table)}`. |
| `polyglue_<module>_interface_<interface>_bind` | Creates a provider from your table, cookie and `destroy` function. |
| `polyglue_<module>_interface_<interface>_contract` | Returns the contract ID of the interface. |
| `polyglue_<module>_interface_<interface>_service_key` | Returns the key of the interface's service slot. |
| `polyglue_<module>_call_<interface>_<operation>` | Calls one operation through an owner handle. |

The handle can point to a provider written in any language, not only C. A failed call leaves your output zeroed. A provider returns `POLYGLUE_PROVIDER_FAILED` to report a failure, and the caller receives that status. Release every provider before you close the context, then release the context.

## Share services with service slots

You can pass provider handles around directly. When one part of a program provides a service and another part needs to find it, use the service slots from `polyglue/service.h`.

Every interface has one service slot for the whole process. Any language can set an implementation in it, and the last one set wins. The generated `_service_key` function names the slot. It holds the interface name as `<module>.<Interface>`, so a service set from Swift, Kotlin or C++ is found from C.

The slots live in the process runtime. `polyglue_runtime_context` returns it, and creates it the first time you call it. Bind your provider in that context, set it, and release your handle. The slot keeps its own reference.

```c
#include <polyglue/service.h>

const polyglue_service_key key = polyglue_calculator_interface_calculator_service_key();
polyglue_token context = {0};
polyglue_token provider = {0};

polyglue_runtime_context(&context);
polyglue_calculator_interface_calculator_bind(context, &table, NULL, destroy, &provider);
polyglue_service_set(key, provider);
polyglue_provider_release(provider);
```

`polyglue_service_get` returns a handle that reaches the current implementation on every call. You can get it before anything is set. A call fails with `POLYGLUE_MISSING_SERVICE` while the slot is empty. Release the handle with `polyglue_provider_release` when you are done.

```c
polyglue_token calculator = {0};
polyglue_calculator_value_answer answer = {0};
const polyglue_calculator_value_operands input = {40, 2};

polyglue_service_get(key, &calculator);
polyglue_calculator_call_calculator_sum(calculator, input, &answer);
polyglue_provider_release(calculator);
```

| Function | Behavior |
| --- | --- |
| `polyglue_service_set` | Puts the implementation in the slot. The previous one is released after its running calls finish. |
| `polyglue_service_clear` | Empties the slot. It never brings back an earlier implementation. |
| `polyglue_service_contains` | Writes 1 when the slot holds an implementation right now. |
| `polyglue_service_notify` | Tells every observer that the service's data changed. |
| `polyglue_service_observe` | Calls your function after every set, clear and notify of the slot. |
| `polyglue_service_observation_close` | Stops the observation. |

An observer is a `polyglue_notification` with your `data`, a `notify` function and a `destroy` function. `notify` runs on the thread that changed the slot. It never runs twice at the same time for one observation, and several changes can arrive as one call. Read the new data through the service's operations. `destroy` runs once, after the last `notify` returns, so you can free `data` there. Pass the runtime context as the scope.

```c
static void POLYGLUE_CALL calculator_changed(void *data) {
    ++*(int *)data;
}

static void POLYGLUE_CALL observer_released(void *data) {
    (void)data;
}

static int changes = 0;
polyglue_notification notification = {&changes, calculator_changed, observer_released};
polyglue_token observation = {0};

polyglue_service_observe(context, key, &notification, &observation);
polyglue_service_notify(key);
polyglue_service_observation_close(observation);
```

Closing never waits for a `notify` that is running, so `notify` may close its own observation. The full example is [examples/native-registry/registry-c.c](../../examples/native-registry/registry-c.c), and [tests/native/service-slots.c](../../tests/native/service-slots.c) covers every case. [Share services between layers](../cross-layer-calls.md#c-function-tables) implements a media player in C with a pthread mutex.

## Types

The table uses the default prefix `polyglue_<module>`. `<name>` is the IDL name in snake case.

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
| `enum` | `polyglue_<module>_enum_<name>`, an `int32_t` |
| `flags` | `polyglue_<module>_flags_<name>`, a `uint32_t` |
| `record` | `polyglue_<module>_value_<name>`, and `polyglue_owned_polyglue_<module>_value_<name>` for results that own text, bytes or lists |
| `variant` | `polyglue_<module>_variant_<name>` |
| `optional<T>` | `polyglue_<module>_optional_<T>` |
| `array<T>` | `polyglue_<module>_array_<T>` as input, an owned `polyglue_token` as result |
| `list<T>` | `polyglue_<module>_list_<T>` as input. The result is an owned `polyglue_token` for scalars, enums, flags, text and bytes, and an owned struct for records. |
| `set<K>`, `map<K, V>` | `polyglue_<module>_set_<K>` and `polyglue_<module>_map_<n>_<K>_<V>`, with owned forms |
| `Result<T, E>` | `polyglue_<module>_result_<n>_<T>_<E>`, with an owned form |
| interface, `callback`, `CancellationToken`, `Stream<T>`, `DataRef` | `polyglue_token` |
| `DataView`, `MutableDataView` | `polyglue_bytes_view`, `polyglue_mutable_bytes_view` |

Some generated names contain a number, such as `result_6_string_enum_load_error`. Copy the exact name from `polyglue-native.h`.

Two rules apply to every type. First, zero-initialize every output before a call. A call refuses an output that still holds a value and returns `POLYGLUE_INVALID_ARGUMENT`. Second, every owned result has a cleanup function, such as `polyglue_value_clear` or a generated `_clear` function. The cleanup releases what the value owns and zeroes it, so you can reuse the variable.

## Features

The examples below use a module named `demo`, unless they say otherwise. The variables `context` and `store` are an open context and a bound provider of the interface in the IDL.

### Records and field defaults

A record becomes a C struct with the same fields in the same order, named in camelCase like every PolyGlue variable and field.

```idl
record Settings {
    retries: int32 = 3;
    name: string = "main";
}

interface Store {
    echo(input: Settings): Settings;
}
```

```c
const polyglue_demo_value_settings input = {3, {(const uint8_t *)"main", 4}};
polyglue_owned_polyglue_demo_value_settings output = {0};

if (polyglue_demo_call_store_echo(store, input, &output) == POLYGLUE_OK) {
    printf("retries: %d\n", output.retries);
}

polyglue_owned_polyglue_demo_value_settings_clear(&output);
```

C has no default values, so you always set every field yourself. A record that only holds scalars, like `Answer` in the calculator, has no owned form and no cleanup.

### Text and bytes

`string` is UTF-8 text and `bytes` is binary data. Both may contain zero bytes, because the length is explicit.

```idl
interface Store {
    echo(text: string): string;
    copy(data: bytes): bytes;
}
```

A provider returns text through the `submit` function it receives. `submit` copies the value right away.

```c
static polyglue_status POLYGLUE_CALL echo(void *cookie, polyglue_bytes_view text, polyglue_submit_polyglue_demo_call_store_echo submit, void *resultCookie) {
    (void)cookie;
    return submit(resultCookie, text);
}
```

A caller receives a `polyglue_token` and reads it with `polyglue_value_read`.

```c
static polyglue_status POLYGLUE_CALL print_text(void *cookie, polyglue_bytes_view view) {
    (void)cookie;
    printf("%.*s\n", (int)view.size, (const char *)view.data);
    return POLYGLUE_OK;
}

const polyglue_bytes_view hello = {(const uint8_t *)"hello", 5};
polyglue_token reply = {0};

if (polyglue_demo_call_store_echo(store, hello, &reply) == POLYGLUE_OK) {
    polyglue_value_read(reply, POLYGLUE_VALUE_UTF8, print_text, NULL);
}

polyglue_value_clear(&reply);
```

Your input view only needs to stay valid until the call returns. Invalid UTF-8 is rejected with `POLYGLUE_INVALID_ARGUMENT`, and a single value is limited to 64 MiB. Use `POLYGLUE_VALUE_BYTES` to read a `bytes` result.

### Enums

An enum becomes an `int32_t` type with one constant per member.

```idl
enum Mode { Idle = 0, Busy = 1 }

interface Store {
    mode(input: Mode): Mode;
}
```

```c
polyglue_demo_enum_mode next = POLYGLUE_DEMO_ENUM_MODE_IDLE;
polyglue_status status = polyglue_demo_call_store_mode(store, POLYGLUE_DEMO_ENUM_MODE_IDLE, &next);
```

An unknown value fails with `POLYGLUE_INVALID_ARGUMENT` when you pass it, and with `POLYGLUE_INVALID_DESCRIPTOR` when a provider returns it.

### Flags

Flags become a `uint32_t` type with one constant per member. Combine them with `|`.

```idl
flags Access { Read = 1, Write = 2 }

interface Store {
    access(input: Access): Access;
}
```

```c
const polyglue_demo_flags_access wanted = POLYGLUE_DEMO_FLAGS_ACCESS_READ | POLYGLUE_DEMO_FLAGS_ACCESS_WRITE;
polyglue_demo_flags_access granted = 0;
polyglue_status status = polyglue_demo_call_store_access(store, wanted, &granted);
```

Zero is the empty set. A bit that the IDL does not declare is rejected like an unknown enum value.

### Optionals

`optional<T>` becomes a struct with `present` and `value`. The generated `_some` and `_none` functions build one.

```idl
interface Store {
    find(key: optional<string>): optional<int32>;
}
```

```c
const polyglue_bytes_view key = {(const uint8_t *)"apple", 5};
polyglue_owned_polyglue_demo_optional_int32 found = {0};

if (polyglue_demo_call_store_find(store, polyglue_demo_optional_string_some(key), &found) == POLYGLUE_OK && found.present) {
    printf("found %d\n", found.value);
}

polyglue_owned_polyglue_demo_optional_int32_clear(&found);
```

A provider returns absence with `submit(result_cookie, polyglue_demo_optional_int32_none())`. See [examples/native-optional/optional-c.c](../../examples/native-optional/optional-c.c) for optional records and fields.

### Arrays

`array<T>` is a sequence of numbers or booleans. You pass a pointer and a count.

```idl
interface Store {
    sum(values: array<int32>): array<int32>;
}
```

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
const polyglue_demo_array_int32 input = {numbers, 3};
polyglue_token output = {0};

if (polyglue_demo_call_store_sum(store, input, &output) == POLYGLUE_OK) {
    polyglue_array_read(output, POLYGLUE_SCALAR_I32, print_numbers, NULL);
}

polyglue_value_clear(&output);
```

Each element type has its own kind constant, from `POLYGLUE_SCALAR_BOOL` to `POLYGLUE_SCALAR_F64`, defined in `polyglue/array.h`.

### Lists

`list<T>` holds scalars, enums, flags, text, bytes, records, optionals or other lists. Lists of text and bytes are read with `polyglue_list_read`.

```idl
interface Store {
    echo(values: list<string>): list<string>;
}
```

```c
static polyglue_status POLYGLUE_CALL print_names(void *cookie, const polyglue_list_access *list) {
    (void)cookie;

    for (uint64_t index = 0; index < polyglue_list_count(list); ++index) {
        polyglue_bytes_view name = {0};
        polyglue_list_get(list, index, &name);
        printf("%.*s\n", (int)name.size, (const char *)name.data);
    }

    return POLYGLUE_OK;
}

const polyglue_bytes_view names[] = {{(const uint8_t *)"ana", 3}, {(const uint8_t *)"bob", 3}};
const polyglue_demo_list_string input = {names, 2};
polyglue_token output = {0};

if (polyglue_demo_call_store_echo(store, input, &output) == POLYGLUE_OK) {
    polyglue_list_read(output, POLYGLUE_LIST_UTF8, print_names, NULL);
}

polyglue_value_clear(&output);
```

A list of records returns an owned struct with an `items` array and a `count`.

```idl
record Item { id: int32; }

interface Store {
    echo(values: list<Item>): list<Item>;
}
```

```c
const polyglue_demo_value_item items[] = {{1}, {2}};
const polyglue_demo_list_value_item input = {items, 2};
polyglue_owned_polyglue_demo_list_value_item output = {0};

if (polyglue_demo_call_store_echo(store, input, &output) == POLYGLUE_OK) {
    for (uint64_t index = 0; index < output.count; ++index) {
        printf("%d\n", output.items[index].id);
    }
}

polyglue_owned_polyglue_demo_list_value_item_clear(&output);
```

Read a list of numbers with `polyglue_array_read` and a list kind such as `POLYGLUE_LIST_I32`, which differs from the array kind. A list of enums uses `POLYGLUE_LIST_I32` and a list of flags uses `POLYGLUE_LIST_U32`.

A record can list itself, directly or through other records. Clearing the owned root clears the whole tree. This example comes from [examples/native-recursive-records](../../examples/native-recursive-records/garden-c.c).

```idl
record Node {
    name: string;
    children: list<Node>;
}
```

```c
polyglue_garden_value_node leaves[2] = {{text("a"), {NULL, 0}}, {text("b"), {NULL, 0}}};
const polyglue_garden_value_node root = {text("r"), {leaves, 2}};
polyglue_owned_polyglue_garden_value_node copy = {0};

if (polyglue_garden_call_garden_echo(garden, root, &copy) == POLYGLUE_OK) {
    printf("%llu children\n", (unsigned long long)copy.children.count);
}

polyglue_owned_polyglue_garden_value_node_clear(&copy);
```

A record must reach itself through a list. Holding itself through an optional or a map value is rejected.

### Sets and maps

A set is an array of keys. A map is an array of entries with `key` and `value`. Keys can be `bool`, integers, `string` or enums.

```idl
interface Store {
    tags(values: set<string>): map<string, int32>;
}
```

```c
const polyglue_bytes_view words[] = {{(const uint8_t *)"red", 3}, {(const uint8_t *)"blue", 4}};
const polyglue_demo_set_string input = {words, 2};
polyglue_owned_polyglue_demo_map_6_string_int32 output = {0};

if (polyglue_demo_call_store_tags(store, input, &output) == POLYGLUE_OK) {
    for (uint64_t index = 0; index < output.count; ++index) {
        printf("value %d\n", output.items[index].value);
    }
}

polyglue_owned_polyglue_demo_map_6_string_int32_clear(&output);
```

A duplicate key fails with `POLYGLUE_INVALID_ARGUMENT`, and PolyGlue never keeps the last one silently. Do not rely on the order of the entries. In the owned result, each text key is a `polyglue_token`.

### Variants

A variant holds exactly one of its cases. C uses a `tag` and a `payload` union, with one constant per case.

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

```c
polyglue_demo_variant_shape circle = {0};
circle.tag = POLYGLUE_DEMO_VARIANT_SHAPE_CIRCLE;
circle.payload.circle = 2.5;
polyglue_demo_variant_shape echoed = {0};

if (polyglue_demo_call_store_echo(store, circle, &echoed) == POLYGLUE_OK) {
    switch (echoed.tag) {
        case POLYGLUE_DEMO_VARIANT_SHAPE_CIRCLE:
            printf("circle %f\n", echoed.payload.circle);
            break;
        case POLYGLUE_DEMO_VARIANT_SHAPE_SQUARE:
            printf("square %f\n", echoed.payload.square);
            break;
        case POLYGLUE_DEMO_VARIANT_SHAPE_EMPTY:
            printf("empty\n");
            break;
    }
}
```

An unknown tag fails with `POLYGLUE_INVALID_ARGUMENT`. When a case holds text, bytes or lists, PolyGlue also generates an owned form with a `_clear` function.

### Date and time

`date`, `timestamp` and `duration` are 64-bit integers with a fixed meaning. No conversion uses the local time zone.

```idl
interface Store {
    echo(day: date, at: timestamp, wait: duration): timestamp;
}
```

```c
const polyglue_date day = 19723;
const polyglue_timestamp at = INT64_C(1704067200000000);
const polyglue_duration wait = INT64_C(1500000000);
polyglue_timestamp later = 0;
polyglue_status status = polyglue_demo_call_store_echo(store, day, at, wait, &later);
```

Here `day` is 2024-01-01, `at` is midnight UTC on that day, and `wait` is 1.5 seconds. A date outside the years 0001 to 9999 fails with `POLYGLUE_INVALID_ARGUMENT`.

### Constants

A public `const` becomes a C constant named `POLYGLUE_<MODULE>_<NAME>`. This example uses the `limits` module from [examples/native-constants](../../examples/native-constants/limits-c.c).

```idl
const MaxItems: uint32 = 128;
const Name: string = "Olá \"PolyGlue\" ??=";
const Primes: list<int32> = [2, 3, 5, 7];
```

```c
uint8_t buffer[POLYGLUE_LIMITS_MAX_ITEMS] = {0};
printf("%.*s\n", (int)POLYGLUE_LIMITS_NAME.size, (const char *)POLYGLUE_LIMITS_NAME.data);

for (uint64_t index = 0; index < POLYGLUE_LIMITS_PRIMES.count; ++index) {
    printf("%d\n", POLYGLUE_LIMITS_PRIMES.data[index]);
}
```

Numbers, booleans, enums and flags are macros, so they work in array sizes and `switch` labels. Text is a `polyglue_bytes_view`, and lists and arrays are views over read-only data.

A `bytes` constant is written as a list of numbers from 0 to 255 and becomes a `polyglue_bytes_view`. An optional constant becomes the module's optional struct, with `present` and `value`. This example comes from [examples/native-value-constants](../../examples/native-value-constants/settings-c.c).

```idl
const Signature: bytes = [80, 0, 255];
const Retries: optional<int32> = 3;
const Silence: optional<string> = null;
```

```c
if (POLYGLUE_SETTINGS_RETRIES.present) {
    printf("%d retries, %llu signature bytes\n", POLYGLUE_SETTINGS_RETRIES.value, (unsigned long long)POLYGLUE_SETTINGS_SIGNATURE.size);
}
```

### Interfaces

An interface is a table of operations. The [Contexts and providers](#contexts-and-providers) section shows a full sync interface. These rules decide the signature of each table entry.

| Result | Provider function receives | Caller passes |
| --- | --- | --- |
| None (`void`) | Only the arguments | Only the arguments |
| A scalar, enum, flags, date or time value, or a record or variant made only of those | A result pointer to fill | A pointer to a zeroed variable |
| Anything else, such as text, bytes, optionals, arrays, lists, results or interface references | A `submit` function and a `result_cookie` | A pointer to a zeroed variable of the owned type |

A provider calls `submit` at most once, on the same thread, before it returns. A second `submit` fails with `POLYGLUE_INVALID_DESCRIPTOR`.

### Async operations and cancellation

An `async` operation starts work and finishes it later. The caller gets an operation handle, and the provider gets a completion handle and an execution handle. The async snippets in this section are based on [examples/native-async/completion-c.c](../../examples/native-async/completion-c.c).

```idl
interface Store {
    async load(id: int32): string;
}
```

The provider completes the operation, either right away or later. Then it ends the execution and releases both handles.

```c
static polyglue_status POLYGLUE_CALL load(void *cookie, polyglue_token completion, polyglue_token execution, int32_t id) {
    (void)cookie;
    (void)id;
    const polyglue_bytes_view text = {(const uint8_t *)"loaded", 6};
    polyglue_demo_async_store_load_complete(completion, text);
    polyglue_async_execution_end(execution);
    polyglue_async_execution_release(execution);
    polyglue_async_completion_release(completion);
    return POLYGLUE_OK;
}
```

The caller starts the operation with the context and the provider, then takes the result. `_take` returns `POLYGLUE_NOT_READY` until the provider has completed.

```c
polyglue_token operation = {0};
polyglue_token text = {0};

if (polyglue_demo_call_store_load(context, store, 7, &operation) == POLYGLUE_OK) {
    if (polyglue_demo_async_store_load_take(operation, &text) == POLYGLUE_OK) {
        polyglue_value_read(text, POLYGLUE_VALUE_UTF8, print_text, NULL);
        polyglue_value_clear(&text);
    }

    polyglue_async_operation_release(operation);
}
```

To get a call instead of polling, use `_start_completion`. Your function runs once, on the thread that completes the operation. It owns the result and clears it.

```c
static void POLYGLUE_CALL loaded(void *user, polyglue_status status, polyglue_token *result) {
    (void)user;

    if (status == POLYGLUE_OK) {
        polyglue_value_read(*result, POLYGLUE_VALUE_UTF8, print_text, NULL);
        polyglue_value_clear(result);
    }
}

polyglue_demo_async_store_load_start_completion(context, store, 7, loaded, NULL);
```

A provider reports a failure with `polyglue_demo_async_store_load_fail(completion, status)`. PolyGlue never creates a thread for you. If the provider works in the background, your code owns that thread or queue. You can also register a wakeup with `polyglue_async_watch` instead of polling.

To cancel one operation, call `polyglue_async_cancel(operation)`. Its `_take` then returns `POLYGLUE_CANCELLED`. The provider sees the request through `polyglue_async_execution_cancelled(execution, &cancelled)`. Cancelling only stops delivery. The provider still decides when its work stops, and it still ends the execution.

To cancel many calls together, add a `CancellationToken` parameter. This snippet follows [examples/native-cancellation/downloads-c.c](../../examples/native-cancellation/downloads-c.c).

```idl
interface Store {
    async load(id: int32, cancel: CancellationToken): string;
}
```

```c
polyglue_token source = {0};
polyglue_token token = {0};
polyglue_token operation = {0};
polyglue_cancel_source_create(context, &source);
polyglue_cancel_source_token(source, &token);

polyglue_demo_call_store_load(context, store, 7, token, &operation);
polyglue_cancel_source_request(source);

polyglue_async_operation_release(operation);
polyglue_cancel_token_release(token);
polyglue_cancel_source_release(source);
```

A call that starts with an already cancelled token returns `POLYGLUE_CANCELLED` without entering the provider. Sync operations can take a token too, and the provider checks it with `polyglue_cancel_token_requested`. `polyglue_context_close` returns `POLYGLUE_DRAIN_PENDING` while async work is still running.

### Results

`Result<T, E>` returns either a success value or a business error. C uses `tag` 0 for success and `tag` 1 for failure.

```idl
enum LoadError { Missing = 1 }

interface Store {
    load(id: int32): Result<string, LoadError>;
}
```

The provider builds the result with the generated `_success` or `_failure` function.

```c
static polyglue_status POLYGLUE_CALL load(void *cookie, int32_t id, polyglue_submit_polyglue_demo_call_store_load submit, void *resultCookie) {
    (void)cookie;

    if (id != 1) {
        return submit(resultCookie, polyglue_demo_result_6_string_enum_load_error_failure(POLYGLUE_DEMO_ENUM_LOAD_ERROR_MISSING));
    }

    const polyglue_bytes_view text = {(const uint8_t *)"first", 5};
    return submit(resultCookie, polyglue_demo_result_6_string_enum_load_error_success(text));
}
```

```c
polyglue_owned_polyglue_demo_result_6_string_enum_load_error outcome = {0};

if (polyglue_demo_call_store_load(store, 2, &outcome) == POLYGLUE_OK) {
    if (outcome.tag == 0) {
        /* outcome.payload.success is an owned text ticket. */
    } else if (outcome.payload.failure == POLYGLUE_DEMO_ENUM_LOAD_ERROR_MISSING) {
        printf("missing\n");
    }
}

polyglue_owned_polyglue_demo_result_6_string_enum_load_error_clear(&outcome);
```

Check the call status first. A business error is a successful call with `tag` 1, while a failed call returns a status other than `POLYGLUE_OK`. Results also work in async operations, as [examples/native-result/result-c.c](../../examples/native-result/result-c.c) shows. A synchronous operation can take a `Result` as a parameter too, built with the same `_success` and `_failure` helpers, as [examples/native-result-parameters/outcomes-c.c](../../examples/native-result-parameters/outcomes-c.c) shows.

### Interface references

An operation can take or return another interface. C passes it as a provider handle.

```idl
interface Item {
    name(): string;
}

interface Store {
    find(id: int32): Item;
}
```

```c
polyglue_token item = {0};
polyglue_token text = {0};

if (polyglue_demo_call_store_find(store, 1, &item) == POLYGLUE_OK) {
    polyglue_demo_call_item_name(item, &text);
    polyglue_value_clear(&text);
}

polyglue_provider_clear(&item);
```

A returned handle belongs to you, so release it with `polyglue_provider_clear`. A handle you receive as a parameter is only borrowed for the call, so call `polyglue_provider_retain` to keep it longer. References also work in optionals, lists, `Result` and record fields. See [examples/native-reference-values/registry-c.c](../../examples/native-reference-values/registry-c.c).

### Inheritance

`interface Dog : Animal` puts the parent table inside the child table as `base`. One provider then answers calls for both interfaces.

```idl
interface Animal {
    name(): string;
}

interface Dog : Animal {
    bark(): string;
}
```

```c
static const polyglue_demo_interface_dog_table table = {
    {POLYGLUE_ABI_VERSION, sizeof(polyglue_demo_interface_dog_table)},
    {{POLYGLUE_ABI_VERSION, sizeof(polyglue_demo_interface_animal_table)}, dog_name},
    bark,
};
polyglue_token dog = {0};
polyglue_token text = {0};
polyglue_demo_interface_dog_bind(context, &table, NULL, destroy, &dog);

polyglue_demo_call_animal_name(dog, &text);
polyglue_value_clear(&text);
polyglue_demo_call_dog_bark(dog, &text);
polyglue_value_clear(&text);
```

`dog_name` and `bark` are your provider functions. Call an inherited operation with the call function of the interface that declares it. Calling `bark` on a provider that is only an `Animal` fails with `POLYGLUE_INCOMPATIBLE_CONTRACT`. See [examples/native-inheritance/zoo-c.c](../../examples/native-inheritance/zoo-c.c).

### Overloads

Operations can share a name when their parameter types differ. C adds the parameter types to each name.

```idl
interface Store {
    put(value: int32): void;
    put(value: string): void;
}
```

```c
const polyglue_bytes_view text = {(const uint8_t *)"seven", 5};
polyglue_demo_call_store_put_int32(store, 7);
polyglue_demo_call_store_put_string(store, text);
```

The table has the matching members `put_int32` and `put_string`. An overload without parameters ends in `_void`. See [examples/native-overloads/directory-c.c](../../examples/native-overloads/directory-c.c).

### Generics

Each concrete use of a generic record becomes its own struct. `specialize` adds a shorter typedef for the same struct.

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

```c
static polyglue_status POLYGLUE_CALL first(void *cookie, polyglue_submit_polyglue_demo_call_store_first submit, void *resultCookie) {
    static const int32_t numbers[] = {1, 2, 3};
    (void)cookie;
    const polyglue_demo_value_number_page page = {{numbers, 3}, polyglue_demo_optional_string_none()};
    return submit(resultCookie, page);
}

polyglue_owned_polyglue_demo_value_page_int32 page = {0};
polyglue_demo_call_store_first(store, &page);
polyglue_owned_polyglue_demo_value_page_int32_clear(&page);
```

`polyglue_demo_value_number_page` is a typedef of `polyglue_demo_value_page_int32`. See [examples/native-generics/pages-c.c](../../examples/native-generics/pages-c.c).

### Callbacks

A `callback` is a single function that a caller passes to an operation. In C, you bind a one-entry table, like a small provider.

```idl
callback Progress(done: int32): void;

interface Store {
    download(progress: Progress): void;
}
```

The caller binds the callback, passes its handle and releases it after the call.

```c
static polyglue_status POLYGLUE_CALL on_progress(void *cookie, int32_t done) {
    (void)cookie;
    printf("%d%%\n", done);
    return POLYGLUE_OK;
}

static const polyglue_demo_callback_progress_table table = {{POLYGLUE_ABI_VERSION, sizeof(polyglue_demo_callback_progress_table)}, on_progress};
polyglue_token progress = {0};

if (polyglue_demo_callback_progress_bind(context, &table, NULL, destroy, &progress) == POLYGLUE_OK) {
    polyglue_demo_call_store_download(store, progress);
    polyglue_provider_release(progress);
}
```

The provider invokes the callback through the generated call function.

```c
static polyglue_status POLYGLUE_CALL download(void *cookie, polyglue_token progress) {
    (void)cookie;

    for (int32_t done = 0; done <= 100; done += 50) {
        const polyglue_status status = polyglue_demo_call_progress_invoke(progress, done);

        if (status != POLYGLUE_OK) {
            return status;
        }
    }

    return POLYGLUE_OK;
}
```

By default the callback is valid only during the call, and a later invocation fails with `POLYGLUE_STALE_HANDLE`. Mark the parameter `@ownership("retained")` to let the provider keep it, or `@ownership("one-shot")` to allow exactly one invocation.

### Streams

An operation can return `Stream<T>`, a sequence of items that arrive over time. The provider creates the stream, returns the source and keeps the producer.

```idl
interface Store {
    watch(): Stream<int32>;
}
```

```c
static polyglue_token producer = {{0, 0}, 0, 0};

static polyglue_status POLYGLUE_CALL watch(void *cookie, polyglue_submit_polyglue_demo_call_store_watch submit, void *resultCookie) {
    const polyglue_token *context = cookie;
    polyglue_token source = {0};
    const polyglue_status status = polyglue_stream_create(*context, POLYGLUE_STREAM_DEFAULT_CAPACITY, &producer, &source);

    if (status != POLYGLUE_OK) {
        return status;
    }

    return submit(resultCookie, source);
}
```

The consumer subscribes and asks for a number of items. The producer offers items and ends the stream.

```c
polyglue_token source = {0};
polyglue_token subscription = {0};
polyglue_demo_call_store_watch(store, &source);
polyglue_stream_subscribe(source, &subscription);
polyglue_stream_request(subscription, 2);

polyglue_demo_stream_int32_offer(producer, 1);
polyglue_demo_stream_int32_offer(producer, 2);
polyglue_stream_end(producer, POLYGLUE_OK);
polyglue_stream_release(producer);

polyglue_demo_stream_int32_event event;

while (polyglue_demo_stream_int32_take(subscription, &event) == POLYGLUE_OK) {
    if (event.kind == POLYGLUE_STREAM_END) {
        printf("end: %s\n", polyglue_status_name(event.status));
        break;
    }

    printf("item %d\n", event.value);
    polyglue_demo_stream_int32_event_clear(&event);
}

polyglue_stream_clear(&subscription);
polyglue_stream_clear(&source);
```

`_offer` returns `POLYGLUE_NOT_READY` when the consumer has not asked for more items or the queue is full, and the producer then keeps the item. `_take` returns `POLYGLUE_NOT_READY` when nothing has arrived yet. Register a wakeup with `polyglue_stream_watch` instead of polling. Async operations can return streams too, as [examples/native-async-streams/ticker-c.c](../../examples/native-async-streams/ticker-c.c) shows.

### Buffers

`DataView` and `MutableDataView` lend your memory to the provider for one sync call, without a copy. `DataRef` is a shared buffer that many owners can hold.

```idl
interface Store {
    checksum(data: DataView): uint32;
    fill(target: MutableDataView): void;
}
```

```c
uint8_t buffer[4] = {1, 2, 3, 4};
uint32_t sum = 0;
const polyglue_bytes_view input = {buffer, sizeof(buffer)};
const polyglue_mutable_bytes_view output = {buffer, sizeof(buffer)};
polyglue_demo_call_store_checksum(store, input, &sum);
polyglue_demo_call_store_fill(store, output);
```

The provider must not keep a view after it returns. Views are allowed only as parameters of sync operations.

```idl
interface Store {
    load(): DataRef;
}
```

```c
const uint8_t bytes[] = {1, 2, 3};
const polyglue_bytes_view view = {bytes, sizeof(bytes)};
polyglue_token stored = {0};
polyglue_data_copy(context, view, &stored);

polyglue_token data = {0};
uint64_t size = 0;

if (polyglue_demo_call_store_load(store, &data) == POLYGLUE_OK) {
    polyglue_data_size(data, &size);
}

polyglue_data_clear(&data);
polyglue_data_clear(&stored);
```

Here the provider returns `stored` with `submit(result_cookie, stored)`. Passing a `DataRef` never copies the bytes. Read or change the contents with `polyglue_data_read` and `polyglue_data_write`, which give your function a view for the duration of the call. Each owner releases its own handle with `polyglue_data_clear`. `polyglue/data.h` also has `polyglue_data_allocate`, `polyglue_data_adopt` and `polyglue_data_slice`. See [examples/native-data-values/archive-c.c](../../examples/native-data-values/archive-c.c).

### Names

`@c.name("...")` replaces the derived part of a C name. The prefix and the kind part such as `_value_` stay. This example uses the `names` module from [examples/native-names](../../examples/native-names/accounts-c.c).

```idl
@c.name("account")
record UserRecord {
    @c.name("accountId") id: uint64;
    name: string;
}

interface Store {
    @c.name("fetch") find(id: uint64): UserRecord;
}

@c.name("limit")
const MaxItems: int32 = 4;
```

```c
polyglue_owned_polyglue_names_value_account account = {0};

if (polyglue_names_call_store_fetch(store, 9, &account) == POLYGLUE_OK) {
    printf("%llu\n", (unsigned long long)account.accountId);
}

polyglue_owned_polyglue_names_value_account_clear(&account);
```

The constant becomes `POLYGLUE_NAMES_LIMIT`. Every PolyGlue target uses the C header, so `@c.name` changes the C symbol for all of them. The C target ignores `@cpp.name` and other language annotations.

## Error details

Every generated operation takes a last `polyglue_error_details **details` output. Pass `NULL` when you only need the status. When the call fails, it fills the output with the failing operation, the phase and a safe UTF-8 message of at most 4096 bytes, and you release it with `polyglue_error_details_destroy`. A successful call leaves it empty.

```c
polyglue_error_details *details = NULL;

if (polyglue_calculator_call_calculator_sum(owner, invalid, &answer, &details) != POLYGLUE_OK) {
    const polyglue_bytes_view message = polyglue_error_details_message(details);
    fprintf(stderr, "%.*s\n", (int)message.size, (const char *)message.data);
    polyglue_error_details_destroy(details);
}
```

A C provider receives the same output as its last argument and explains its failure with `polyglue_error_details_publish`. Publishing never changes the status: it keeps details that a nested call already published, and an allocation failure leaves the output empty.

```c
polyglue_error_details_publish(details, POLYGLUE_PROVIDER_FAILED, polyglue_error_text("calculator.Calculator.sum"), polyglue_error_text("provider"), polyglue_error_text("Negative operands are rejected"));
return POLYGLUE_PROVIDER_FAILED;
```

## Weak references

A `WeakRef<T>` parameter, result or record field is a `polyglue_token` weak ticket. It never keeps the implementation alive.

```c
polyglue_token weak = {0};
polyglue_token owner = {0};
uint32_t present = 0;

polyglue_provider_weaken(listener, &weak);
polyglue_weak_upgrade(weak, &owner, &present);
```

`polyglue_weak_upgrade` sets `present` to 1 and returns a new owner while some owner still holds the implementation, and sets it to 0 after the last owner has gone. Release the owner with `polyglue_provider_release`, copy a weak ticket with `polyglue_weak_retain` and release it with `polyglue_weak_release`. A token of another kind fails with `POLYGLUE_WRONG_HANDLE_KIND` and a token from another process with `POLYGLUE_INVALID_ORIGIN`, never as absence.

## Not available yet

These IDL features are not generated for C. The generator stops with a diagnostic and writes nothing.

- `static` operations fail with `NATIVE_UNSUPPORTED`.
- `WeakRef<T>` in lists, sets, maps, results, streams and async operations fails with `NATIVE_UNSUPPORTED`.
- `private` records, enums, flags, variants, interfaces and callbacks fail with `NATIVE_UNSUPPORTED`. A `private const` is accepted, for example as a field default, but C gets no constant for it.

Some combinations of available features are also rejected with `NATIVE_UNSUPPORTED`. For example, an async operation accepts an interface reference only as a direct parameter or result, not inside a record. The diagnostic names the file, the line and the reason.

## Next steps

- [IDL feature guide](../idl-feature-guide.md) explains every IDL construct.
- [Cross-layer calls](../cross-layer-calls.md) shows how C code calls code in other languages and how other languages call C.
- [Configuration](../configuration.md) lists every `module.yaml` setting and CLI option.
- [Getting started](../getting-started.md) walks through a first project from start to finish.
