# PolyGlue IDL feature guide

Use this page to see what each IDL feature expresses and how a caller uses it in C++, Kotlin or Swift. Each row is a separate example. Call fragments assume a connected consumer and the typed values shown in the row.

- ✅ **Generated** means the current backend emits the feature.
- 🧪 **Source analysis** means the compiler recognizes the IDL form. Target generation for that feature is pending.
- 🧭 **Planned call** shows the intended shape in the target language. Names for planned wrappers and helpers can still change.

## 🧭 What `module` means

An IDL module is a named group of declarations. The `module.yaml` manifest names the module and selects its IDL files, which have no module line of their own. For example, `records.idl` and `service.idl` both belong to `calculator` when that manifest selects them. The service can use types declared in `records.idl` directly. A different IDL module can use `import calculator.Operands;` when its manifest declares that dependency.

`module.yaml` lists the source files and dependencies. When `module.name` is omitted, the name comes from the manifest directory, with `-` replaced by `_`. Names in generated code have their own target settings. This manifest keeps the IDL name `calculator`, puts the C++ types under `app::calculator` and generates Kotlin into `com.example.calculator`.

```yaml
module:
  name: calculator
sources:
  - records.idl
  - service.idl
targets:
  cpp:
    namespace: app::calculator
  kotlin:
    package: com.example.calculator
```

Omit these options to use `calculator` in C++ and `polyglue.generated.calculator` in Kotlin. Changing the Kotlin package updates the Kotlin imports and generated JNI names. The IDL import `calculator.Operands` and the native contract stay the same. [C++ generation](native-generation.md) · [Kotlin generation](kotlin-generation.md)

## 🚀 One working contract

The calculator fixture generates synchronous calls for all three languages. Its `sum` method takes an `Operands` record and returns an `Answer` record. `reset` returns `void`.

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

| Language | Call |
| --- | --- |
| C++ | `auto api = calculator::Calculator::connect(owner); auto answer = api->sum({20, 22}); api->reset();` |
| Kotlin | `CalculatorBinding.connect(owner) { api -> val answer = api.sum(Operands(20, 22)); api.reset() }` |
| Swift | `let api = try connect(Calculator.self, using: owner); let answer = try api.sum(input: Operands(leftValue: 20, rightValue: 22)); try api.reset()` |

The `owner` comes from a provider binding in an explicit context. See the runnable [C++](native-generation.md), [Kotlin](kotlin-generation.md) and [Swift](swift-generation.md) guides for setup and teardown. [Calculator IDL](../examples/native/idl/calculator.idl)

## 🔢 Scalars

✅ The current C++, Kotlin and Swift generators support these types in synchronous calls and records. The table shows one example setter and argument per type. These illustrative setters use the same generated method and parameter naming as the calculator.

| IDL method | C++ | Kotlin | Swift |
| --- | --- | --- | --- |
| `setEnabled(value: bool): void;` | `api->setEnabled(true)` | `api.setEnabled(true)` | `try api.setEnabled(value: true)` |
| `setI8(value: int8): void;` | `api->setI8(std::int8_t{-8})` | `api.setI8((-8).toByte())` | `try api.setI8(value: Int8(-8))` |
| `setI16(value: int16): void;` | `api->setI16(std::int16_t{-16})` | `api.setI16((-16).toShort())` | `try api.setI16(value: Int16(-16))` |
| `setI32(value: int32): void;` | `api->setI32(std::int32_t{-32})` | `api.setI32(-32)` | `try api.setI32(value: Int32(-32))` |
| `setI64(value: int64): void;` | `api->setI64(std::int64_t{-64})` | `api.setI64(-64L)` | `try api.setI64(value: Int64(-64))` |
| `setU8(value: uint8): void;` | `api->setU8(std::uint8_t{255})` | `api.setU8(255u.toUByte())` | `try api.setU8(value: UInt8(255))` |
| `setU16(value: uint16): void;` | `api->setU16(std::uint16_t{65535})` | `api.setU16(65535u.toUShort())` | `try api.setU16(value: UInt16(65535))` |
| `setU32(value: uint32): void;` | `api->setU32(std::uint32_t{42})` | `api.setU32(42u)` | `try api.setU32(value: UInt32(42))` |
| `setU64(value: uint64): void;` | `api->setU64(std::uint64_t{42})` | `api.setU64(42uL)` | `try api.setU64(value: UInt64(42))` |
| `setRatio(value: float32): void;` | `api->setRatio(0.5f)` | `api.setRatio(0.5f)` | `try api.setRatio(value: Float(0.5))` |
| `setPrecision(value: float64): void;` | `api->setPrecision(0.5)` | `api.setPrecision(0.5)` | `try api.setPrecision(value: Double(0.5))` |
| `reset(): void;` | `api->reset()` | `api.reset()` | `try api.reset()` |

