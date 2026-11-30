# Generate Objective-C bindings

The Objective-C backend emits immutable Foundation records, typed protocols and ARC adapters for synchronous boolean, integer, floating-point, enum, flags, text, bytes, scalar array and record contracts. It uses the same C ABI and support runtime as [C and C++](native-generation.md).

Set `targets.objc.module` for the Clang module name and `targets.objc.prefix` for the Objective-C public symbol prefix. The defaults derive independently from the IDL name. For `calculator` they are `Calculator` and `PolyGlueCalculator`. An explicit empty prefix emits unprefixed names. The [calculator manifest](../examples/native/module.yaml) specifies `AppCalculator` and `Calc`. Objective-C imports `AppCalculator` and uses `CalcOperands`. Swift imports the same `AppCalculator` module and uses `Operands`.

```bash
uv sync --locked
work="$PWD/build/objc"
mkdir -p "$work"
uv run --locked polyglue generate --target objc --config examples/native/module.yaml --output "$work/objc"
uv run --locked polyglue generate --target cpp --config examples/native/module.yaml --output "$work/cpp"
cmake -S examples/apple/objc -B "$work/native" -DPOLYGLUE_OBJC_BUNDLE="$work/objc" -DPOLYGLUE_CPP_BUNDLE="$work/cpp" -DCMAKE_BUILD_TYPE=Release
cmake --build "$work/native" --parallel
ctest --test-dir "$work/native" --output-on-failure
swiftc -swift-version 6 -warnings-as-errors -module-cache-path "$work/cache" -I "$work/objc/objc" -I examples/apple -Xcc "-I$work/objc/support/objc/include" -Xcc "-I$work/objc/support/c/include" examples/apple/objc/*.swift "$work/native/libobjc-bindings.a" "$work/native/libcpp-fixture.a" "$work/native/support/libpolyglue-runtime.a" -framework Foundation -lc++ -o "$work/imported"
"$work/imported"
```

The Objective-C test imports the generated module and calls a C++ provider. An application-owned C++ thread calls the registered Objective-C provider. The Swift executable uses the same module and registers a Swift implementation of its imported protocol. Both executables have run on macOS arm64 and the iOS arm64 simulator.

IDL enums become `NS_CLOSED_ENUM` with an `int32_t` raw value. Flags become `NS_OPTIONS` with a `uint32_t` mask. Swift imports the same public types as a closed enum and an `OptionSet`. Unknown values and bits fail at the call boundary, including in nested records. For example, Objective-C combines `PolyGlueModesAccessRead | PolyGlueModesAccessRemote`, and Swift forms `let access: Access = [.Read, .Remote]`. [Shared IDL](../examples/nominal/modes.idl) · [Objective-C and Swift fixtures](../examples/apple/objc/nominal) · [CI build commands](../.github/workflows/objective-c.yml)

The Swift compiler owns the raw-value initializer of an imported Objective-C enum. PolyGlue checks the actual value at the generated call boundary on every toolchain.

In your native project, enable Objective-C and Objective-C++, include the generated support CMake project and its `support/objc/objc-target.cmake`, and link `PolyGlue::objc`. Compile the generated `.mm` files with ARC and add the generated `objc/` directory to the module search path.

Binding requires an explicit native context. The returned `PolyGlueObjcProvider` owns a ticket and can explicitly close it. Connecting returns an ARC-managed proxy with a separate ticket. A ticket obtained with `retainNativeOwner:error:` requires one explicit native release. Providers must permit invocation and final release on the admitted native thread. Generated callbacks open a local autorelease pool and translate provider failures to PolyGlue status codes. The Objective-C proxy exposes those statuses as NSError.

This initial profile supports standalone Objective-C generation and its Swift importer surface. A combined product with the separate [native Swift backend](swift-generation.md), async and stream operations, and physical-device coverage remain open.

## Text and bytes

Use `NSString *` for `string` and `NSData *` for `bytes`. Swift imports them as `String` and `Data`. Text preserves the exact Unicode scalar sequence, including leading U+FEFF, decomposed characters and embedded NUL. Malformed UTF-16 in an argument reports `POLYGLUE_INVALID_ARGUMENT`. Invalid text returned by a provider reports `POLYGLUE_INVALID_DESCRIPTOR`.

Generated records snapshot mutable Foundation inputs. A payload copied from `NSData` also stays independent of the caller's original buffer. [Shared IDL](../examples/native-values/messages.idl) · [Objective-C and Swift examples](../examples/apple/objc/values) · [CI build commands](../.github/workflows/objective-c.yml)

## Optional values

IDL `optional<T>` becomes a nullable Objective-C object. Scalars, enums and flags use checked `NSNumber` boxes. Text, bytes and records use their usual object types with `nil` for absence.

