# PolyGlue for Kotlin

PolyGlue generates Kotlin interfaces, data classes and enums for your IDL, plus a JNI bridge to the shared C layer. An Android app can call services written in C++ and can provide services that C++ calls. This page shows how to build the generated code, call and implement interfaces, use the service registry and use each IDL feature in Kotlin.

## Generate and build

Generate Kotlin for the app and C++ for the native core.

```yaml
targets:
  kotlin:
    package: com.example.demo
  cpp: {}
```

```bash
polyglue generate --config module.yaml
```

The Kotlin folder contains:

- `kotlin/`: the generated Kotlin sources, in the package you chose.
- `polyglue-kotlin.cpp`: the JNI bridge. Compile it into your native library.
- `support/kotlin/` and `support/kotlin-async/`: PolyGlue Kotlin helpers such as `ServiceRegistry` and `PolyGlueRuntimeError`.
- `support/jni/`: the JNI support library.
- `support/CMakeLists.txt`: the PolyGlue runtime.

Add the Kotlin sources to your Gradle module. Add `support/kotlin-async` and `kotlinx-coroutines-core` when the module has async operations.

```kotlin
android {
    sourceSets.named("main") {
        kotlin.directories.addAll(listOf("generated/kotlin/kotlin", "generated/kotlin/support/kotlin", "generated/kotlin/support/kotlin-async"))
    }
    externalNativeBuild {
        cmake {
            path = file("CMakeLists.txt")
        }
    }
}
```

Build one shared library with your C++ code, the JNI bridge and the PolyGlue runtime.

```cmake
add_subdirectory(generated/kotlin/support polyglue-support)
include(generated/kotlin/support/jni/jni-target.cmake)

add_library(app-native SHARED generated/kotlin/polyglue-kotlin.cpp app-core.cpp)
target_include_directories(app-native PRIVATE generated/cpp)
target_link_libraries(app-native PRIVATE PolyGlue::cpp PolyGlue::jni)
```

Load it once before you use any generated class.

```kotlin
System.loadLibrary("app-native")
```

The complete working project is [examples/android](../../examples/android). It runs on the Android emulator in CI with CheckJNI turned on.

## Get a service

The C++ core opens the PolyGlue context and selects it as the default at startup. After that, Kotlin gets services from the global registry by interface class.

```kotlin
import com.example.demo.Store
import com.example.demo.get
import polyglue.support.ServiceRegistry

ServiceRegistry.global.get(Store::class).use { store ->
    val total = store.count()
}
```

The registry functions `register`, `get` and `contains` are generated as extension functions in your package, so import them from there. Generated interfaces implement `AutoCloseable`. Close a service you got from the registry when you are done, or use `use { }`. The JVM garbage collector does not release it for you.

## Provide a service

Implement the generated interface and register it.

```idl
interface Store {
    count(): int32;
}
```

```kotlin
class MemoryStore : Store {
    override fun count(): Int = 3
}

val registration = ServiceRegistry.global.register(Store::class, MemoryStore())
```

Keep `registration` open while the service must be available. `registration.unregister()` removes it, and `registration.close()` removes it and releases the registration. Other languages can call a synchronous Kotlin service from their own threads, so make it thread-safe.

An interface with async operations also needs a `CoroutineScope`. PolyGlue runs every call in that scope.

```kotlin
val scope = CoroutineScope(Dispatchers.Main + SupervisorJob())
val registration = ServiceRegistry.global.register(Loader::class, DiskLoader(), scope)
```

[Share services between layers](../cross-layer-calls.md) shows a Kotlin media player used from C++, dynamic lookups and registration policies.

## Errors

A failure in the other language arrives as `PolyGlueRuntimeError`. Its `status` and `name` tell you what happened.

```kotlin
try {
    store.count()
} catch (failure: PolyGlueRuntimeError) {
    println(failure.name)
}
```

Throw `PolyGlueRuntimeError(status)` from your implementation to report a specific status.

## Types

