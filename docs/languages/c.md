# ⚙️ PolyGlue for C

PolyGlue reads your IDL files and writes C11 headers, one for each declaration, such as `calculator/calculator.h`. A small runtime library comes with them in a `support` folder. The headers give you plain C structs for your records, a table of function pointers for each interface, and one function for each operation. You implement an interface by filling a table with your own functions. You call an interface by passing a reference to the generated function. Any other language that PolyGlue supports can implement or call the same interface in the same process.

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

Copy the support library once, and generate the code. [Getting Started](../getting-started.md#-step-1-install-polyglue) shows how to install the command.

💻 **Shell · Write the Support and the Code**

```bash
polyglue support --config calculator/module.yaml
polyglue generate --config calculator/module.yaml
```

📁 **Files · The Generated Code and the Support**

```text
calculator/
  calculator.idl
  module.yaml
  polyglue-manifest.json    The list of generated files
  generated/
    c/calculator/           The C API, one header for each type
      answer.h
      calculator.h
      operands.h
    c/internal/  cpp/  bridge/    Internal code that connects the API to the runtime
    support/                The PolyGlue support, one copy for the app
      c/  core/  cpp/  cmake/
```

Your code includes only the headers of `c/calculator`. The other files compile with your app, and you never open them.

Each record, variant, enum, interface and callback has its own header. Its name is the IDL name in lowercase with hyphens, and its folder is the module name, so a module `app.shop` has the folder `app/shop/`. All constants of a module are in `constants.h`. Each header includes what it needs, so you include only the declarations you use.

⚙️ **C · Include One Record**

```c
#include <calculator/operands.h>
```

Put `generated/c` on the include path, never the `calculator` folder inside it. A record named `Time` creates `calculator/time.h`, which would hide the `time.h` of the system from your code.

Generated names start with the module name, such as `calculator_operands` and `calculator_sum`. Names that start with `polyglue_` belong to the PolyGlue support library. Set `targets.c.prefix` in `module.yaml` to use another prefix. See [Configuration](../configuration.md) for every setting.

The runtime is written in C++20, so your project needs a C++20 compiler even when all your own code is C. This CMake file sits above the `calculator` folder. It is based on [examples/native/CMakeLists.txt](../../examples/native/CMakeLists.txt), which CI builds and runs.

🛠️ **CMake · Add the Generated Code to Your CMake Project**

```cmake
cmake_minimum_required(VERSION 3.25)
project(MyApp LANGUAGES C CXX)

include(calculator/generated/support/cmake/polyglue.cmake)

add_executable(app main.c)
set_target_properties(app PROPERTIES C_STANDARD 11 C_STANDARD_REQUIRED ON C_EXTENSIONS OFF)
polyglue_add_module(app calculator/generated LANGUAGES c)
```

`polyglue_add_module` compiles the internal code, puts the headers on the include path and links the runtime. Call it once for each module of your app. When C++ implements some of your interfaces, write `LANGUAGES c cpp`.

💻 **Shell · Build the App With CMake**

```bash
cmake -S . -B build
cmake --build build
```

The runtime builds as a static library inside your program. [CMake](../build-integration.md#-cmake) explains how several native libraries of one app share it, and lists what another build system compiles.

## 💾 Implement and Call an Interface

You implement an interface with one C function for each operation. Put the functions in the generated table and pass it to the `_implement` function. You get a reference to your object, and any language can call it.

A reference is a `polyglue_token`, a small value that stands for an object of any language. Its generated name says which interface it belongs to, such as `calculator_ref`. Start each one empty with `POLYGLUE_TOKEN_INIT`, let a call fill it in, and release it when you are done, because C has no collector to do it for you. A call refuses an output that is not empty, so empty a variable before you use it again. `polyglue_provider_clear(&calculator)` releases the reference and empties it.

Every function returns a `polyglue_status`, because C has no exceptions. `POLYGLUE_OK` means success. Any other value names what failed, and `polyglue_status_name` turns it into a readable name. The last parameter receives the reason for a failure, as [Error Details](#-error-details) explains. Pass `NULL` when the status is enough.

This complete program implements the calculator above in C and calls it from C. It is a short version of [examples/native/calculator-fixture.c](../../examples/native/calculator-fixture.c) and [examples/native/calculator-c.c](../../examples/native/calculator-c.c).

⚙️ **C · Implement the Calculator and Call It**

```c
#include <calculator/answer.h>
#include <calculator/calculator.h>
#include <calculator/operands.h>
#include <stdio.h>

static polyglue_status sum(void *cookie, calculator_operands input, polyglue_reply *reply, polyglue_error_details **details) {
    if (input.leftValue < 0) {
        return polyglue_fail(POLYGLUE_PROVIDER_FAILED, polyglue_text("Negative operands are rejected"), details);
    }

    const calculator_answer answer = {
        .value = (int64_t)input.leftValue + input.rightValue,
        .nonnegativeRight = input.rightValue >= 0,
    };
    return polyglue_submit(reply, &answer, sizeof(answer), details);
}

static polyglue_status reset(void *cookie, polyglue_error_details **details) {
    return POLYGLUE_OK;
}

static const calculator_table table = {.sum = sum, .reset = reset};

int main(void) {
    calculator_ref calculator = POLYGLUE_TOKEN_INIT;

    if (calculator_implement(&table, NULL, NULL, NULL, &calculator, NULL) != POLYGLUE_OK) {
        return 1;
    }

    const calculator_operands input = {40, 2};
    calculator_answer answer;
    const polyglue_status status = calculator_sum(calculator, input, &answer, NULL);

    if (status == POLYGLUE_OK) {
        printf("%lld\n", (long long)answer.value);
    } else {
        printf("failed: %s\n", polyglue_status_name(status));
    }

    polyglue_provider_release(calculator, NULL);
    return status == POLYGLUE_OK ? 0 : 1;
}
```

The same pattern applies to every interface.

| Generated name | Use |
| --- | --- |
| `<module>_<interface>_table` | The table you fill with your functions. Keep it for the life of the program, so make it `static const`. |
| `<module>_<interface>_implement` | Makes an object from your table and gives you a reference to it. |
| `<module>_<interface>_ref` | The type of a reference to the interface. |
| `<module>_<interface>_<operation>` | Calls one operation through a reference. |

An interface with the name of its module says it once, so `Calculator` of the module `calculator` has `calculator_sum`.

`_implement` takes these parameters after the table:

| Parameter | Use |
| --- | --- |
| `cookie` | Your own pointer, which each function of the table receives. Use it for the state of the object. |
| `destroy` | Runs with the cookie after the last reference to the object is released, for example `free`. `NULL` when there is nothing to free. |
| `scope` | `NULL` for your app. |

Follow these rules in your functions and calls:

- **Return a value.** Call `polyglue_submit` once with a pointer to the value and its size. It copies everything the value points to, so your memory can be on the stack.
- **Fail.** Return `polyglue_fail` with a status and a message. The caller in any language receives both.
- **Read a result.** A result that holds text, a list or other memory comes with an `owner`. Read the result as long as you like, and then release its memory once with `polyglue_value_clear(&owner)`. A number has no owner. A reference is its own owner.
- **Keep an argument.** What an argument points to is yours only during the call. Copy the bytes you keep, and retain a reference with `polyglue_provider_retain`.
- **After a failure.** A failed call writes no result and no owner.

## 🗂️ Share Services with Service Slots

You can pass references around directly. When one part of a program provides a service and another part needs to find it, use the service slots from `polyglue/service.h`.

Every interface has one service slot for the whole process. Any language can set an implementation in it, and the last one set wins. `polyglue_service` names the slot with the module and the interface, so a service set from Swift, Kotlin or C++ is found from C.

Make your object, set it, and release your reference. The slot keeps its own.

⚙️ **C · Put the Calculator in Its Service Slot**

```c
#include <polyglue/service.h>

const polyglue_service_key key = polyglue_service("calculator.Calculator");
calculator_ref service = POLYGLUE_TOKEN_INIT;

calculator_implement(&table, NULL, NULL, NULL, &service, NULL);
polyglue_service_set(key, service, NULL);
polyglue_provider_release(service, NULL);
```

`polyglue_service_get` returns a reference that reaches the current implementation on every call. You can get it before anything is set. A call fails with `POLYGLUE_MISSING_SERVICE` while the slot is empty. Release the reference with `polyglue_provider_release` when you are done.

⚙️ **C · Get the Calculator From Its Slot and Call It**

```c
calculator_ref calculator = POLYGLUE_TOKEN_INIT;
const calculator_operands input = {40, 2};
calculator_answer answer;

polyglue_service_get(key, &calculator, NULL);
calculator_sum(calculator, input, &answer, NULL);
polyglue_provider_release(calculator, NULL);
```

| Function | Behavior |
| --- | --- |
| `polyglue_service_set` | Puts the implementation in the slot. The previous one is released after its running calls finish. |
| `polyglue_service_clear` | Empties the slot. It never brings back an earlier implementation. |
| `polyglue_service_contains` | Writes 1 when the slot holds an implementation right now. |

The full example is [examples/native-registry/registry-c.c](../../examples/native-registry/registry-c.c), and [tests/native/service-slots.c](../../tests/native/service-slots.c) covers every case. [Call code across languages](../cross-layer-calls.md#-service-slots) implements a logger in C.

### 🚪 Close the Attachment

C and C++ share one attachment in the process runtime. Most programs keep it until the process ends. A plugin that unloads earlier closes it, so nothing calls into code that is gone.

A reference works after the close unless the attachment holds it. Hold each one you keep, such as an object, a service, a callback, a weak reference or a stream. A reference has one holder, so holding it from another attachment fails with `POLYGLUE_INVALID_ORIGIN`. A stream you have not subscribed to is the exception: it moves to the attachment that holds it last.

An async operation has no holder. Release every operation you started before you close, because one that still runs calls its `notify` when it completes.

⚙️ **C · Hold the Calculator You Keep**

```c
polyglue_token attachment = POLYGLUE_TOKEN_INIT;
calculator_ref kept = POLYGLUE_TOKEN_INIT;

polyglue_runtime_attachment(&attachment, NULL);
polyglue_service_get(key, &kept, NULL);
polyglue_attachment_hold(attachment, kept, NULL);
```

⚙️ **C · Close the Attachment**

```c
polyglue_runtime_attachment_close(5000, NULL);
polyglue_provider_release(kept, NULL);
```

The close clears the services C and C++ set and waits until the other languages release their objects. The number is the longest wait in milliseconds, and `POLYGLUE_DRAIN_PENDING` means one object is still held. A call through a held reference then fails with `POLYGLUE_CLOSED_ATTACHMENT`, and only its release still works. The next `polyglue_runtime_attachment` opens a new attachment. [Detach a Language](../threading.md#-detach-a-language) shows every language.

## 🔢 Types

The table uses the default prefix, the module name. `<name>` is the IDL name in snake case.

| IDL type | C type |
| --- | --- |
| `bool` | `uint8_t`, only `0` or `1` |
| `int8`, `int16`, `int32`, `int64` | `int8_t`, `int16_t`, `int32_t`, `int64_t` |
| `uint8`, `uint16`, `uint32`, `uint64` | `uint8_t`, `uint16_t`, `uint32_t`, `uint64_t` |
| `float32`, `float64` | `float`, `double` |
| `string` | `polyglue_bytes_view`, always UTF-8. `polyglue_text("hello")` makes one. |
| `bytes` | `polyglue_bytes_view` |
| `date` | `polyglue_date`, days since 1970-01-01 |
| `time` | `polyglue_time`, microseconds since midnight |
| `timestamp` | `polyglue_timestamp`, UTC microseconds since 1970-01-01T00:00:00Z |
| `duration` | `polyglue_duration`, nanoseconds |
| `uuid` | `polyglue_uuid`, 16 bytes in network order |
| `enum` | `<module>_<name>`, an `int32_t`. Its values are `<MODULE>_<NAME>_<VALUE>` |
| `flags` | `<module>_<name>`, a `uint32_t` |
| `record` | `<module>_<name>`, a struct |
| `variant` | `<module>_<name>`, a struct with a `tag` and a pointer to the `value` of the case |
| `optional<T>` | A pointer to `T`, and `NULL` when the value is missing |
| `array<T>`, `list<T>`, `set<T>` | `polyglue_list`, with `items` and `count`. An array or a list of `uint8` is a `polyglue_bytes_view` |
| `map<K, V>` | `polyglue_map`, with `keys`, `values` and `count` |
| `Result<T, E>` | `polyglue_result`, with `failed` and a pointer to the `value` or to the error |
| interface, `callback` | `<module>_<name>_ref`, a `polyglue_token` |
| `Stream<T>`, `DataRef`, `WeakRef<T>` | `polyglue_token` |
| `DataView`, `MutableDataView` | `polyglue_bytes_view`, `polyglue_mutable_bytes_view` |

C has no generic types, so `items`, `keys`, `values` and `value` are `const void *`. The comment above a function or beside a field names the type they point to, such as `/* result: list of shop_item */`. Cast the pointer to that type.

## ✨ Features

The examples below use a module named `demo`, unless they say otherwise. The variable `store` is a reference to an object with the interface in the IDL.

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
const demo_settings input = {3, polyglue_text("main")};
demo_settings output;
polyglue_token owner = POLYGLUE_TOKEN_INIT;

if (demo_store_echo(store, input, &output, &owner, NULL) == POLYGLUE_OK) {
    printf("%.*s: %d\n", (int)output.name.size, (const char *)output.name.data, output.retries);
}

polyglue_value_clear(&owner);
```

The name inside `output` belongs to `owner`, so copy it when you need it later. C has no default values, so you always set every field yourself. A record of numbers alone, like `Answer` in the calculator, comes without an owner.

### 🔤 Text and Bytes

`string` is UTF-8 text and `bytes` is binary data. Both may contain zero bytes, because the length is explicit.

📄 **IDL · Describe a Store That Echoes Text and Bytes**

```idl
interface Store {
    echo(text: string): string;
    copy(data: bytes): bytes;
}
```

⚙️ **C · Implement Echo by Returning the Same Text**

```c
static polyglue_status echo(void *cookie, polyglue_bytes_view text, polyglue_reply *reply, polyglue_error_details **details) {
    return polyglue_submit(reply, &text, sizeof(text), details);
}
```

⚙️ **C · Print the Text That Comes Back**

```c
polyglue_bytes_view echoed;
polyglue_token owner = POLYGLUE_TOKEN_INIT;

if (demo_store_echo(store, polyglue_text("hello"), &echoed, &owner, NULL) == POLYGLUE_OK) {
    printf("%.*s\n", (int)echoed.size, (const char *)echoed.data);
}

polyglue_value_clear(&owner);
```

Your input view only needs to stay valid until the call returns. Invalid UTF-8 is rejected with `POLYGLUE_INVALID_ARGUMENT`, and a single value is limited to 64 MiB. The text you receive has no zero at its end, so always use its `size`.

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

An unknown value fails with `POLYGLUE_INVALID_ARGUMENT` when you pass it, and with `POLYGLUE_INVALID_DESCRIPTOR` when an implementation returns it.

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

`optional<T>` is a pointer, and `NULL` means that the value is missing.

📄 **IDL · Describe a Store That May Find a Number**

```idl
interface Store {
    find(key: optional<string>): optional<int32>;
}
```

⚙️ **C · Look Up a Number That May Be Missing**

```c
const polyglue_bytes_view key = polyglue_text("apple");
const int32_t *found = NULL;
polyglue_token owner = POLYGLUE_TOKEN_INIT;

if (demo_store_find(store, &key, &found, &owner, NULL) == POLYGLUE_OK && found != NULL) {
    printf("found %d\n", *found);
}

polyglue_value_clear(&owner);
```

The implementation submits the pointer.

⚙️ **C · Return Two for an Apple and Nothing Otherwise**

```c
static polyglue_status find(void *cookie, const polyglue_bytes_view *key, polyglue_reply *reply, polyglue_error_details **details) {
    static const int32_t apples = 2;
    const bool known = key != NULL && key->size == 5 && memcmp(key->data, "apple", 5) == 0;
    const int32_t *answer = known ? &apples : NULL;
    return polyglue_submit(reply, &answer, sizeof(answer), details);
}
```

See [examples/native-optional/optional-c.c](../../examples/native-optional/optional-c.c) for optional records and fields.

### 📋 Arrays

`array<T>` is a sequence of numbers or booleans. It is a `polyglue_list`, a pointer to the items and their count, and an array of `uint8` is a `polyglue_bytes_view`.

📄 **IDL · Describe a Store That Sums Numbers**

```idl
interface Store {
    sum(values: array<int32>): array<int32>;
}
```

⚙️ **C · Print the Numbers That Come Back**

```c
const int32_t numbers[] = {1, 2, 3};
polyglue_list doubled;
polyglue_token owner = POLYGLUE_TOKEN_INIT;

if (demo_store_sum(store, (polyglue_list){numbers, 3}, &doubled, &owner, NULL) == POLYGLUE_OK) {
    const int32_t *items = doubled.items;

    for (uint64_t index = 0; index < doubled.count; ++index) {
        printf("%d\n", items[index]);
    }
}

polyglue_value_clear(&owner);
```

### 📋 Lists

`list<T>` holds values of any type, also other lists. Its items are the same C type that a parameter of that type has.

📄 **IDL · Describe a Store That Echoes a List of Names**

```idl
interface Store {
    echo(values: list<string>): list<string>;
}
```

⚙️ **C · Print Each Name in a Returned List**

```c
const polyglue_bytes_view names[] = {polyglue_text("ana"), polyglue_text("bob")};
polyglue_list echoed;
polyglue_token owner = POLYGLUE_TOKEN_INIT;

if (demo_store_echo(store, (polyglue_list){names, 2}, &echoed, &owner, NULL) == POLYGLUE_OK) {
    const polyglue_bytes_view *items = echoed.items;

    for (uint64_t index = 0; index < echoed.count; ++index) {
        printf("%.*s\n", (int)items[index].size, (const char *)items[index].data);
    }
}

polyglue_value_clear(&owner);
```

A list of records works the same way.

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
polyglue_list echoed;
polyglue_token owner = POLYGLUE_TOKEN_INIT;

if (demo_store_echo(store, (polyglue_list){items, 2}, &echoed, &owner, NULL) == POLYGLUE_OK) {
    const demo_item *received = echoed.items;

    for (uint64_t index = 0; index < echoed.count; ++index) {
        printf("%d\n", received[index].id);
    }
}

polyglue_value_clear(&owner);
```

A record or a variant can list itself, directly or through others. One owner holds the memory of the whole tree. This example comes from [examples/native-recursive-records](../../examples/native-recursive-records/garden-c.c).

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
const demo_branch leaves[] = {{polyglue_text("a"), {NULL, 0}}, {polyglue_text("b"), {NULL, 0}}};
const demo_branch root = {polyglue_text("r"), {leaves, 2}};
demo_branch copy;
polyglue_token owner = POLYGLUE_TOKEN_INIT;

if (demo_garden_graft(garden, root, &copy, &owner, NULL) == POLYGLUE_OK) {
    printf("%llu children\n", (unsigned long long)copy.children.count);
}

polyglue_value_clear(&owner);
```

A record must reach itself through a list. Holding itself through an optional or a map value is rejected.

### 🗺️ Sets and Maps

A set is a `polyglue_list` of its keys. A map has an array of `keys` and an array of `values`, where each key and its value have the same index. Keys can be `bool`, integers, `string`, `uuid` or enums.

📄 **IDL · Describe a Store That Counts Tags**

```idl
interface Store {
    tags(values: set<string>): map<string, int32>;
}
```

⚙️ **C · Send a Set of Colors and Read the Counts**

```c
const polyglue_bytes_view colors[] = {polyglue_text("red"), polyglue_text("blue")};
polyglue_map counts;
polyglue_token owner = POLYGLUE_TOKEN_INIT;

if (demo_store_tags(store, (polyglue_list){colors, 2}, &counts, &owner, NULL) == POLYGLUE_OK) {
    const polyglue_bytes_view *keys = counts.keys;
    const int32_t *values = counts.values;

    for (uint64_t index = 0; index < counts.count; ++index) {
        printf("%.*s: %d\n", (int)keys[index].size, (const char *)keys[index].data, values[index]);
    }
}

polyglue_value_clear(&owner);
```

A duplicate key fails with `POLYGLUE_INVALID_ARGUMENT`, and PolyGlue never keeps the last one silently. Do not rely on the order of the entries.

### 🔀 Variants

A variant holds exactly one of its cases. C uses a `tag`, with one constant per case, and a pointer to the value of that case. The comment beside each constant names the type of the value.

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
const double radius = 2.5;
const demo_shape circle = {DEMO_SHAPE_CIRCLE, &radius};
demo_shape echoed;
polyglue_token owner = POLYGLUE_TOKEN_INIT;

if (demo_store_echo(store, circle, &echoed, &owner, NULL) == POLYGLUE_OK) {
    switch (echoed.tag) {
        case DEMO_SHAPE_CIRCLE:
            printf("circle %f\n", *(const double *)echoed.value);
            break;
        case DEMO_SHAPE_SQUARE:
            printf("square %f\n", *(const double *)echoed.value);
            break;
        case DEMO_SHAPE_EMPTY:
            printf("empty\n");
            break;
    }
}

polyglue_value_clear(&owner);
```

An unknown tag fails with `POLYGLUE_INVALID_ARGUMENT`. A case without a value, such as `Empty`, has the pointer `NULL`.

### 📅 Date and Time

`date`, `time`, `timestamp` and `duration` are 64-bit integers with a fixed meaning. No conversion uses the local time zone.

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

const int32_t *primes = QUOTAS_PRIMES.items;

for (uint64_t index = 0; index < QUOTAS_PRIMES.count; ++index) {
    printf("%d\n", primes[index]);
}
```

Numbers, booleans, enums and flags are macros, so they work in array sizes and `switch` labels. Text is a `polyglue_bytes_view`, and a list or an array is a `polyglue_list` over read-only data. A list or an array of `uint8` is a `polyglue_bytes_view`.

A `bytes` constant is written as a list of numbers from 0 to 255 and becomes a `polyglue_bytes_view`. An optional constant is a pointer, and `NULL` when it is missing. This example comes from [examples/native-value-constants](../../examples/native-value-constants/settings-c.c).

📄 **IDL · Describe a Signature, Retries and a Missing Value**

```idl
const Signature: bytes = [80, 0, 255];
const Retries: optional<int32> = 3;
const Silence: optional<string> = null;
```

⚙️ **C · Read the Retries and the Signature Size**

```c
if (SETTINGS_RETRIES != NULL) {
    printf("%d retries, %llu signature bytes\n", *SETTINGS_RETRIES, (unsigned long long)SETTINGS_SIGNATURE.size);
}
```

#### 📇 Constants of an Interface

Constants of an interface are macros and byte views with the name of the interface, such as `SHOP_BANNER_KIND_LARGE`. The [IDL feature guide](../idl-feature-guide.md#-constants-of-an-interface) shows the IDL and every language.

### ⏳ Async Operations and Cancellation

An `async` operation starts work and finishes it later. The caller gets an operation, a `polyglue_token` that stands for the call, and the implementation gets a `polyglue_completion`, which it answers from any thread. This section is based on [examples/native-async/messages-c.c](../../examples/native-async/messages-c.c).

📄 **IDL · Describe a Store That Loads Text Later**

```idl
interface Store {
    async load(id: int32): string;
}
```

The implementation completes the call, at once or later, and then ends it. What the arguments point to stays valid until that end.

⚙️ **C · Finish Loading by Completing the Operation**

```c
static polyglue_status load(void *cookie, int32_t id, polyglue_completion completion, polyglue_error_details **details) {
    const polyglue_bytes_view text = polyglue_text("loaded");
    polyglue_async_complete(completion, &text, sizeof(text), NULL);
    return polyglue_async_end(completion, NULL);
}
```

The caller starts the operation and takes its result. `polyglue_async_take` returns `POLYGLUE_NOT_READY` until the implementation has completed the call.

⚙️ **C · Start Loading and Take the Text**

```c
polyglue_token operation = POLYGLUE_TOKEN_INIT;

if (demo_store_load(store, 7, &operation, NULL) == POLYGLUE_OK) {
    polyglue_bytes_view text;
    polyglue_token owner = POLYGLUE_TOKEN_INIT;

    if (polyglue_async_take(operation, &text, sizeof(text), &owner, NULL) == POLYGLUE_OK) {
        printf("%.*s\n", (int)text.size, (const char *)text.data);
        polyglue_value_clear(&owner);
    }

    polyglue_async_operation_release(operation, NULL);
}
```

The comment above the operation in the header names the type of the result, and an operation without a result takes `NULL, 0, NULL`. The owner is `NULL` for a result without memory of its own, such as a number or a reference.

To get a call instead of asking again, use `polyglue_async_watch`. Its `polyglue_notification` holds your data, a function that runs once when the result is there, on the thread that completed the call, and a function that frees the data after that.

⚙️ **C · Get the Text in a Function When Loading Ends**

```c
#include <polyglue/error-details.h>

static void loaded(void *data) {
    const polyglue_token operation = *(const polyglue_token *)data;
    polyglue_bytes_view text;
    polyglue_token owner = POLYGLUE_TOKEN_INIT;
    polyglue_error_details *details = NULL;

    if (polyglue_async_take(operation, &text, sizeof(text), &owner, &details) == POLYGLUE_OK) {
        printf("%.*s\n", (int)text.size, (const char *)text.data);
        polyglue_value_clear(&owner);
    } else {
        const polyglue_bytes_view message = polyglue_error_details_message(details);
        printf("Loading failed: %.*s\n", (int)message.size, (const char *)message.data);
        polyglue_error_details_destroy(details);
    }

    polyglue_async_operation_release(operation, NULL);
}

polyglue_token *loading = calloc(1, sizeof(*loading));
polyglue_notification wake = {loading, loaded, free};

if (demo_store_load(store, 7, loading, NULL) == POLYGLUE_OK) {
    polyglue_async_watch(*loading, &wake, NULL);
}
```

An implementation reports a failure with `polyglue_async_fail(completion, status, polyglue_text("Why"), NULL)`, also followed by `polyglue_async_end`. When it cannot even start, it returns a failure from the function instead, and then it does not end the completion. PolyGlue never creates a thread for you. If the implementation works in the background, your code owns that thread or queue.

To cancel a call, use `polyglue_async_cancel(operation, NULL)`. The caller then gets `POLYGLUE_CANCELLED`. The implementation asks with `polyglue_async_cancelled(completion, &cancelled, NULL)`, or registers a function with `polyglue_async_on_cancel(completion, &notification, NULL)`, which runs when the caller cancels. Cancelling only ends the wait of the caller. The implementation still decides when its work stops, and it still ends the completion.

⚙️ **C · Cancel a Load in Progress**

```c
polyglue_token operation = POLYGLUE_TOKEN_INIT;
demo_store_load(store, 7, &operation, NULL);
polyglue_async_cancel(operation, NULL);
polyglue_async_operation_release(operation, NULL);
```

### ⏳ Interfaces Inside Async Values

An async operation also takes and returns interfaces and `DataRef` values inside a list, a record, an optional, a map, a `Result` or a variant. The start retains every reference the value names, so you can release yours right after it returns. The implementation can use them until it ends the completion. The result holds its own references, and its owner releases them. This code is based on [examples/native-async-references/agents-c.c](../../examples/native-async-references/agents-c.c).

📄 **IDL · Describe a Crew That Gathers Agents**

```idl
interface Crew {
    async gather(agents: list<Agent>): list<Agent>;
}
```

⚙️ **C · Gather an Agent and Release It at Once**

```c
polyglue_token operation = POLYGLUE_TOKEN_INIT;
demo_crew_gather(crew, (polyglue_list){&scout, 1}, &operation, NULL);
polyglue_provider_release(scout, NULL); /* The operation keeps the agent alive. */
```

⚙️ **C · Take the Gathered Agents and Release Them**

```c
polyglue_list gathered;
polyglue_token owner = POLYGLUE_TOKEN_INIT;

if (polyglue_async_take(operation, &gathered, sizeof(gathered), &owner, NULL) == POLYGLUE_OK) {
    printf("%llu agents\n", (unsigned long long)gathered.count);
    polyglue_value_clear(&owner);
}

polyglue_async_operation_release(operation, NULL);
```

### ⏳ Static Async Operations

An interface marked `+cpp` can declare a `static async` operation. C calls it without a reference. This snippet comes from [examples/native-async-statics](../../examples/native-async-statics).

📄 **IDL · Describe a Weather Station That Forecasts Later**

```idl
interface Weather +cpp {
    static async forecast(city: string, days: int32): string;
}
```

⚙️ **C · Ask for a Forecast and Get It Later**

```c
polyglue_token operation = POLYGLUE_TOKEN_INIT;
demo_weather_forecast(polyglue_text("Porto"), 2, &operation, NULL);
```

### 🌐 Static Factories

A synchronous `static` operation of a `+cpp` interface is a C function that writes its result, without a reference to an object. A factory can return an interface with async operations. `create()` writes a new object, and `shared()` writes the one object the C++ code keeps. The [C++ guide](cpp.md#-static-factories) shows both factories.

📄 **IDL · Describe an HTTP Client**

```idl
interface HttpClient +cpp {
    static create(): HttpClient;
    static shared(): HttpClient;
    async fetch(url: string): HttpResponse;
}
```

The result is a reference that you own. The operation keeps its own until it completes, so release yours right after the start.

⚙️ **C · Fetch a Page With the Shared Client**

```c
static void fetched(void *data) {
    const polyglue_token operation = *(const polyglue_token *)data;
    demo_http_response response;
    polyglue_token owner = POLYGLUE_TOKEN_INIT;

    if (polyglue_async_take(operation, &response, sizeof(response), &owner, NULL) == POLYGLUE_OK) {
        printf("%d: %.*s\n", response.status, (int)response.body.size, (const char *)response.body.data);
        polyglue_value_clear(&owner);
    }

    polyglue_async_operation_release(operation, NULL);
}

demo_http_client_ref client = POLYGLUE_TOKEN_INIT;

if (demo_http_client_shared(&client, NULL) != POLYGLUE_OK) {
    return 1;
}

polyglue_token *request = calloc(1, sizeof(*request));
polyglue_notification wake = {request, fetched, free};
demo_http_client_fetch(client, polyglue_text("https://example.com"), request, NULL);
polyglue_async_watch(*request, &wake, NULL);
polyglue_provider_release(client, NULL);
```

`demo_http_client_create(&client, NULL)` writes a new client in the same way.

### 🏭 Static Operations Implemented in C

Mark an interface `+c`, and your C code implements its static operations. Every language, also C++, calls them like the static operations of a `+cpp` interface. This code is based on [examples/native-async-statics/gauge.c](../../examples/native-async-statics/gauge.c).

📄 **IDL · Describe a Rain Gauge Made in C**

```idl
interface Gauge +c {
    static create(rain: int32): Gauge;
    pour(rain: int32): int32;
}
```

The header declares a function with the ending `_implementation` for each static operation, and your app defines it. The object it makes has the table of the other operations.

⚙️ **C · Implement the Rain Gauge**

```c
#include <stdatomic.h>
#include <stdlib.h>

typedef struct Gauge {
    atomic_int rain;
} Gauge;

static polyglue_status gauge_pour(void *cookie, int32_t rain, polyglue_reply *reply, polyglue_error_details **details) {
    Gauge *gauge = cookie;
    const int32_t total = atomic_fetch_add(&gauge->rain, rain) + rain;
    return polyglue_submit(reply, &total, sizeof(total), details);
}

static const demo_gauge_table table = {.pour = gauge_pour};

polyglue_status demo_gauge_create_implementation(int32_t rain, polyglue_reply *reply, polyglue_error_details **details) {
    Gauge *gauge = malloc(sizeof(Gauge));

    if (gauge == NULL) {
        return POLYGLUE_RESOURCE_EXHAUSTED;
    }

    atomic_init(&gauge->rain, rain);
    demo_gauge_ref self = POLYGLUE_TOKEN_INIT;
    polyglue_status status = demo_gauge_implement(&table, gauge, free, NULL, &self, details);

    if (status != POLYGLUE_OK) {
        free(gauge);
        return status;
    }

    status = polyglue_submit(reply, &self, sizeof(self), details);
    polyglue_provider_release(self, NULL);
    return status;
}
```

⚙️ **C · Pour Rain Into a New Gauge**

```c
demo_gauge_ref gauge = POLYGLUE_TOKEN_INIT;
int32_t rain = 0;

if (demo_gauge_create(5, &gauge, NULL) == POLYGLUE_OK) {
    demo_gauge_pour(gauge, 3, &rain, NULL);
}

polyglue_provider_clear(&gauge);
```

The gauge submits its own reference and releases it, because the result keeps another one. The app does not link while a function with the ending `_implementation` is missing.

### 🧾 Results

`Result<T, E>` returns either a success value or a business error. In C, it is a `polyglue_result`. Its `failed` is 0 for a success and 1 for an error, and `value` points to the one it holds.

📄 **IDL · Describe a Load That Can Fail With Missing**

```idl
enum LoadError { Missing = 1 }

interface Store {
    load(id: int32): Result<string, LoadError>;
}
```

⚙️ **C · Return a Missing Error for an Unknown Id**

```c
static polyglue_status load(void *cookie, int32_t id, polyglue_reply *reply, polyglue_error_details **details) {
    const polyglue_bytes_view text = polyglue_text("first");
    const demo_load_error missing = DEMO_LOAD_ERROR_MISSING;
    const polyglue_result outcome = id == 1 ? (polyglue_result){0, &text} : (polyglue_result){1, &missing};
    return polyglue_submit(reply, &outcome, sizeof(outcome), details);
}
```

⚙️ **C · Tell a Loaded Text From a Missing Error**

```c
polyglue_result outcome;
polyglue_token owner = POLYGLUE_TOKEN_INIT;

if (demo_store_load(store, 2, &outcome, &owner, NULL) == POLYGLUE_OK) {
    if (!outcome.failed) {
        const polyglue_bytes_view *text = outcome.value;
        printf("%.*s\n", (int)text->size, (const char *)text->data);
    } else if (*(const demo_load_error *)outcome.value == DEMO_LOAD_ERROR_MISSING) {
        printf("missing\n");
    }
}

polyglue_value_clear(&owner);
```

Check the call status first. A business error is a successful call with `failed` 1, while a failed call returns a status other than `POLYGLUE_OK`. A `Result` also works in async operations, as a parameter and inside other values, as [examples/native-result/result-c.c](../../examples/native-result/result-c.c) and [examples/native-result-parameters/outcomes-c.c](../../examples/native-result-parameters/outcomes-c.c) show.

### 🔌 Interface References

An operation can take or return another interface. C passes a reference to it.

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
demo_item_ref item = POLYGLUE_TOKEN_INIT;

if (demo_store_find(store, 1, &item, NULL) == POLYGLUE_OK) {
    polyglue_bytes_view name;
    polyglue_token owner = POLYGLUE_TOKEN_INIT;

    if (demo_item_name(item, &name, &owner, NULL) == POLYGLUE_OK) {
        printf("%.*s\n", (int)name.size, (const char *)name.data);
        polyglue_value_clear(&owner);
    }

    polyglue_provider_release(item, NULL);
}
```

A returned reference belongs to you, so release it. One that you receive as a parameter, or inside a value that has an owner, is borrowed, so call `polyglue_provider_retain` to keep it longer. References also work in optionals, lists, `Result` and record fields. See [examples/native-reference-values/registry-c.c](../../examples/native-reference-values/registry-c.c).

### 🧬 Inheritance

The table of `interface Dog : Animal` has the operations of `Animal` first. One object then answers the calls of both interfaces, with the same reference.

📄 **IDL · Describe a Dog That Is Also an Animal**

```idl
interface Animal {
    name(): string;
}

interface Dog : Animal {
    bark(): string;
}
```

⚙️ **C · Implement a Dog That Is Also an Animal**

```c
static polyglue_status dog_name(void *cookie, polyglue_reply *reply, polyglue_error_details **details) {
    const polyglue_bytes_view name = polyglue_text("Rex");
    return polyglue_submit(reply, &name, sizeof(name), details);
}

static polyglue_status dog_bark(void *cookie, polyglue_reply *reply, polyglue_error_details **details) {
    const polyglue_bytes_view sound = polyglue_text("Woof");
    return polyglue_submit(reply, &sound, sizeof(sound), details);
}

static const demo_dog_table table = {.name = dog_name, .bark = dog_bark};
demo_dog_ref dog = POLYGLUE_TOKEN_INIT;
polyglue_bytes_view name;
polyglue_token owner = POLYGLUE_TOKEN_INIT;

demo_dog_implement(&table, NULL, NULL, NULL, &dog, NULL);
demo_animal_name(dog, &name, &owner, NULL);
polyglue_value_clear(&owner);
```

Call an inherited operation with the function of the interface that declares it. Calling `bark` on an object that is only an `Animal` fails with `POLYGLUE_INCOMPATIBLE_CONTRACT`. An interface that extends another one also has a `_key` function, and with it you ask an animal whether it is a dog.

⚙️ **C · Ask an Animal Whether It Is a Dog**

```c
const polyglue_service_key key = demo_dog_key();
const bool isDog = polyglue_provider_supports(animal, key.contract, key.tableSize, NULL) == POLYGLUE_OK;
```

 See [examples/native-inheritance/zoo-c.c](../../examples/native-inheritance/zoo-c.c).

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
demo_store_put_int32(store, 7, NULL);
demo_store_put_string(store, polyglue_text("seven"), NULL);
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
polyglue_bytes_view name;
polyglue_bytes_view formal;
polyglue_token nameOwner = POLYGLUE_TOKEN_INIT;
polyglue_token formalOwner = POLYGLUE_TOKEN_INIT;
demo_animal_name(dog, &name, &nameOwner, NULL);
demo_dog_name_bool(dog, 1, &formal, &formalOwner, NULL);
polyglue_value_clear(&nameOwner);
polyglue_value_clear(&formalOwner);
```

See [examples/native-inheritance/zoo-c.c](../../examples/native-inheritance/zoo-c.c).

### 🧪 Generics

Each concrete use of a generic record becomes its own struct. `specialize` gives the struct another name.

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
static polyglue_status first(void *cookie, polyglue_reply *reply, polyglue_error_details **details) {
    static const int32_t numbers[] = {1, 2, 3};
    const demo_number_page page = {.items = {numbers, 3}, .next = NULL};
    return polyglue_submit(reply, &page, sizeof(page), details);
}
```

`demo_number_page` is a typedef of `demo_page_int32`. See [examples/native-generics/pages-c.c](../../examples/native-generics/pages-c.c).

### 📞 Callbacks

A `callback` is a function that a caller passes to an operation. In C, `_implement` makes a reference from your function and a cookie, as for an interface.

📄 **IDL · Describe a Download That Reports Progress**

```idl
callback Progress(done: int32): void;

interface Store {
    download(progress: Progress): void;
}
```

The caller passes the reference and releases it after the call.

⚙️ **C · Print the Progress of a Download**

```c
static polyglue_status on_progress(void *cookie, int32_t done, polyglue_error_details **details) {
    printf("%d%%\n", done);
    return POLYGLUE_OK;
}

demo_progress_ref progress = POLYGLUE_TOKEN_INIT;

if (demo_progress_implement(on_progress, NULL, NULL, NULL, &progress, NULL) == POLYGLUE_OK) {
    demo_store_download(store, progress, NULL);
    polyglue_provider_release(progress, NULL);
}
```

The implementation calls it with the generated `_call` function.

⚙️ **C · Report Progress While Downloading**

```c
static polyglue_status download(void *cookie, demo_progress_ref progress, polyglue_error_details **details) {
    for (int32_t done = 0; done <= 100; done += 50) {
        const polyglue_status status = demo_progress_call(progress, done, details);

        if (status != POLYGLUE_OK) {
            return status;
        }
    }

    return POLYGLUE_OK;
}
```

By default the callback is valid only during the call, and a later one fails with `POLYGLUE_STALE_HANDLE`. Mark the parameter `@ownership("retained")` to let the implementation keep it with `polyglue_provider_retain`.

An async operation takes callbacks too. It keeps each one until the implementation ends the completion, so the implementation may call it from any thread until then. A retained callback stays valid as long as the implementation holds its own reference. An async operation also takes optional callbacks and completes with a callback that the caller owns.

A callback can take and return interface references. A reference it receives is borrowed for the call, so call `polyglue_provider_retain` to keep it. This code comes from [progress-c.c](../../examples/native-callbacks/progress-c.c).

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

⚙️ **C · Read the Receipt the Downloader Lends**

```c
static polyglue_status inspect(void *cookie, demo_receipt_ref receipt, polyglue_reply *reply, polyglue_error_details **details) {
    int64_t total = 0;
    const polyglue_status status = demo_receipt_total(receipt, &total, details);

    if (status != POLYGLUE_OK) {
        return status;
    }

    const uint8_t fair = total == 4;
    return polyglue_submit(reply, &fair, sizeof(fair), details);
}
```

An operation can return a callback. The caller owns the reference it receives, may call it as long as it likes, and releases it with `polyglue_provider_release`.

📄 **IDL · Describe a Downloader That Returns a Pacer**

```idl
callback Progress(done: int64, total: int64): bool;

interface Downloader {
    pacer(step: int64): Progress;
}
```

⚙️ **C · Call the Returned Pacer and Release It**

```c
demo_progress_ref pacer = POLYGLUE_TOKEN_INIT;
uint8_t goesOn = 0;
demo_downloader_pacer(downloader, 2, &pacer, NULL);
demo_progress_call(pacer, 1, 3, &goesOn, NULL);
polyglue_provider_release(pacer, NULL);
```

An operation can take an optional callback. Pass `NULL` for no callback, or a pointer to the reference. A present callback has the lifetime of its parameter.

📄 **IDL · Describe a Download With an Optional Progress Callback**

```idl
interface Downloader {
    maybe(size: int64, progress: optional<Progress>): int64;
}
```

⚙️ **C · Download With and Without Progress**

```c
int64_t done = 0;
demo_downloader_maybe(downloader, 2, NULL, &done, NULL);
demo_downloader_maybe(downloader, 2, &progress, &done, NULL);
```

A callback can take a callback or return one. A callback it receives lasts for that call, and a callback it returns belongs to the caller.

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

⚙️ **C · Survey With the Lent Progress Callback**

```c
static polyglue_status survey(void *cookie, int64_t size, demo_progress_ref progress, polyglue_reply *reply, polyglue_error_details **details) {
    int64_t done = 0;
    uint8_t goesOn = 1;

    while (done < size && goesOn) {
        const polyglue_status status = demo_progress_call(progress, done + 1, size, &goesOn, details);

        if (status != POLYGLUE_OK) {
            return status;
        }

        done += goesOn ? 1 : 0;
    }

    return polyglue_submit(reply, &done, sizeof(done), details);
}
```

⚙️ **C · Pass the Survey**

```c
demo_survey_ref counting = POLYGLUE_TOKEN_INIT;
int64_t surveyed = 0;
demo_survey_implement(survey, NULL, NULL, NULL, &counting, NULL);
demo_downloader_survey(downloader, 4, counting, &surveyed, NULL);
polyglue_provider_release(counting, NULL);
```

Records, lists, optional values and `Result` values can hold callbacks, also in async operations. Whoever receives the value may keep its callbacks and call them later. A C record holds the reference of the callback, and C code retains it with `polyglue_provider_retain` when it keeps the value.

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

⚙️ **C · Pass a Task That Holds the C Progress Callback**

```c
const demo_task task = {.name = polyglue_text("fetch"), .progress = progress, .later = NULL};
int64_t started = 0;
demo_downloader_start(downloader, task, &started, NULL);
demo_downloader_forget(downloader, NULL);
```

The downloader keeps the task, so it holds the C progress callback until it forgets the task. Close the C attachment only after that.

A variant case and a map value hold callbacks too.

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

⚙️ **C · Pass a Plan and a Board That Hold the C Progress Callback**

```c
const demo_plan plan = {DEMO_PLAN_PACED, &progress};
int64_t charted = 0;
demo_downloader_chart(downloader, plan, &charted, NULL);

const polyglue_bytes_view name = polyglue_text("fetch");
const polyglue_map board = {&name, &progress, 1};
int64_t boarded = 0;
demo_downloader_board(downloader, board, &boarded, NULL);
demo_downloader_forget(downloader, NULL);
```

### ⏳ Async Callbacks

An `async callback` answers later. Its function receives a `polyglue_completion` as the last argument and ends it like an async operation. `<callback>_call` starts one and gives an operation, which you take, watch and cancel in the same way. The [IDL feature guide](../idl-feature-guide.md#-async-callbacks) shows a full example in every language.

### 🌊 Streams

An operation can return `Stream<T>`, a sequence of items that arrive over time. The implementation creates the stream, returns the source and keeps the producer.

📄 **IDL · Describe a Store That Sends a Stream of Numbers**

```idl
interface Store {
    watch(): Stream<int32>;
}
```

⚙️ **C · Send Numbers Into the Stream**

```c
#include <polyglue/service.h>

static polyglue_token producer = POLYGLUE_TOKEN_INIT;

static polyglue_status watch(void *cookie, polyglue_reply *reply, polyglue_error_details **details) {
    polyglue_token context = POLYGLUE_TOKEN_INIT;
    polyglue_token source = POLYGLUE_TOKEN_INIT;
    polyglue_runtime_context(&context, NULL);
    const polyglue_status status = polyglue_stream_create(context, POLYGLUE_STREAM_DEFAULT_CAPACITY, &producer, &source, details);

    if (status != POLYGLUE_OK) {
        return status;
    }

    return polyglue_submit(reply, &source, sizeof(source), details);
}
```

The result takes over the source. `polyglue_runtime_context` gives the runtime of the app, where the stream lives. The reader subscribes and asks for a number of items. The producer offers items and ends the stream.

⚙️ **C · Subscribe and Read Each Number**

```c
polyglue_token source = POLYGLUE_TOKEN_INIT;
polyglue_token subscription = POLYGLUE_TOKEN_INIT;
demo_store_watch(store, &source, NULL);
polyglue_stream_subscribe(source, &subscription, NULL);
polyglue_stream_request(subscription, 2, NULL);

for (int32_t number = 1; number <= 2; ++number) {
    polyglue_stream_offer(producer, &number, sizeof(number), NULL);
}

polyglue_stream_end(producer, POLYGLUE_OK, NULL);
polyglue_stream_clear(&producer);

int32_t number = 0;
uint8_t present = 0;

while (polyglue_stream_take(subscription, &present, &number, sizeof(number), NULL, NULL) == POLYGLUE_OK && present) {
    printf("item %d\n", number);
}

polyglue_stream_clear(&subscription);
polyglue_stream_clear(&source);
```

`present` is 0 when the stream ended. The owner of an item is `NULL` here, because a number has no memory of its own.

A producer that cannot go on ends the stream with `polyglue_stream_fail` and error details, which the call takes over. The reader gets their status and their message when it takes the next item.

⚙️ **C · Fail the Stream With a Message**

```c
polyglue_error_details *failure = NULL;
polyglue_error_details_create(POLYGLUE_PROVIDER_FAILED, polyglue_text("demo.Store.watch"), polyglue_text("provider"), polyglue_text("The store is closed"), &failure);
polyglue_stream_fail(producer, failure, NULL);
```

⚙️ **C · Read the Message of a Failed End**

```c
int32_t number = 0;
uint8_t present = 0;
polyglue_error_details *details = NULL;
const polyglue_status status = polyglue_stream_take(subscription, &present, &number, sizeof(number), NULL, &details);

if (status != POLYGLUE_OK && status != POLYGLUE_NOT_READY) {
    const polyglue_bytes_view message = polyglue_error_details_message(details);
    printf("failed: %.*s\n", (int)message.size, (const char *)message.data);
    polyglue_error_details_destroy(details);
}
```

`polyglue_stream_offer` returns `POLYGLUE_NOT_READY` when the reader has not asked for more items or the queue is full, so offer the item again. `polyglue_stream_producer_watch` tells the producer when there is room. `polyglue_stream_take` returns `POLYGLUE_NOT_READY` when nothing has arrived yet. Use `polyglue_stream_watch` to get a call when an item arrives or the stream ends, take what is there and watch again, as `read_readings` in [examples/native-streams/readings-c.c](../../examples/native-streams/readings-c.c) does. Async operations can return streams too, as [examples/native-async-streams/ticker-c.c](../../examples/native-async-streams/ticker-c.c) shows.

An item can also hold interfaces and `DataRef` values inside a record, an optional, a list, a map, a `Result` or a variant. The offer retains every reference the item names, so you can release your own right after it. The reader gets an owner with the item and clears it.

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

⚙️ **C · Offer a Page and Release Your Own Reference**

```c
polyglue_token cover = POLYGLUE_TOKEN_INIT;
polyglue_data_retain(photo, &cover, NULL);
const demo_page page = {.cover = &cover, .chunks = {&cover, 1}};
polyglue_stream_offer(producer, &page, sizeof(page), NULL);
polyglue_data_clear(&cover);
```

This comes from [archive-c.c](../../examples/native-data-values/archive-c.c).

### 🧱 Buffers

`DataView` and `MutableDataView` lend your memory to the implementation for one sync call, without a copy. `DataRef` is a shared buffer that many owners can hold.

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

The implementation must not keep a view after it returns. Views are allowed only as parameters of sync operations.

📄 **IDL · Describe a Store That Returns Shared Bytes**

```idl
interface Store {
    load(): DataRef;
}
```

⚙️ **C · Copy Bytes Into Shared Data**

```c
#include <polyglue/data.h>
#include <polyglue/service.h>

const uint8_t bytes[] = {1, 2, 3};
polyglue_token context = POLYGLUE_TOKEN_INIT;
polyglue_token stored = POLYGLUE_TOKEN_INIT;
polyglue_runtime_context(&context, NULL);
polyglue_data_copy(context, (polyglue_bytes_view){bytes, sizeof(bytes)}, &stored, NULL);

polyglue_token data = POLYGLUE_TOKEN_INIT;
uint64_t size = 0;

if (demo_store_load(store, &data, NULL) == POLYGLUE_OK) {
    polyglue_data_size(data, &size, NULL);
}

polyglue_data_clear(&data);
polyglue_data_clear(&stored);
```

The implementation returns `stored` with `polyglue_submit(reply, &stored, sizeof(stored), details)`. Passing a `DataRef` never copies the bytes. Read or change the contents with `polyglue_data_read` and `polyglue_data_write`, which give your function a view for the duration of the call. Release each one you own with `polyglue_data_clear`. `polyglue/data.h` also has `polyglue_data_allocate`, `polyglue_data_adopt` and `polyglue_data_slice`. See [examples/native-data-values/archive-c.c](../../examples/native-data-values/archive-c.c).

### ✏️ Names

`@c.name("...")` replaces the derived part of a C name. The prefix stays. This example uses the `names` module from [examples/native-names](../../examples/native-names/accounts-c.c).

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
names_account account;
polyglue_token owner = POLYGLUE_TOKEN_INIT;

if (names_store_fetch(store, 9, &account, &owner, NULL) == POLYGLUE_OK) {
    printf("%llu\n", (unsigned long long)account.accountId);
}

polyglue_value_clear(&owner);
```

The constant becomes `NAMES_LIMIT`. Swift calls the C API, so it reads the same name in the header, and its own API keeps the name of the IDL. The C target ignores `@cpp.name` and other language annotations.

## 🚨 Error Details

Every generated operation takes a last `polyglue_error_details **details` output. Pass `NULL` when you only need the status. When the call fails, it fills the output with the failing operation, the phase and a safe UTF-8 message of at most 4096 bytes, and you release it with `polyglue_error_details_destroy`. A successful call leaves it empty.

The runtime functions, such as `polyglue_service_get`, take the same output. Their operation is the name of the function, their phase is `runtime` and their message says what the status means. A poll that has no outcome yet returns `POLYGLUE_NOT_READY` and fills nothing, because it has not failed.

⚙️ **C · Print Why a Runtime Function Failed**

```c
#include <polyglue/error-details.h>

polyglue_error_details *details = NULL;

if (polyglue_provider_release(calculator, &details) != POLYGLUE_OK) {
    const polyglue_bytes_view operation = polyglue_error_details_operation(details);
    const polyglue_bytes_view message = polyglue_error_details_message(details);
    fprintf(stderr, "%.*s: %.*s\n", (int)operation.size, (const char *)operation.data, (int)message.size, (const char *)message.data);
    polyglue_error_details_destroy(details);
}
```

⚙️ **C · Print Why a Call Failed**

```c
polyglue_error_details *details = NULL;

if (calculator_sum(calculator, invalid, &answer, &details) != POLYGLUE_OK) {
    const polyglue_bytes_view message = polyglue_error_details_message(details);
    fprintf(stderr, "%.*s\n", (int)message.size, (const char *)message.data);
    polyglue_error_details_destroy(details);
}
```

An implementation written in C receives the same output as its last parameter. `polyglue_fail` writes your message there and returns the status. The details of a nested call that failed stay as they are, so pass `details` on and return its status.

⚙️ **C · Report Why Your Implementation Failed**

```c
return polyglue_fail(POLYGLUE_PROVIDER_FAILED, polyglue_text("Negative operands are rejected"), details);
```

## 🪶 Weak References

A `WeakRef<T>` is a `polyglue_token` that never keeps the object alive.

⚙️ **C · Keep a Weak Reference and Check It Later**

```c
polyglue_token weak = POLYGLUE_TOKEN_INIT;
polyglue_token owner = POLYGLUE_TOKEN_INIT;
uint32_t present = 0;

polyglue_provider_weaken(listener, &weak, NULL);
polyglue_weak_upgrade(weak, &owner, &present, NULL);
```

`polyglue_weak_upgrade` sets `present` to 1 and returns a new reference while the object lives, and sets it to 0 after that. Release the new reference with `polyglue_provider_release`, and the weak one with `polyglue_weak_release`. A token of another kind fails with `POLYGLUE_WRONG_HANDLE_KIND`, never as absence.

Weak references also cross in lists, map values, results, async operations and streams.

📄 **IDL · Describe a Doorbell That Gathers Housemates Weakly**

```idl
interface Doorbell {
    gather(housemates: list<WeakRef<Housemate>>): list<WeakRef<Housemate>>;
}
```

⚙️ **C · Keep Only the Housemates That Still Answer**

```c
const polyglue_token housemates[] = {weakAnna, weakBen};
polyglue_list present;
polyglue_token owner = POLYGLUE_TOKEN_INIT;

if (demo_doorbell_gather(doorbell, (polyglue_list){housemates, 2}, &present, &owner, NULL) == POLYGLUE_OK) {
    printf("%llu housemates answer\n", (unsigned long long)present.count);
}

polyglue_value_clear(&owner);
```

The owner releases the weak references of the list. Call `polyglue_weak_retain` to keep one of them longer.

## 🚀 Next Steps

- [IDL feature guide](../idl-feature-guide.md) explains every IDL construct.
- [Cross-layer calls](../cross-layer-calls.md) shows how C code calls code in other languages and how other languages call C.
- [External types](../external-types.md) shows how to use the types of your app in the IDL.
- [Configuration](../configuration.md) lists every `module.yaml` setting and CLI option.
- [Getting started](../getting-started.md) walks through a first project from start to finish.