`void` is a return type. A successful void call carries no value. See the [type contract](../PROJECT.md#53-type-mapping-contract) for numeric ranges and conversion rules.

## 🧩 Records, nominal values and operations

| Feature | IDL example | C++ | Kotlin | Swift |
| --- | --- | --- | --- | --- |
| Record | `record Operands { leftValue: int32; rightValue: int32; }` | ✅ `calculator::Operands{20, 22}` | ✅ `Operands(20, 22)` | ✅ `Operands(leftValue: 20, rightValue: 22)` |
| Nested record | `record Request { input: Operands; }` | ✅ `Request{{20, 22}}` | ✅ `Request(Operands(20, 22))` | ✅ `Request(input: Operands(leftValue: 20, rightValue: 22))` |
| Closed enum | `enum Mode { Default = -2147483648, Current = 7 }` | ✅ `Mode::Current` | ✅ `Mode.Current` | ✅ `Mode.Current` |
| Flags | `flags Access { Read = 1, Remote = 2147483648 }` | ✅ `Access::fromBits(2147483649u)` | ✅ `val access = Access.Read or Access.Remote` | ✅ `let access: Access = [.Read, .Remote]` |
| Interface and instance call | `interface Calculator { sum(input: Operands): Answer; }` | ✅ `api->sum({20, 22})` | ✅ `api.sum(Operands(20, 22))` | ✅ `try api.sum(input: operands)` |
| Async instance call | `async calibrate(reading: Reading, offset: int16): Reading;` | ✅ `api->calibrate(Reading{42, 10}, 2).get()` | ✅ `api.calibrate(Reading(42UL, 10), 2.toShort())` | ✅ `try await api.calibrate(reading: Reading(sensor: 42, value: 10), offset: 2)` |

C, C++, Kotlin and Swift accept async text and bytes, including inside nested records. Kotlin and Swift can also provide async implementations for native callers. [Async IDL](../examples/native-async/operations.idl) · [Swift consumer](swift-generation.md#call-a-native-async-provider) · [Kotlin consumer](kotlin-generation.md#call-a-native-async-provider) · [Kotlin provider](kotlin-generation.md#asynchronous-kotlin-providers)

Enums use their assigned values. Flags can combine declared bits and accept the empty mask. The C++ `get()` call waits for the result on the calling thread. The fixture also exercises an explicit future cancellation. [Native async IDL and fixtures](../examples/native-async/operations.idl)

The generated `configure` call accepts enums and flags inside a nested record. Kotlin uses an `Int`-backed enum and a `UInt` flags value class. Swift uses an `Int32`-backed enum and a `UInt32` `OptionSet`. [Shared IDL](../examples/nominal/modes.idl) · [Kotlin fixture](../examples/android/src/androidTest/kotlin/polyglue/example/CalculatorInstrumentation.kt) · [Swift fixture](../examples/apple/nominal/NominalCheck.swift)

The Objective-C bindings for the same module use `NS_CLOSED_ENUM` and `NS_OPTIONS`. Swift consumers of that standalone Objective-C module can use the same case spellings shown in the table. [Objective-C generation](objc-generation.md)

Dart Native uses `Mode.Current` and supports masks such as `Access.Read | Access.Remote` in synchronous calls. [Dart Native generation](dart-generation.md)

The JavaScript and TypeScript bindings for WebAssembly use `Mode.Current` and `Access.combine(Access.Read, Access.Remote)`. [WebAssembly generation](wasm-generation.md)

## 🔤 Text and bytes

| Feature | IDL method | C++ call | Kotlin call | Swift call |
| --- | --- | --- | --- | --- |
| UTF-8 text | `text(input: string): string;` | ✅ `api->text("Ada")` | ✅ `api.text("Ada")` | ✅ `try api.text(input: "Ada")` |
| Copied bytes | `binary(input: bytes): bytes;` | ✅ `api->binary({1, 2})` | ✅ `api.binary(byteArrayOf(1, 2))` | ✅ `try api.binary(input: Data([1, 2]))` |

The C, C++, Kotlin and Swift bindings accept these values in synchronous arguments, results and nested records. [C and C++ bindings](native-generation.md#text-and-bytes) · [Kotlin bindings](kotlin-generation.md#text-and-bytes) · [Swift bindings](swift-generation.md#text-and-bytes)

Objective-C uses `NSString *` and `NSData *` for the same calls. Dart Native uses `String` and `Uint8List`. JavaScript and TypeScript bindings for WebAssembly use `string` and `Uint8Array`. [Objective-C bindings](objc-generation.md#text-and-bytes) · [Dart Native bindings](dart-generation.md#text-and-bytes) · [WebAssembly bindings](wasm-generation.md#text-and-bytes)

## 🧩 Optional values

| IDL method | C++ | Kotlin | Swift |
| --- | --- | --- | --- |
| `async lookup(query: optional<string>): optional<string>;` | ✅ `auto value = api->lookup(std::nullopt).get()` | ✅ `val value = api.lookup(null)` | ✅ `let value = try await api.lookup(query: nil)` |

An optional can be absent or carry a value, including `0`, `false` or an empty string. C, C++, Dart Native, Kotlin and Swift support optionals in records, calls and business result branches. [Preferences IDL](../examples/native-optional/preferences.idl) · [Native example](native-generation.md#optional-values) · [Kotlin example](kotlin-generation.md#optional-values) · [Swift example](swift-generation.md#optional-values) · [Dart example](dart-generation.md#optional-values)

WebAssembly supports optionals in synchronous calls and records. JavaScript and TypeScript use explicit `null` for absence. [WebAssembly example](wasm-generation.md#optional-values)

Objective-C uses `nil` with nullable objects and boxes scalars in `NSNumber`. A nullable result has a separate success status. [Objective-C example](objc-generation.md#optional-values)

## 📝 Record defaults

| IDL field | C++ | Kotlin | Swift |
| --- | --- | --- | --- |
| `biography: optional<string> = "New user";` | ✅ `ProfileSettings{7}` | ✅ `ProfileSettings(accountId = 7uL)` | ✅ `ProfileSettings(accountId: 7)` |

An omitted field uses its declared default. Pass `std::nullopt`, `null` or `nil` to set the biography to absent. C++, Kotlin, Swift, Objective-C, Dart Native and JavaScript/TypeScript on WebAssembly support scalar literals, enum and flags members, private scalar constant references and optional `null` defaults. [Record defaults fixture](../examples/native-optional/record-defaults.idl) · [Objective-C example](objc-generation.md#record-defaults) · [Dart example](dart-generation.md#record-defaults) · [WebAssembly example](wasm-generation.md#optional-values)

## 📏 Scalar arrays

| IDL method | C++ | Kotlin | Swift |
| --- | --- | --- | --- |
| `wide(input: array<uint64>): array<uint64>;` | ✅ `auto values = api->wide({1, 2});` | ✅ `val values = api.wide(ulongArrayOf(1uL, 2uL))` | ✅ `let values = try api.wide(input: [1, 2])` |

C, C++, Kotlin and Swift support arrays of boolean and fixed-width numeric elements. Kotlin callers opt in when using unsigned arrays. Objective-C uses immutable typed wrappers. Dart Native represents 64-bit array elements as `BigInt`. JavaScript and TypeScript use typed arrays for synchronous WebAssembly calls. [Native example](native-generation.md#scalar-arrays) · [Kotlin example](kotlin-generation.md#scalar-arrays) · [Swift example](swift-generation.md#scalar-arrays) · [Objective-C example](objc-generation.md#scalar-arrays) · [Dart example](dart-generation.md#scalar-arrays) · [WebAssembly example](wasm-generation.md#scalar-arrays)

## 📋 Lists of text and bytes

| IDL method | C++ | Kotlin | Swift |
| --- | --- | --- | --- |
| `names(input: list<string>): list<string>;` | ✅ `auto names = api->names({"first", ""});` | ✅ `val names = api.names(listOf("first", ""))` | ✅ `let names = try api.names(input: ["first", ""])` |

C, C++, Kotlin and Swift support ordered lists of strings and byte values. Duplicates and empty elements survive calls. [Native list example](native-generation.md#lists-of-text-and-bytes) · [Kotlin list example](kotlin-generation.md#lists-of-text-and-bytes) · [Swift list example](swift-generation.md#lists-of-text-and-bytes)

JavaScript and TypeScript support these lists in synchronous WebAssembly calls. Each byte element is an independent `Uint8Array`. [WebAssembly list example](wasm-generation.md#lists-of-text-and-bytes)

Dart Native uses `List<String>` and `List<Uint8List>`, including in asynchronous calls to native providers. [Dart list example](dart-generation.md#primitive-lists)

Objective-C uses Foundation arrays for synchronous calls. Swift imports them as `[String]` and `[Data]`. [Objective-C list example](objc-generation.md#lists-of-text-and-bytes)

## 📋 Scalar lists

| IDL method | C++ | Kotlin | Swift |
| --- | --- | --- | --- |
| `async measure(input: list<float64>): list<float64>;` | ✅ `auto values = api->measure({2, 3, 2}).get();` | ✅ `val values = api.measure(listOf(2.0, 3.0, 2.0))` | ✅ `let values = try await api.measure(input: [2, 3, 2])` |

C, C++, Kotlin and Swift support ordered lists of booleans and fixed-width numbers. C++ uses `std::vector<bool>` for boolean lists, Kotlin uses `List<Boolean>` and Swift uses `[Bool]`. [Native scalar list example](native-generation.md#scalar-lists) · [Kotlin scalar list example](kotlin-generation.md#scalar-lists) · [Swift scalar list example](swift-generation.md#scalar-lists)

JavaScript uses arrays for synchronous WebAssembly calls. TypeScript exposes them as `ReadonlyArray<T>`. [WebAssembly scalar list example](wasm-generation.md#scalar-lists)

Dart Native uses `List<T>` with exact `BigInt` values for 64-bit integers. [Dart scalar list example](dart-generation.md#primitive-lists)

Objective-C uses checked `NSNumber` elements in Foundation arrays for synchronous calls. [Objective-C scalar list example](objc-generation.md#scalar-lists)

## 📋 Lists of enums and flags

| IDL method | C++ | Kotlin | Swift |
| --- | --- | --- | --- |
| `async confirm(input: list<Mode>): list<Mode>;` | ✅ `auto modes = api->confirm({Mode::Pending, Mode::Active}).get();` | 🧭 `val modes = api.confirm(listOf(Mode.Pending, Mode.Active))` | 🧭 `let modes = try await api.confirm(input: [.pending, .active])` |

C and C++ validate every list element. Flag lists keep combinations of declared bits and the empty mask. [Native enum and flags list example](native-generation.md#lists-of-enums-and-flags)

## 📦 Values with partial bindings

✅ C++ generates the rows marked as generated. 🧭 The other calls describe the planned public shape. Variables such as `day` and `samples` stand for values the application already owns.

| Feature | IDL method or declaration | C++ | Kotlin | Swift |
| --- | --- | --- | --- | --- |
| Calendar date | `setBirthday(value: date): void;` | ✅ `api->setBirthday(day)` with a `std::chrono::year_month_day` | 🧭 `api.setBirthday(day)` with a `LocalDate` | 🧭 `try api.setBirthday(value: day)` with the calendar date wrapper |
| UTC instant | `setSeenAt(value: timestamp): void;` | ✅ `api->setSeenAt(instant)` with a `polyglue::Timestamp`, a microsecond `sys_time` | 🧭 `api.setSeenAt(instant)` with an `Instant` | 🧭 `try api.setSeenAt(value: instant)` with the exact timestamp wrapper |
| Elapsed time | `setTimeout(value: duration): void;` | ✅ `api->setTimeout(std::chrono::seconds{2})` | 🧭 `api.setTimeout(Duration.ofSeconds(2))` | 🧭 `try api.setTimeout(value: .seconds(2))` |
| UUID | `select(value: uuid): void;` | 🧭 `api->select(id)` with a UUID value | 🧭 `api.select(id)` with a `UUID` | 🧭 `try api.select(value: id)` with a `UUID` |
| Set | `setTags(values: set<string>): void;` | ✅ `api->setTags(std::set<std::string>{"active"})` | 🧭 `api.setTags(setOf("active"))` | 🧭 `try api.setTags(values: tags)` with canonical string keys |
| Map | `setCounts(values: map<int32, int64>): void;` | ✅ `api->setCounts(std::map<int32_t, int64_t>{{1, 2}})` | 🧭 `api.setCounts(mapOf(1 to 2L))` | 🧭 `try api.setCounts(values: [1: 2])` |
| Variant | `variant State { Pending; Ready: int32; }` with `setState(value: State): void;` | ✅ `api->setState(State{State::Ready{7}})` | 🧭 `api.setState(State.Ready(7))` | 🧭 `try api.setState(value: .ready(7))` |

A `Ready` variant case has a payload, and `Pending` represents a state by itself. A collection copy, scoped borrow and retained buffer have distinct lifetime contracts. [Type and value semantics](../PROJECT.md#52-value-and-error-rules)

Source analysis resolves collection constants and field defaults with supported elements. It preserves empty collections, absent optionals and the values of referenced constants. [Literal rules](../PROJECT.md#43-lexical-rules-and-syntax-baseline)

## 🎯 Business results

| Feature | IDL method | C++ | Kotlin | Swift |
| --- | --- | --- | --- | --- |
| Business result | `async login(email: string, password: string): Result<Session, LoginError>;` | ✅ `auto outcome = api->login(email, password).get()` | ✅ `val outcome = api.login(email, password)` | ✅ `let outcome = try await api.login(email: email, password: password)` |
| Payload-free success | `async logout(): Result<void, string>;` | ✅ `auto outcome = api->logout().get()` | ✅ `val outcome = api.logout()` in a suspending function | ✅ `let outcome = try await api.logout()` |

`LoginError` is an IDL enum. Kotlin exposes `PolyGlueResult<Session, LoginError>` and uses `Unit` for a payload-free success. Swift exposes `Swift.Result<Session, LoginError>` and uses `PolyGlueVoidResult<String>` for `logout`. Invocation failure uses a separate runtime status. [Login IDL](../examples/native-result/login.idl) · [Kotlin business results](kotlin-generation.md#business-results) · [Swift business results](swift-generation.md#business-results)

## 🔗 References, events and memory

| Feature | IDL example | C++ | Kotlin | Swift |
| --- | --- | --- | --- | --- |
| Owning interface value | `create(): Session;` | ✅ `auto session = api->create()` returns a `std::shared_ptr<Session>` | 🧭 `val session = api.create()` | 🧭 `let session = try api.create()` |
| Weak interface reference | `current(): WeakRef<Session>;` | 🧭 `auto weak = api->current()` | 🧭 `val weak = api.current()` | 🧭 `let weak = try api.current()` |
| Synchronous callback | `callback Filter(value: int32): bool;` with `visit(filter: Filter): void;` | ✅ `api->visit([](int32_t value) { return value > 0; })` | 🧭 `api.visit { it > 0 }` | 🧭 `try api.visit(filter: { $0 > 0 })` |
| Async callback | `async callback Progress(received: int64): void;` with `async download(progress: Progress): void;` | `auto pending = api->download(progress)` | `api.download(progress)` in a suspending function | `try await api.download(progress: progress)` |
| Stream | `events(): Stream<int32>;` | ✅ `auto events = api->events().subscribe()` | 🧭 `val events = api.events()` | 🧭 `let events = try api.events()` |
| Cancellation token value | `async fetch(token: CancellationToken): int32;` | ✅ `auto pending = api->fetch(source.token())` | 🧭 `api.fetch(token)` in a suspending function | 🧭 `try await api.fetch(token: token)` |
| Scoped read | `checksum(data: DataView): uint32;` | ✅ `auto sum = api->checksum(std::span<const std::uint8_t>(bytes))` | 🧭 `val sum = api.checksum(view)` | 🧭 `let sum = try api.checksum(data: view)` |
| Scoped write | `fill(data: MutableDataView): void;` | ✅ `api->fill(std::span<std::uint8_t>(bytes))` | 🧭 `api.fill(view)` | 🧭 `try api.fill(data: view)` |
| Owned buffer | `openBuffer(): DataRef;` | ✅ `polyglue::DataRef buffer = api->openBuffer()` | 🧭 `val buffer = api.openBuffer()` | 🧭 `let buffer = try api.openBuffer()` |

Generated proxies already hold internal owning provider references. The owning interface value row covers returning a declared interface from another IDL method. The native runtime already provides [shared cancellation](native-support.md#shared-cancellation). The table shows the planned feature of passing that capability as a typed IDL value. Stream acquisition and subscription each have an owner. See the [stream contract](../PROJECT.md#135-streams) and [memory contract](../PROJECT.md#12-memory-and-buffers).

## 📝 Declaration and organization

The examples in this table show independent IDL fragments. Module dependencies and imports select logical declarations. Host names and physical output are resolved during generation. [IDL grammar](../src/polyglue/idl.lark)

| Feature | IDL example | C++ | Kotlin | Swift |
| --- | --- | --- | --- | --- |
| Module | `name: calculator` in `module.yaml` | ✅ A configured namespace, with `calculator` as the default | ✅ A configured package, with `polyglue.generated.calculator` as the default | ✅ Import the compiled `CalculatorBindings` module in the example |
| Qualified import | `import domain.User;` | ✅ Use the generated `User` from its defining module, published with `include_prefix` | 🧭 Use the generated `User` from its defining package | 🧭 Use the generated `User` from its defining module |
| Grouped import | `import domain.{User, UserStatus};` | ✅ Both declared types are available to the IDL file | 🧭 Same IDL scope | 🧭 Same IDL scope |
| Module alias | `import domain as model;` with a field of type `model.User` | ✅ Use the defining `User` | 🧭 Use the defining `User` | 🧭 Use the defining `User` |
| Symbol alias | `import domain.User as DomainUser;` | ✅ The IDL alias resolves to the defining `User` | 🧭 Same type identity | 🧭 Same type identity |
| Visibility | `private record CacheEntry { key: int32; }` | 🧭 Module-local declaration | 🧭 Module-local declaration | 🧭 Module-local declaration |
| Documentation comment | `/// Resets the counter.` above `reset(): void;` | 🧭 Documentation attached to the generated method | 🧭 Same method documentation | 🧭 Same method documentation |
| Annotation | `@swift.name("configure(value:)")` above `setLimit(value: int32): void;` | 🧭 `api->setLimit(7)` | 🧭 `api.setLimit(7)` | 🧭 `try api.configure(value: 7)` |
| Constant | `const MaxRetries: int32 = 3;` | ✅ `MAX_RETRIES` | 🧭 `MAX_RETRIES` | 🧭 `MAX_RETRIES` |
| Map literal | `const Counters: map<string, int32> = {"ready": 1};` | 🧭 `COUNTERS` | 🧭 `COUNTERS` | 🧭 `COUNTERS` |
| Sequence literal | `const Steps: list<int32> = [1, 2];` | ✅ `STEPS` | 🧭 `STEPS` | 🧭 `STEPS` |
| Field default | `record Options { retries: int32 = MaxRetries; }` | ✅ `Options{}` | ✅ `Options()` | ✅ `Options()` |
| Absent field default | `record Limits { capacity: optional<int32> = null; }` | ✅ `Limits{}` | ✅ `Limits()` | ✅ `Limits()` |
| Generic record | `record Box<T> { value: T; }` used as `Box<int32>` | ✅ `Box<std::int32_t>{7}` | 🧭 `Box(7)` | 🧭 `Box(value: Int32(7))` |
| Named specialization | `specialize Box<int32> as IntBox;` | ✅ `IntBox{7}` | 🧭 `IntBox(7)` | 🧭 `IntBox(value: 7)` |
| Interface inheritance | `interface Scanner : Device { scan(): int32; }` | ✅ `scanner->scan()` alongside inherited methods | 🧭 `scanner.scan()` | 🧭 `try scanner.scan()` |
| Overload | `find(id: int32): int32; find(name: string): int32;` | ✅ `api->find(7)` | 🧭 `api.find(7)` | 🧭 `try api.find(id: 7)` |
| Static operation | `static version(): int32;` on `Device` | 🧭 `Device::version()` | 🧭 `Device.version()` | 🧭 `try Device.version()` |
| Static factory | `static open(): Device;` on `Device` | 🧭 `auto device = Device::open()` | 🧭 `val device = Device.open()` | 🧭 `let device = try Device.open()` |

🧪 The source frontend resolves imports, aliases and references in supplied module descriptors. It preserves documentation comments and annotation syntax. Declarations are public by default and also accept an explicit `public` modifier. Generation writes one bundle per module and accepts public declarations. A generated module cannot yet refer to declarations of another module. See [configuration](configuration.md) for the module YAML and CLI and [IDL language rules](../PROJECT.md#4-idl-language) for full semantics.

## 🛠️ Features configured outside the IDL

| Feature | Example | Caller |
| --- | --- | --- |
| External type | 🧭 A module-owned descriptor and adapter expose `Money` for `price(): Money;`. | C++ `api->price()`, Kotlin `api.price()` and Swift `try api.price()` return the configured host value. |
| Typed registry | 🧭 Register an implementation of an ordinary `Device` interface in an explicit context. | Resolve `Device` through the typed registry for the target, then call its ordinary methods. |
| Template overrides and naming | 🧭 A module selects an explicit target template or naming override for its generated API. | Call the resolved public method in the selected target. The logical IDL and ABI identity stay explicit. |

See the [external type contract](../PROJECT.md#513-external-types), [registry contract](../PROJECT.md#142-registry-api) and [template contract](../PROJECT.md#105-template-overrides).

## 🔍 Similar features with different jobs

| Pair | Distinction |
| --- | --- |
| Enum and flags | One selected value vs. a set of independent bits. |
| Optional and business result | Value presence vs. success or a declared business error. |
| List and array | A general value sequence vs. a contiguous sequence of supported scalars. |
| Bytes, view and reference | Independent bytes, scoped access to existing storage, and an owning buffer reference. |
| Callback and stream | An invocation initiated by a provider, and a sequence with a subscription and demand. |
| Async and cancellation | Deferred completion, and a separate request to stop or revoke delivery. |
| Generic and named specialization | A reusable type definition, and an explicit public name for one concrete instantiation. |
| Factory and registry | An operation that creates a reference, and lookup of a registered implementation. |