```objective-c
NSString *value = nil;
NSError *error = nil;
BOOL ok = [store text:nil result:&value error:&error];
```

A `YES` status permits a `nil` result. A `NO` status reports a runtime error through the `NSError` pointer and leaves the result slot unchanged. Swift imports the method as throwing and keeps the nullable output parameter. [Options IDL](../examples/apple/objc/optional/options.idl) · [Objective-C fixture](../examples/apple/objc/optional/optional-check.m) · [Swift importer](../examples/apple/objc/optional/ImportedOptionalCheck.swift)

## Record defaults

The generated factory takes required fields without defaults as arguments. Its configuration block exposes typed properties for the remaining fields. Leaving a property alone keeps its declared default. Assigning `nil` clears an optional field.

```objective-c
PolyGlueOptionsSettings *settings = [PolyGlueOptionsSettings makeWithAccountId:7 configure:nil];
PolyGlueOptionsOptions *options = [PolyGlueOptionsOptions makeWithConfiguration:^(PolyGlueOptionsOptionsOptions *fields) {
    fields.label = nil;
}];
```

The block runs synchronously during construction. Swift imports the factory as `make` with the same field labels. The designated initializer accepts every field explicitly. [Settings and options IDL](../examples/apple/objc/optional/options.idl) · [Swift importer fixture](../examples/apple/objc/optional/ImportedOptionalCheck.swift)

## Scalar arrays

The generator provides an immutable class for each scalar array in the contract. For example, `array<uint64>` becomes `PolyGlueOptionsUInt64Array` with the fixture's configured prefix. Initialization copies the typed buffer. The wrapper exposes an element count and indexed values.

```objective-c
const uint64_t values[] = {UINT64_MAX, UINT64_C(9007199254740993)};
NSError *error = nil;
PolyGlueOptionsUInt64Array *input = [[PolyGlueOptionsUInt64Array alloc] initWithValues:values count:2 error:&error];
PolyGlueOptionsUInt64Array *output = input != nil ? [store exact:input error:&error] : nil;
if (output.count != 0) {
    uint64_t first = [output valueAtIndex:0];
    NSLog(@"%llu", (unsigned long long)first);
}
```

Boolean arrays accept a buffer of `uint8_t` values restricted to `0` and `1` and return `BOOL` values. Initialization errors are reported through `NSError`. Check the count before indexing. An index outside the count raises `NSRangeException`.

Use `nil` for an absent optional array and pass `NULL` with count zero to construct an empty one. Omitted fields use their declared defaults. Swift imports the same classes without the Objective-C prefix, such as `UInt64Array`. [Objective-C fixture](../examples/apple/objc/optional/optional-check.m) · [Swift importer](../examples/apple/objc/optional/ImportedOptionalCheck.swift)

## Lists of text and bytes

`list<string>` maps to `NSArray<NSString *> *`, and `list<bytes>` maps to `NSArray<NSData *> *`. Swift imports these as `[String]` and `[Data]`.

```objective-c
NSError *error = nil;
NSArray<NSString *> *names = [store texts:@[@"first", @"", @"first"] error:&error];
PolyGlueOptionsBatch *batch = [[PolyGlueOptionsBatch alloc] initWithNames:names blobs:@[[NSData data]]];
PolyGlueOptionsBatch *echoed = [store batch:batch error:&error];
```

Synchronous calls preserve order, duplicates, Unicode and empty elements. Record fields hold immutable copies of the list and each element. Optional lists distinguish `nil` from an empty list. Omit a field in the configuration block to keep its declared default. [IDL](../examples/apple/objc/optional/options.idl) · [Objective-C fixture](../examples/apple/objc/optional/optional-check.m) · [Swift importer](../examples/apple/objc/optional/ImportedOptionalCheck.swift)

## Scalar lists

Lists of booleans and fixed-width numbers use `NSArray<NSNumber *> *`. Use `@YES` and `@NO` for boolean elements. Integer lists check the declared range. Floating-point lists accept floating-point boxes and check finite overflow.

```objective-c
NSError *error = nil;
NSArray<NSNumber *> *input = @[@(UINT64_MAX), @(UINT64_C(9007199254740993))];
NSArray<NSNumber *> *output = [store boxes:input error:&error];
```

Swift imports these lists as `[NSNumber]`. Values preserve order, duplicate elements and exact 64-bit integers. Optional fields distinguish `nil` from an empty list. Record comparisons preserve the distinction between positive and negative zero and treat NaN values as equal. [IDL](../examples/apple/objc/optional/options.idl) · [Objective-C fixture](../examples/apple/objc/optional/optional-check.m) · [Swift importer](../examples/apple/objc/optional/ImportedOptionalCheck.swift)