| IDL | Kotlin |
| --- | --- |
| `bool` | `Boolean` |
| `int8`, `int16`, `int32`, `int64` | `Byte`, `Short`, `Int`, `Long` |
| `uint8`, `uint16`, `uint32`, `uint64` | `UByte`, `UShort`, `UInt`, `ULong` |
| `float32`, `float64` | `Float`, `Double` |
| `string` | `String` |
| `bytes` | `ByteArray` |
| `optional<T>` | `T?` |
| `array<int32>` | `IntArray`, and the matching primitive array for other types |
| `list<T>` | `List<T>` |
| record | `data class` |
| enum | `enum class` with a `rawValue` |
| flags | a value class with `or`, `and`, `xor`, `inv()` and `fromBits` |
| interface | `interface` |
| `Result<T, E>` | `PolyGlueResult<T, E>` |

## Features

The [IDL feature guide](../idl-feature-guide.md) explains each feature with the same IDL.

### Records and default values

```idl
record Settings {
    retries: int32 = 3;
    verbose: bool;
}
```

```kotlin
val settings = Settings(verbose = true)
val custom = settings.copy(retries = 5)
```

### Text and bytes

```idl
interface Files {
    read(path: string): bytes;
}
```

```kotlin
val data: ByteArray = files.read("notes.txt")
```

Text crosses as strict UTF-8. A string with an unpaired surrogate is rejected with `POLYGLUE_INVALID_ARGUMENT`.

### Enums

```idl
enum Mode { Idle = 0, Busy = 1 }
```

```kotlin
val mode = Mode.Busy
val decoded = Mode.fromRawValue(1)
```

### Flags

```idl
flags Access { Read = 1, Write = 2 }
```

```kotlin
val access = Access.Read or Access.Write
val checked = Access.fromBits(3u)
```

### Optional values

```idl
interface Catalog {
    find(key: optional<string>): optional<int32>;
}
```

```kotlin
val missing = catalog.find(null)
val found = catalog.find("apple")
```

### Arrays and lists

```idl
interface Stats {
    sum(values: array<int32>): int64;
    names(ids: list<uint64>): list<string>;
}
```

```kotlin
val total = stats.sum(intArrayOf(1, 2, 3))
val names = stats.names(listOf(1uL, 2uL))
```

Arrays of unsigned numbers use Kotlin's unsigned arrays, such as `ULongArray`, which need `@OptIn(ExperimentalUnsignedTypes::class)`.

### Async operations

```idl
interface Loader {
    async load(id: int32): string;
}
```

```kotlin
val text = loader.load(7)
```

Async operations are `suspend` functions. Cancelling the coroutine asks the other side to stop. An implementation writes a `suspend` function and runs in the scope given at registration.

```kotlin
class DiskLoader : Loader {
    override suspend fun load(id: Int): String = "item $id"
}
```

### Results

```idl
enum LoginError { InvalidCredentials = 1 }

interface Auth {
    login(user: string, password: string): Result<string, LoginError>;
}
```

```kotlin
when (val outcome = auth.login("ana", "secret")) {
    is PolyGlueResult.Success -> println(outcome.value)
    is PolyGlueResult.Failure -> println(outcome.error)
}
```

An implementation returns `PolyGlueResult.Success(token)` or `PolyGlueResult.Failure(LoginError.InvalidCredentials)`.

### Custom names

`@c.name` changes the shared C symbol and has no visible effect in Kotlin. `targets.kotlin.package` chooses the package.

## Not available yet

These IDL features stop Kotlin generation with `NATIVE_UNSUPPORTED`:

- Lists of records and enums, sets and maps
- Variants, `date`, `timestamp` and `duration`
- Constants
- Interfaces as values, inheritance and overloads
- Generic records
- Callbacks and streams
- `DataView`, `MutableDataView` and `DataRef`
- `CancellationToken`
- Imports from other modules
- `uuid`, `static` operations, `WeakRef` and `private` declarations

A desktop JVM build is planned.

## Next steps

- [Getting started](../getting-started.md)
- [Share services between layers](../cross-layer-calls.md)
- [IDL feature guide](../idl-feature-guide.md)
- Runnable example: [examples/android](../../examples/android)
