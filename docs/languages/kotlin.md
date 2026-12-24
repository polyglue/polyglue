# 🤖 PolyGlue for Kotlin

PolyGlue generates Kotlin interfaces, data classes and enums for your IDL, plus a JNI bridge to the shared C layer. An Android app can call services written in C++ and can provide services that C++ calls. This page shows how to build the generated code, call and implement interfaces, use service slots and use each IDL feature in Kotlin.

## 🛠️ Generate and Build

Generate Kotlin for the app and C++ for the native core.

📄 **YAML · Name the Kotlin Package**

```yaml
targets:
  kotlin:
    package: com.example.demo
  cpp: {}
```

💻 **Shell · Generate the Code**

```bash
polyglue generate --config module.yaml
```

The Kotlin folder contains:

- `kotlin/`: the generated Kotlin sources, in the package you chose.
- `demo-kotlin.cpp`: the JNI bridge. Compile it into your native library.
- `support/jvm/`: The PolyGlue JVM runtime in Java, such as `PolyGlueRuntimeError` and `PolyGlueData`, shared with the Java target. It builds with the Java 11 that Android uses by default.
- `support/kotlin/`: The PolyGlue Kotlin layer, such as `ServiceRegistry`, coroutines and flows, in the package `polyglue.support.kotlin`.
- `support/jni/`: the JNI support library.
- `support/CMakeLists.txt`: the PolyGlue runtime.
- `polyglue-integration.gradle`: a Gradle snippet that adds the Kotlin sources.

Apply `polyglue-integration.gradle` from your Gradle module, after the `android` block, and add the `kotlinx-coroutines-core` dependency. Service observation uses Kotlin flows, so every module needs coroutines. The snippet adds the module's Kotlin sources to the main source set, and the PolyGlue JVM runtime and Kotlin layer once per build, so you can apply the snippets of several modules. Snippets from different PolyGlue versions stop the build with an error.

🤖 **Kotlin · Point Gradle at the Native Build**

```kotlin
android {
    externalNativeBuild {
        cmake {
            path = file("CMakeLists.txt")
        }
    }
}

apply(from = "generated/kotlin/polyglue-integration.gradle")

dependencies {
    implementation("org.jetbrains.kotlinx:kotlinx-coroutines-core:1.10.2")
}
```

Build one shared library with your C++ code, the JNI bridge and the PolyGlue runtime. This is the app binary, and its name comes from the YAML: `demo_native` for the `demo` module by default, or the name you set in `project.binary` or `module.binary`. See [The App Binary](../configuration.md#-the-app-binary).

🛠️ **CMake · Build the Native Code**

```cmake
add_subdirectory(generated/kotlin/support polyglue-support)
include(generated/kotlin/support/jni/jni-target.cmake)

add_library(demo_native SHARED generated/kotlin/demo-kotlin.cpp app-core.cpp)
target_include_directories(demo_native PRIVATE generated/cpp)
target_link_libraries(demo_native PRIVATE polyglue::cpp polyglue::jni)
```

You write no loading code. The first call that needs the library loads it with `System.loadLibrary`. When the file is missing, that call and every later one throw `PolyGlueRuntimeError` with `PolyGlueStatus.MissingBinary`, and the message names the file, such as `libdemo_native.so`.

The JNI support defines `JNI_OnLoad`. If your library defines its own, turn the support's off and return `polyglue_jni_on_load(vm)` from yours, after your own setup. If your own `external` functions run before the first PolyGlue call, call `PolyGlueBinary.load()` first.

🛠️ **CMake · Turn Off the Generated Loader Hook**

```cmake
set(POLYGLUE_JNI_ON_LOAD OFF)
include(generated/kotlin/support/jni/jni-target.cmake)
```

The complete working project is [examples/android](../../examples/android). It runs on the Android emulator in CI with CheckJNI turned on.

The same sources run on a desktop JVM. Outside Android, `jni-target.cmake` finds the JDK's JNI headers with CMake's `FindJNI`, and you put the folder of the library on `java.library.path`, such as `-Djava.library.path=build/lib`. The same snippet works in a Kotlin JVM Gradle module. [examples/jvm](../../examples/jvm) builds the JNI library with CMake and runs the Kotlin checks with Gradle on Linux and Windows in CI, with `-Xcheck:jni`.

## 🔌 Create and Call C++ Objects

An interface marked `+cpp` is implemented in C++. Kotlin sees an interface it can call but not implement: passing a Kotlin object for it fails with `InvalidArgument`. A `static` factory is a function on the interface's companion object, so you create the object on the type itself, with no registration. Use it like any other Kotlin object. The garbage collector frees the C++ object when nothing refers to it anymore.

🤖 **Kotlin · Create a Greeter and Greet Someone**

```kotlin
val greeter = Greeter.create("Hello")
println(greeter.greet("Ana").text)
greeter.announce(KotlinGreetingListener(), "Bia")
```

An interface marked `+kotlin` is one that Kotlin implements. Pass your implementation as an ordinary argument, and C++ calls it back during the call. A Kotlin implementation can take and return interfaces. An object it receives is its own reference, and it may keep it as long as it needs. Returning an object hands that reference to the caller, so do not use it afterwards. This code comes from [examples/greetings](../../examples/greetings).

An interface can also sit inside a record or an optional, in arguments and results. A record you pass keeps your object alive until the call returns. Objects inside a record or optional that C++ returns are your own references, which the garbage collector frees. Async operations take and return interfaces directly, but not inside a record or optional. This code comes from [examples/subscriptions](../../examples/subscriptions).

🤖 **Kotlin · Subscribe a Reader to the News Feed**

```kotlin
val feed = NewsFeed.create()
feed.subscribe(Subscription("news", KotlinReader()), KotlinReader())
feed.latest()?.read("direct")
```

## ♻️ Release a C++ Object Now

You do not have to release anything. When your Kotlin code no longer refers to an object, the garbage collector finds it and PolyGlue releases the C++ object behind it.

The collector runs when it decides to, so that can be a little later. When an object holds something heavy, such as a camera, a file or a network connection, and you want it freed right now, call `release()`:

🤖 **Kotlin · Release a Shelter Right Away**

```kotlin
val shelter = Shelter.create()
shelter.describe(KotlinDog("rex"))
shelter.release()
```

After `release()`, a call through that object fails with `PolyGlueStatus.StaleHandle`. Calling `release()` again does nothing. Your own Kotlin implementation can override `release()` to free its own resources, as [examples/player](../../examples/player) does with Android's `MediaPlayer`.

## 🗂️ Get a Service

Every interface has one service slot for the whole app. The C++ core sets its services when it starts. After that, Kotlin gets them by interface class.

🤖 **Kotlin · Get the Store From Its Slot**

```kotlin
import com.example.demo.Store
import com.example.demo.get
import polyglue.support.kotlin.ServiceRegistry

val store = ServiceRegistry.get(Store::class)
val total = store.count()
```

The service functions `set`, `get`, `clear`, `contains`, `notify` and `observe` are generated as extension functions in your package, so import them from there. Each call goes to the implementation that is in the slot at that moment. You can call `get` before any layer sets the service. A call made while the slot is empty throws `PolyGlueRuntimeError` with the status `PolyGlueStatus.MissingService`.

## 🗂️ Provide a Service

Implement the generated interface and set it.

📄 **IDL · Describe a Store With a Count**

```idl
interface Store {
    count(): int32;
}
```

🤖 **Kotlin · Implement the Store in Memory**

```kotlin
class MemoryStore : Store {
    override fun count(): Int = 3
}

ServiceRegistry.set(Store::class, MemoryStore())
```

The last set wins. When another layer sets a `Store` later, every caller reaches that one. `ServiceRegistry.clear(Store::class)` empties the slot and never brings back an earlier implementation. `ServiceRegistry.contains(Store::class)` tells you whether the slot holds an implementation right now. Other languages can call a synchronous Kotlin service from their own threads, so make it thread-safe.

An interface with async operations also needs a `CoroutineScope`. PolyGlue runs every call in that scope.

🤖 **Kotlin · Set the Photo Loader With a Coroutine Scope**

```kotlin
val scope = CoroutineScope(Dispatchers.Main + SupervisorJob())
ServiceRegistry.set(PhotoLoader::class, DiskPhotoLoader(), scope)
```

## 🗂️ Create a Service on First Use

Name the class in the IDL, and PolyGlue creates it the first time any language calls through the empty slot. Nothing in Kotlin has to run first, so C++ can call it at startup.

📄 **IDL · Name the Kotlin Photo Loader**

```idl
@kotlin.implementation("com.example.app.DiskPhotoLoader")
interface PhotoLoader +kotlin {
    async load(path: string): bytes;
}
```

🤖 **Kotlin · Implement the Named Photo Loader**

```kotlin
class DiskPhotoLoader : PhotoLoader, CoroutineScope {
    override val coroutineContext = SupervisorJob() + Dispatchers.IO

    override suspend fun load(path: String): ByteArray = java.io.File(path).readBytes()
}
```

The class needs a constructor without arguments. An interface with async operations needs a class that is also a `CoroutineScope`, and its async operations run there. The creation happens once, on the calling thread. A `set` before the first call wins, `get` and `contains` never create, and after `clear` the class is not created again. On Android, keep the class in the app's own code, because the generated binding creates it. [Create an implementation on first use](../cross-layer-calls.md#-create-an-implementation-on-first-use) has the full rules.

## 🗂️ Observe a Service

Read a service's data through its methods. The implementation owns that data and protects it with its own lock. After the data changes, tell the observers.

🤖 **Kotlin · Tell Observers the Store Changed**

```kotlin
ServiceRegistry.notify(Store::class)
```

`observe` returns a `Flow<Unit>`. It emits once when you start collecting, so you can show the current data at once, and again after every set, clear and notify. Several changes can arrive as one emission. Cancel the collecting coroutine to stop observing.

🤖 **Kotlin · Print the Count Whenever the Store Changes**

```kotlin
scope.launch {
    ServiceRegistry.observe(Store::class).collect {
        if (ServiceRegistry.contains(Store::class)) {
            println(ServiceRegistry.get(Store::class).count())
        }
    }
}
```

[Call code across languages](../cross-layer-calls.md#-service-slots) shows services in every language, and [examples/player](../../examples/player) implements a media player with Android's `MediaPlayer` and `synchronized` that C++ controls.

## 🚨 Errors

A failure in the other language arrives as `PolyGlueRuntimeError`. Its `status` is a `PolyGlueStatus`, such as `PolyGlueStatus.MissingService`, and tells you what happened. Its `details` hold the failing operation, the phase and the safe message the other side published, and the exception message is that safe message. When a Kotlin implementation throws, the caller receives the operation it implements and the exception's message. Any exception other than `PolyGlueRuntimeError` becomes `PolyGlueStatus.ProviderFailed`.

🤖 **Kotlin · Catch a PolyGlue Error**

```kotlin
try {
    store.count()
} catch (failure: PolyGlueRuntimeError) {
    println(failure.status == PolyGlueStatus.MissingService)
}
```

Throw `PolyGlueRuntimeError(PolyGlueStatus.InvalidState)` from your implementation to report a specific status. Any other exception becomes `PolyGlueStatus.ProviderFailed`.

## 🔢 Types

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
| `set<T>` | `Set<T>` |
| `map<K, V>` | `Map<K, V>` |
| record | `data class`, or a class with the same functions that keeps its own copy of the lists, sets, maps and arrays it holds |
| enum | `enum class` with a `rawValue` |
| flags | a value class with `or`, `and`, `xor`, `inv()` and `fromBits` |
| interface | `interface` |
| `Result<T, E>` | `PolyGlueResult<T, E>` |
| variant | `sealed class` with one subclass per case |
| `date` | `java.time.LocalDate` |
| `timestamp` | `java.time.Instant` |
| `duration` | `java.time.Duration` |
| `uuid` | `java.util.UUID` |
| `Stream<T>` | `kotlinx.coroutines.flow.Flow<T>` |
| `CancellationToken` | `polyglue.support.CancellationToken` |
| generic record instance | a class named after it, such as `PageVisit`, plus a `typealias` for each `specialize` name |

## ✨ Features

The [IDL feature guide](../idl-feature-guide.md) explains each feature with the same IDL.

### 📦 Records and Default Values

📄 **IDL · Describe Settings With a Default Retry Count**

```idl
record Settings {
    retries: int32 = 3;
    verbose: bool;
}
```

🤖 **Kotlin · Create Settings and Change the Retries**

```kotlin
val settings = Settings(verbose = true)
val custom = settings.copy(retries = 5)
```

### 🔤 Text and Bytes

📄 **IDL · Describe Files That Can Be Read**

```idl
interface Files {
    read(path: string): bytes;
}
```

🤖 **Kotlin · Read a File Into Bytes**

```kotlin
val data: ByteArray = files.read("notes.txt")
```

Text crosses as strict UTF-8. A string with an unpaired surrogate is rejected with `PolyGlueStatus.InvalidArgument`.

### 🏷️ Enums

📄 **IDL · Describe Whether Someone Is Busy or Idle**

```idl
enum Availability { Idle = 0, Busy = 1 }
```

🤖 **Kotlin · Pick an Availability and Read One From a Number**

```kotlin
val availability = Availability.BUSY
val decoded = Availability.fromRawValue(1)
```

### 🚩 Flags

📄 **IDL · Describe Read and Write Sharing Rights**

```idl
flags Sharing { Read = 1, Write = 2 }
```

🤖 **Kotlin · Combine Sharing Rights and Read Them From Bits**

```kotlin
val sharing = Sharing.READ or Sharing.WRITE
val checked = Sharing.fromBits(3u)
```

### ❔ Optional Values

📄 **IDL · Describe a Catalog That May Find a Number**

```idl
interface Catalog {
    find(key: optional<string>): optional<int32>;
}
```

🤖 **Kotlin · Look Up a Missing and a Present Key**

```kotlin
val missing = catalog.find(null)
val found = catalog.find("apple")
```

### 📋 Arrays and Lists

📄 **IDL · Describe Stats That Sum Numbers and Find Names**

```idl
interface Stats {
    sum(values: array<int32>): int64;
    names(ids: list<uint64>): list<string>;
}
```

🤖 **Kotlin · Sum Numbers and Look Up Names**

```kotlin
val total = stats.sum(intArrayOf(1, 2, 3))
val names = stats.names(listOf(1uL, 2uL))
```

Arrays of unsigned numbers use Kotlin's unsigned arrays, such as `ULongArray`, which need `@OptIn(ExperimentalUnsignedTypes::class)`.

Lists can also hold enums, flags, records, optionals, inner lists and interfaces.

📄 **IDL · Describe a Canvas That Draws Points**

```idl
enum Availability { Ready = 7, Busy = -3 }
record Point { x: int32; y: int32; }

interface Canvas {
    availabilities(): list<Availability>;
    draw(points: list<Point>): int32;
    rows(): list<list<int32>>;
}
```

🤖 **Kotlin · Read the Availabilities and Draw Two Points**

```kotlin
val availabilities = canvas.availabilities()
val drawn = canvas.draw(listOf(Point(1, 2), Point(3, 4)))
```

Every list you receive is read-only. An enum or flags element that the IDL does not declare fails with `PolyGlueStatus.InvalidArgument`. A list of interfaces, or of records that hold them, works as an argument or result of a synchronous operation and inside a record, an optional or a result. A Kotlin implementation can return a reference it received, even several times, and keeps using it afterwards. A list element can hold another list of records or interfaces, such as `list<list<Visit>>`. This code comes from [examples/shelter](../../examples/shelter).

📄 **IDL · Describe a Pack of Dogs**

```idl
record Pack {
    dogs: list<Dog>;
    spare: optional<list<Dog>>;
    picked: Result<list<Dog>, Refusal>;
}

interface Walker +kotlin {
    gather(pack: Pack): Pack;
}
```

🤖 **Kotlin · Regroup a Pack in C++ and Gather One in Kotlin**

```kotlin
val dogs = listOf<Dog>(KotlinPup(), KotlinPup())
val regrouped = shelter.regroup(Pack(dogs, null, PolyGlueResult.Failure(Refusal.CLOSED)))

override fun gather(pack: Pack): Pack = Pack(listOf<Dog>(KotlinPup()) + pack.dogs, pack.dogs, PolyGlueResult.Success(pack.dogs.reversed()))
```

### 🗺️ Sets and Maps

📄 **IDL · Describe an Inventory of Tags and Groups**

```idl
interface Inventory +cpp {
    static create(): Inventory;
    tags(values: set<int32>): set<int32>;
    groups(values: map<string, set<uint64>>): map<string, set<uint64>>;
}
```

🤖 **Kotlin · Send Sets and Maps to the Inventory**

```kotlin
val inventory = Inventory.create()
val tags = inventory.tags(setOf(1, 2))
val groups = inventory.groups(mapOf("north" to setOf(1uL, 2uL)))
```

Keys can be `bool`, integers, `string` and enums. Strings compare by their exact Unicode characters, so `"\u00e9"` and `"e\u0301"` are two keys. Every set and map you receive is read-only. When native code sends the same key twice, the call fails with `PolyGlueStatus.InvalidDescriptor` instead of keeping one of them. Map values can be any type Kotlin passes, including other sets and maps and interfaces.

### 🔁 Overloads

📄 **IDL · Describe Two Ways to Find in the Inventory**

```idl
interface Inventory +cpp {
    find(id: int32): string;
    find(name: string): string;
}
```

Overloads become Kotlin overloads with the same name, also when a derived interface overloads an operation it inherits. Two overloads whose parameters become the same JVM types fail generation with `KOTLIN_NAME_COLLISION`, for example `list<int32>` and `list<string>`, which both become `java.util.List`, or `string` and `optional<string>`.

### 📌 Constants

📄 **IDL · Describe a Retry Limit and Names**

```idl
public const MaxRetries: int32 = 3;
public const Names: list<string> = ["ana", "bia"];
```

🤖 **Kotlin · Read the Retry Limit**

```kotlin
import com.example.demo.MAX_RETRIES

val limit = MAX_RETRIES
```

Constants are top-level `val`s named in `SCREAMING_SNAKE_CASE`. Java code reads them from the class named after the module, such as `ShopConstants` for the module `shop`. A list constant is read-only, and an array or `bytes` constant returns a new copy each time you read it. An `optional` constant is nullable and `null` when the IDL sets it to `null`.

### ⏳ Async Operations

📄 **IDL · Describe a Photo Loader That Loads Later**

```idl
interface PhotoLoader {
    async load(id: int32): string;
}
```

🤖 **Kotlin · Load a Photo in a Coroutine**

```kotlin
val photo = photos.load(7)
```

Async operations are `suspend` functions. Cancelling the coroutine asks the other side to stop. An implementation writes a `suspend` function and runs in the scope given to `set`. When its caller cancels, PolyGlue cancels the coroutine of the implementation, so a suspended call inside it ends with a `CancellationException`. An implementation that throws fails the call with its message, and one that runs out of its own `withTimeout` fails it with `PolyGlueStatus.DeadlineExceeded`.

🤖 **Kotlin · Implement the Photo Loader With Suspend**

```kotlin
class DiskPhotoLoader : PhotoLoader {
    override suspend fun load(id: Int): String = "photo-$id.jpg"
}
```

A `static async` operation of a C++ interface is a `suspend` function of the companion object, so you call it without an instance.

📄 **IDL · Describe a Clinic That Vaccinates Later**

```idl
interface Clinic +cpp {
    static async vaccinate(name: string, minutes: int32): string;
}
```

🤖 **Kotlin · Book a Vaccination in a Coroutine**

```kotlin
val booked = Clinic.vaccinate("rex", 3)
```

A static operation can return an interface with async operations that Kotlin only calls. `create()` returns a new C++ object, and `shared()` returns the one object the C++ code keeps.

📄 **IDL · Describe an HTTP Client**

```idl
interface HttpClient +cpp {
    static create(): HttpClient;
    static shared(): HttpClient;
    async fetch(url: string): HttpResponse;
}
```

🤖 **Kotlin · Fetch a Page With the Shared Client**

```kotlin
val response = HttpClient.shared().fetch("https://example.com")
```

[ShelterChecks.kt](../../examples/shelter/android/ShelterChecks.kt) checks `create()` and `shared()` on the C++ clinic.

### ⏳ Interfaces Inside Async Values

An async operation also takes and returns interfaces inside a list, a record, an optional, a map, a `Result` or a variant, in both directions. PolyGlue keeps each one alive until the operation ends, so you do not need to hold them. This code is based on [examples/shelter](../../examples/shelter).

📄 **IDL · Describe a Clinic and a Groomer That Pass Dogs**

```idl
record Collar {
    dog: Dog;
    tag: string;
}

interface Clinic +cpp {
    async leash(collars: list<Collar>): optional<Collar>;
}

interface Groomer +kotlin {
    async tag(collar: Collar): list<Dog>;
}
```

🤖 **Kotlin · Leash Two Dogs in a Coroutine**

```kotlin
val rex = KotlinDog("rex")
val ace = KotlinDog("ace")
val last = clinic.leash(listOf(Collar(rex, "red"), Collar(ace, "blue")))
```

🤖 **Kotlin · Tag a Collar Later With Suspend**

```kotlin
class KotlinGroomer : Groomer {
    override suspend fun tag(collar: Collar): List<Dog> = listOf(collar.dog)
}
```

### 🧾 Results

📄 **IDL · Describe a Sign-In That Can Fail**

```idl
enum LoginError { InvalidCredentials = 1 }

interface SignIn {
    login(user: string, password: string): Result<string, LoginError>;
}
```

🤖 **Kotlin · Sign In and Handle Each Answer**

```kotlin
when (val outcome = signIn.login("ana", "secret")) {
    is PolyGlueResult.Success -> println(outcome.value)
    is PolyGlueResult.Failure -> println(outcome.error)
}
```

An implementation returns `PolyGlueResult.Success("Ana")` or `PolyGlueResult.Failure(LoginError.InvalidCredentials)`.

A result can also be a parameter, a record field, a list element, an optional payload or part of an async operation's values. A `Result<void, E>` succeeds with `PolyGlueResult.Success(Unit)`.

📄 **IDL · Describe a Verdict That Holds Results**

```idl
record Verdict {
    points: Result<int32, Refusal>;
    note: Result<string, Visit>;
    history: list<Result<int32, Refusal>>;
    pending: optional<Result<void, Visit>>;
}

interface Shelter +cpp {
    review(verdict: Verdict): Verdict;
    settle(done: Result<void, Visit>): string;
}
```

🤖 **Kotlin · Review a Verdict and Settle It**

```kotlin
val verdict = Verdict(PolyGlueResult.Success(4), PolyGlueResult.Failure(Visit("ana", 3)), listOf(PolyGlueResult.Success(1), PolyGlueResult.Failure(Refusal.FULL)), null)
val reviewed = shelter.review(verdict)
val settled = shelter.settle(PolyGlueResult.Success(Unit))
```

These snippets come from the [shelter example](../../examples/shelter), where C++ reviews the verdict and a Kotlin walker receives one from C++.

### 🔀 Variants

📄 **IDL · Describe a Time Slot That Is Free or Busy**

```idl
variant Slot {
    Free;
    Busy: string;
    Booked: Meeting;
    Bell: Reminder;
}
```

🤖 **Kotlin · Send a Busy Slot and Check Its Kind**

```kotlin
when (val slot = planner.echo(Slot.Busy("lunch"))) {
    Slot.Free -> println("free")
    is Slot.Busy -> println(slot.value)
    is Slot.Booked -> println(slot.value.title)
    is Slot.Bell -> slot.value.remind(Instant.now())
}
```

A variant is a `sealed class`. A case without a payload is a `data object`, and a case with a payload holds it in `value`. A case can hold an interface, such as a Kotlin implementation that C++ calls back. A tag that the IDL does not declare fails with `PolyGlueStatus.InvalidDescriptor`.

### 📅 Dates, Instants and Durations

📄 **IDL · Describe a Calendar of Days and Times**

```idl
interface Calendar {
    nextDay(day: date): date;
    later(at: timestamp, by: duration): timestamp;
}
```

🤖 **Kotlin · Find Tomorrow and a Later Time**

```kotlin
val tomorrow = calendar.nextDay(LocalDate.of(2024, 2, 29))
val later = calendar.later(Instant.now().truncatedTo(ChronoUnit.MICROS), Duration.ofMinutes(5))
```

A `date` is a `LocalDate` from year 1 to 9999, a `timestamp` is an `Instant` in microseconds and a `duration` is a `Duration` in nanoseconds. PolyGlue never reads the device time zone. An `Instant` with nanoseconds that are not whole microseconds fails with `PolyGlueStatus.PrecisionLoss`, and a value outside the range fails with `PolyGlueStatus.InvalidArgument`.

These types use `java.time`, which Android has from API 26. `targets.kotlin.min_sdk` says the lowest API level your app runs on, and generation fails with `KOTLIN_SDK_FLOOR` when it is lower than 26 and the module uses these types.

### 📞 Callbacks

📄 **IDL · Describe a Meter That Reports Progress**

```idl
callback Progress(done: int64, total: int64): bool;

interface Meter +cpp {
    static create(): Meter;
    run(size: int64, progress: Progress): int64;
    keep(@ownership("retained") progress: Progress): void;
}
```

🤖 **Kotlin · Run the Meter While Checking the Progress**

```kotlin
val meter = Meter.create()
val done = meter.run(5) { done, total -> done < total }
meter.keep { done, _ -> done > 0 }
```

A callback is a Kotlin function type with the IDL name, so you pass a lambda. The other language may call a plain callback only during the call, a `@ownership("one-shot")` callback once and a `@ownership("retained")` callback until it lets it go.

When your Kotlin implementation receives a callback, it gets a function that calls the other language. A plain or one-shot callback works only during your method, and calling it later fails with `PolyGlueStatus.StaleHandle`. A retained callback works as long as you keep it. Drop it when you are done, and the garbage collector releases the native callback:

🤖 **Kotlin · Keep a Progress Function for Later**

```kotlin
private var held: Progress? = null

override fun hold(progress: Progress) {
    held = progress
}

override fun drop() {
    held = null
}
```

#### 🐕 Interfaces in Callbacks

A callback takes and returns interface references. A Kotlin callback may keep a reference it receives after the call. This code comes from [examples/shelter](../../examples/shelter).

📄 **IDL · Describe Callbacks That Pass Dogs**

```idl
callback Inspect(dog: Dog): bool;

callback Fetch(name: string): Dog;

interface Clinic +cpp {
    examine(name: string, inspect: Inspect): bool;
    fetchWith(fetch: Fetch): string;
}
```

🤖 **Kotlin · Inspect and Fetch Dogs**

```kotlin
var examined: Dog? = null
val healthy = clinic.examine("rex") { dog -> examined = dog; dog.bark(1) == "woof" }
val named = clinic.fetchWith { name -> KotlinDog(name) }
```

🤖 **Kotlin · Read the Dog a C++ Callback Returns**

```kotlin
override fun pick(fetch: Fetch): String = fetch("max").name(true)
```

#### ↩️ Returned Callbacks

An operation can return a callback. The caller owns it, so it may keep the function and call it later. This code comes from [examples/shelter](../../examples/shelter).

📄 **IDL · Describe a Clinic That Returns a Pacer**

```idl
callback Lap(lap: int32): bool;

interface Clinic +cpp {
    pacer(limit: int32): Lap;
}
```

🤖 **Kotlin · Return a Lap Function**

```kotlin
override fun pacer(limit: Int): Lap = { lap -> lap < limit }
```

🤖 **Kotlin · Call the Returned Pacer Later**

```kotlin
val pace = clinic.pacer(2)
val goesOn = pace(1)
```

#### ❔ Optional Callbacks

A synchronous operation can take an optional callback, which Kotlin sees as a nullable function type. Pass `null` for no callback. A present callback has the lifetime of its parameter. This code comes from [examples/shelter](../../examples/shelter).

📄 **IDL · Describe a Groomer That Takes an Optional Lap**

```idl
interface Groomer +kotlin {
    listen(laps: int32, lap: optional<Lap>): int32;
}
```

🤖 **Kotlin · Count the Laps an Optional Function Accepts**

```kotlin
override fun listen(laps: Int, lap: Lap?): Int = if (lap == null) -1 else (1..laps).count { lap(it) }
```

🤖 **Kotlin · Pass No Function, Then One**

```kotlin
val quiet = clinic.maybe(3, null)
val counted = clinic.maybe(3) { lap -> lap != 2 }
```

#### 🪆 Callbacks That Take Callbacks

A callback can take a callback or return one. A callback it receives lasts for that call, and a callback it returns belongs to the caller.

📄 **IDL · Describe a Course and a Coach**

```idl
callback Lap(lap: int32): bool;
callback Course(laps: int32, lap: Lap): int32;
callback Coach(limit: int32): Lap;

interface Groomer +kotlin {
    course(laps: int32, course: Course): int32;
    coach(coach: Coach): string;
}
```

🤖 **Kotlin · Hand the Course a Lap Function**

```kotlin
override fun course(laps: Int, course: Course): Int = course(laps) { lap -> lap % 2 == 1 }

override fun coach(coach: Coach): String {
    val lap = coach(3)
    return "${lap(1)},${lap(3)}"
}
```

🤖 **Kotlin · Pass a Course and a Coach**

```kotlin
val counted = clinic.course(3) { laps, lap -> (1..laps).count { lap(it) } }
val answers = clinic.coach { limit -> { lap -> lap < limit } }
```

#### 🧺 Callbacks in Values

A record, a list, an optional value or a `Result` can hold callbacks, also in async operations. Whoever reads such a value owns its callbacks, so it may keep them and call them later. A record that holds a callback compares its callbacks by identity.

📄 **IDL · Describe a Walk That Holds Lap Callbacks**

```idl
callback Lap(lap: int32): bool;

record Walk {
    name: string;
    lap: Lap;
    spare: optional<Lap>;
}

interface Groomer +kotlin {
    route(limit: int32): Walk;
    follow(walk: Walk): bool;
    refollow(lap: int32): bool;
    limits(count: int32): list<Lap>;
    attempt(limit: int32): Result<Lap, Refusal>;
}
```

🤖 **Kotlin · Return and Keep Lap Functions Inside Values**

```kotlin
private var followed: Walk? = null

override fun route(limit: Int): Walk = Walk("kotlin", { lap -> lap < limit }, { lap -> lap == 1 })

override fun follow(walk: Walk): Boolean {
    followed = walk
    return walk.lap(1)
}

override fun refollow(lap: Int): Boolean = followed?.lap?.invoke(lap) ?: false

override fun limits(count: Int): List<Lap> = (1..count).map { limit -> { lap: Int -> lap < limit } }

override fun attempt(limit: Int): PolyGlueResult<Lap, Refusal> = if (limit > 0) PolyGlueResult.Success<Lap>({ lap -> lap < limit }) else PolyGlueResult.Failure(Refusal.CLOSED)
```

🤖 **Kotlin · Pass a Walk and Call the Callbacks a Value Holds**

```kotlin
clinic.walk(Walk("walk", { lap -> lap < 3 }, null))
val route = clinic.route(2)
val goesOn = route.lap(1)
val limits = clinic.limits(2)
val attempted = clinic.attempt(2)
```

A variant case and a map value hold callbacks the same way, and their reader owns them.

📄 **IDL · Describe a Stride and a Board of Lap Callbacks**

```idl
variant Stride {
    Steady: int32;
    Paced: Lap;
}

interface Groomer +kotlin {
    strideOf(limit: int32): Stride;
    boards(count: int32): map<int32, Lap>;
}
```

🤖 **Kotlin · Return Lap Functions in a Variant and a Map**

```kotlin
override fun strideOf(limit: Int): Stride = Stride.Paced { lap -> lap < limit }

override fun boards(count: Int): Map<Int, Lap> = (1..count).associateWith { limit -> { lap: Int -> lap < limit } }
```

🤖 **Kotlin · Call the Lap Callbacks a Variant and a Map Hold**

```kotlin
val stride = clinic.strideOf(2)
val goesOn = stride is Stride.Paced && stride.value(1)
val boards = clinic.boards(2)
val firstGoesOn = boards[2]?.invoke(1) == true
```

#### 🔁 Callbacks in Async Operations

An async operation takes callbacks too. The operation keeps a plain callback until the implementation finishes the operation, so the implementation may call it from another thread meanwhile, and a call after that fails with `PolyGlueStatus.StaleHandle`. A one-shot callback works once until the operation completes. An async operation also takes optional callbacks and completes with a callback that the caller owns. This code comes from [examples/shelter](../../examples/shelter).

📄 **IDL · Describe a Walk That Reports Each Lap**

```idl
callback Lap(lap: int32): bool;

interface Clinic +cpp {
    async walk(laps: int32, lap: Lap): int32;
}

interface Groomer +kotlin {
    async stroll(laps: int32, lap: Lap): int32;
}
```

🤖 **Kotlin · Walk While Counting the Laps**

```kotlin
val walked = clinic.walk(4) { lap -> lap < 3 }
```

🤖 **Kotlin · Report Each Lap From a Coroutine**

```kotlin
override suspend fun stroll(laps: Int, lap: Lap): Int {
    var walked = 0

    while (walked < laps && lap(walked + 1)) {
        delay(1)
        walked++
    }

    return walked
}
```

📄 **IDL · Describe a Pace That Arrives Later**

```idl
interface Clinic +cpp {
    async pacing(limit: int32): Lap;
}
```

🤖 **Kotlin · Keep the Lap Function**

```kotlin
val pacing = clinic.pacing(2)
println(pacing(1))
```

🤖 **Kotlin · Complete With a Lap Function**

```kotlin
override suspend fun pacing(limit: Int): Lap {
    delay(1)
    return pacer(limit)
}
```

### 📥 Modules That Import Other Modules

📄 **IDL · Describe a Kitchen That Uses the Pantry Module**

```idl
import pantry.{Item, Scale};

interface Kitchen +cpp {
    weigh(scale: Scale, item: Item): int32;
}
```

The generated Kotlin of `kitchen` uses `Item` and `Scale` from the package of the `pantry` module, so both modules share one Kotlin type. Generate each module on its own and compile both into the same Gradle module. Set `targets.kotlin.include_prefix` in the imported module, so the native code of the importing module can include its header from `include/<prefix>`. A runnable example is in [examples/linked-modules](../../examples/linked-modules).

### ☕ Share Models With Java

One module can declare both the `java` and the `kotlin` target, and one app can use both bindings. Java then declares the records, enums, flags and variants, and the Kotlin bindings use those Java classes, so a value made in Java passes to Kotlin as it is. Kotlin still declares its own interfaces, in the Java package plus `.kotlin`.

📄 **IDL · Describe a Cart Shared by Java and Kotlin**

```idl
enum Size {
    Small = 1,
    Large = 2,
}

record Item {
    name: string;
    count: uint32;
    size: Size;
}

record Basket {
    items: list<Item>;
}

interface Cart +cpp {
    static create(): Cart;
    add(item: Item): Basket;
    async checkout(): Item;
}
```

⚙️ **YAML · Declare Both JVM Targets**

```yaml
targets:
  cpp: {namespace: app::shop}
  java: {package: polyglue.example.shop}
  kotlin: {}
```

☕ **Java · Add an Item**

```java
Cart cart = Cart.create();
Item ice = new Item("ice", 7, Size.LARGE);
Basket basket = cart.add(ice);
```

🟣 **Kotlin · Add the Same Kind of Item**

```kotlin
import polyglue.example.shop.Basket
import polyglue.example.shop.Item
import polyglue.example.shop.Size
import polyglue.example.shop.kotlin.Cart

val cart = Cart.create()
val basket: Basket = cart.add(Item("bread", 2, Size.SMALL))
val largest: Item = cart.checkout()
```

In Kotlin, `Item` is the Java record, so its fields read as `item.name()` and its unsigned fields are `int` values. Enums and flags are the Java types, whose numbers come from `rawValue()`. Compile the generated `java` folder, the `support/java` folder of the Java bundle and the Kotlin bundle into the same Gradle module, and link both glue files into the app binary. A runnable example is in [examples/paired](../../examples/paired).

Set `targets.kotlin.model_source: kotlin` when the Java and Kotlin bindings of a module run in separate apps, so each declares its own models. The Java and Kotlin packages must differ, and generation fails with `JVM_PACKAGE_CONFLICT` when they are the same.

### 🧬 Inheritance

A derived IDL interface is a Kotlin interface that extends its base, so a `Dog` is also an `Animal` and a `Resident`. Kotlin calls every inherited operation on a C++ object, and C++ calls them on a Kotlin object.

🤖 **Kotlin · Admit a Resident and Treat It as a Dog**

```kotlin
val resident = shelter.admit("fido", true)
Dog.cast(resident)?.bark(2)
```

`Dog.cast` returns the same implementation as a `Dog`, or `null` when it does not offer that interface. A cast of a C++ object holds its own reference, which the garbage collector frees. Passing a C++ object as one of its base interfaces lends its own reference, and passing a Kotlin object binds it through the most derived interface it implements, so C++ can cast it back. Kotlin can implement a derived interface only when it can also implement every interface the derived one inherits.

The base can also come from a module you import, such as a kitchen `TareScale` that inherits the pantry `Scale`. A derived interface binds a Kotlin object as itself through `polyglueProvide`, which generated code calls, so the object keeps its derived view even when the pantry module passes or stores it. This code comes from [LinkedModulesChecks.kt](../../examples/linked-modules/android/LinkedModulesChecks.kt).

🤖 **Kotlin · Read the Tare Scale Stored as the Pantry Scale**

```kotlin
ServiceRegistry.set(Scale::class, KotlinTareScale())
val tare = TareScale.cast(ServiceRegistry.get(Scale::class))?.tare()
```

#### 🧬 Inherit an Interface with Async Operations

An interface that inherits an async operation is async too, and its base may be async or synchronous.

📄 **IDL · Describe a Night Feeder That Is Also a Feeder**

```idl
interface Feeder +cpp +kotlin {
    async feed(grams: int32): int32;
}

interface NightFeeder : Feeder +cpp +kotlin {
    async lamp(): string;
    shift(): int32;
}
```

🤖 **Kotlin · Implement a Night Feeder**

```kotlin
internal class KotlinNightFeeder : NightFeeder {
    override suspend fun feed(grams: Int): Int = grams * 3

    override suspend fun lamp(): String = "lit"

    override fun shift(): Int = 2
}
```

🤖 **Kotlin · Store a Night Feeder as the Feeder and Cast It Back**

```kotlin
ServiceRegistry.set(Feeder::class, KotlinNightFeeder(), CoroutineScope(Dispatchers.Default))
val feeder = ServiceRegistry.get(Feeder::class)
val grams = feeder.feed(4)
val lamp = NightFeeder.cast(feeder)?.lamp()
```

The stored night feeder runs its async operations in the scope the service set gives. A night feeder stored in the slot of a synchronous base, or passed as an argument, runs them on `Dispatchers.Default`. [FeederChecks.kt](../../examples/shelter/app/FeederChecks.kt) also checks a C++ night feeder and an `Aviary` that inherits the synchronous `Resident`.

### 🧪 Generic Records

Each concrete instance of a generic record is its own Kotlin class, named after it like the C name, such as `PageVisit` for `Page<Visit>` and `PageString` for `Page<string>`. A `specialize Page<Visit> as VisitPage;` adds `typealias VisitPage = PageVisit`. An importing module uses the instances its dependency owns, and it can create its own instances of the dependency's generic record, such as `TallyPortion` for `Tally<Portion>`.

### 🛑 Cancellation Tokens

A `CancellationToken` parameter takes a `polyglue.support.CancellationToken`. A `CancellationSource` owns the right to cancel: create a token with `token()` and cancel once with `cancel()`.

🤖 **Kotlin · Cancel a Checkup With a Cancellation Source**

```kotlin
val source = CancellationSource()
val token = source.token()
clinic.checkup("rex", token)
source.cancel()
```

The garbage collector frees a source and a token when nothing refers to them. A call that uses a token keeps it until the call returns. `release()` frees one at once, a second call does nothing and a later use throws `PolyGlueStatus.StaleHandle`. Releasing a source never cancels, and its tokens keep observing it.

A token passed to C++ grants no cancel authority. A call with a token that is already cancelled never enters the implementation and throws `PolyGlueStatus.Cancelled`, and cancelling while an async call waits ends it the same way. A Kotlin implementation receives the token lent for its call and checks `isCancelled`, and `retain()` keeps observing after the call. In an async operation the token stays valid until the operation completes. Cancelling it also cancels the coroutine, so an implementation that keeps reading the token after a suspension does so in a `NonCancellable` section. This code comes from [examples/shelter](../../examples/shelter).

🤖 **Kotlin · Rest Until the Caller Cancels**

```kotlin
override suspend fun rest(token: CancellationToken): Boolean {
    withContext(NonCancellable) {
        while (!token.isCancelled) {
            delay(1)
        }
    }

    return true
}
```

### 🌊 Streams

A synchronous operation that returns `Stream<T>` returns a `Flow<T>`. Collect it once: each item is requested only after the previous one reached the collector, a collector that stops early, such as with `take(2)`, cancels the producer, and an end with a failure throws a `PolyGlueRuntimeError` with its status and the producer's message. A flow you never collect releases its stream when the garbage collector frees it, and the producer then stops.

🤖 **Kotlin · Collect Walks From a Stream**

```kotlin
val walks = shelter.walks(5).toList()
val firstTwo = shelter.walks(1_000).take(2).toList()
```

A Kotlin implementation returns any `Flow<T>`. PolyGlue collects it on the default dispatcher and offers each item only when the reader asks for one. When the reader cancels, the flow stops with a cancellation at once, also while it waits for its next item, and a flow that throws ends the stream with its status and passes its message to the reader. This code comes from [examples/shelter](../../examples/shelter).

🤖 **Kotlin · Send Visits as a Stream**

```kotlin
override fun visits(count: Int): Flow<Visit> = flow {
    for (index in 1..count) {
        emit(Visit("walk $index", index))
    }
}
```

An `async` operation that returns `Stream<T>` is a `suspend` function that returns a `Flow<T>`. Await it, then collect the flow the same way.

🤖 **Kotlin · Collect Rounds From an Async Stream**

```kotlin
val rounds = clinic.rounds(3).toList()
```

A stream can also carry interface references and `PolyGlueData` buffers in both directions, directly or inside a record, an optional, a list, a map, a `Result` or a variant. Each item holds its own references. An async operation that returns a stream is a `suspend` function that returns the `Flow`.

📄 **IDL · Stream Proofs in Both Directions**

```idl
interface Groomer +kotlin {
    async proofs(count: int32): Stream<Proof>;
}

interface Clinic +cpp {
    async prints(count: int32): Stream<Proof>;
}
```

🤖 **Kotlin · Stream New Proofs to C++**

```kotlin
override suspend fun proofs(count: Int): Flow<Proof> = flow {
    for (index in 0 until count) {
        emit(Proof(PolyGlueData.copyOf(byteArrayOf(index.toByte(), 7)), "proof $index"))
    }
}
```

🤖 **Kotlin · Read the Proofs C++ Streams**

```kotlin
val prints = clinic.prints(2).toList()
```

### ✏️ Custom Names

`@c.name` changes the shared C symbol and has no visible effect in Kotlin. `targets.kotlin.package` chooses the package.

Your types can reuse the names of PolyGlue support types, such as `ServiceRegistry` or `PolyGlueProvider`, because generated code names those by their full package. Only `PolyGlueRuntimeError` and, when the module has constants, the constants class such as `ShopConstants` are taken in your package. When a type of yours already has the name of an internal helper, such as `StoreBinding`, the helper takes another name.

### 🪶 Weak References

`WeakRef<T>` names an implementation without keeping it alive. It becomes `PolyGlueWeakRef<T>`, and `lock()` returns the implementation while some owner still holds it, or `null` after the last owner has gone. A weak reference crosses as a parameter, a result, a record field, an optional value, a list element, a map value and a `Result` value of a synchronous operation, in both directions. This code comes from [examples/shelter](../../examples/shelter).

📄 **IDL · Remember a Resident Weakly**

```idl
interface Shelter +cpp {
    static create(): Shelter;
    admit(name: string, dog: bool): Resident;
    remember(resident: WeakRef<Resident>): void;
    recall(): WeakRef<Resident>;
}

interface Retoucher +kotlin {
    notice(resident: WeakRef<Resident>): WeakRef<Resident>;
}
```

🟦 **C++ · Keep a Weak Resident**

```cpp
void remember(polyglue::WeakRef<Resident> resident) override {
    storedRemembered = std::move(resident);
}

polyglue::WeakRef<Resident> recall() override {
    return storedRemembered;
}
```

🤖 **Kotlin · Hand C++ a Weak Resident**

```kotlin
val resident = shelter.admit("rex", false)
val weak = resident.toWeakRef()
shelter.remember(weak)
val name = shelter.recall().lock()?.name()
```

🤖 **Kotlin · Receive and Return a Weak Resident in an Implementation**

```kotlin
private var noticed: PolyGlueWeakRef<Resident>? = null

override fun notice(resident: PolyGlueWeakRef<Resident>): PolyGlueWeakRef<Resident> {
    noticed = resident
    return resident
}
```

`toWeakRef()` weakens a reference that another language implements, such as the resident C++ returned. Weakening a Kotlin implementation fails with `PolyGlueStatus.InvalidArgument`, because it has no native owner to weaken. The object `lock()` returns is a strong reference, so the implementation stays alive until the collector frees it or you call its `release()`. The weak reference has its own `release()`, which frees the weak ticket at once and never affects the implementation.

A record field or an optional value holds a weak reference the same way, and an absent optional is `null`.

📄 **IDL · Hold a Weak Resident in a Record**

```idl
record Sighting {
    name: string;
    target: WeakRef<Resident>;
    backup: optional<WeakRef<Resident>>;
}

interface Shelter +cpp {
    resight(sighting: Sighting): Sighting;
}

interface Retoucher +kotlin {
    pickSighted(sighting: Sighting): WeakRef<Resident>;
    redirect(resident: WeakRef<Resident>, sighting: Sighting): Sighting;
}
```

🤖 **Kotlin · Pass a Weak Resident Inside a Record**

```kotlin
val spare = shelter.admit("bo", false)
val backup = spare.toWeakRef()
val sighted = shelter.resight(Sighting("door", weak, backup))
val name = sighted.target.lock()?.name()
```

🤖 **Kotlin · Receive and Return Records That Hold Weak References**

```kotlin
override fun pickSighted(sighting: Sighting): PolyGlueWeakRef<Resident> = sighting.backup ?: sighting.target

override fun redirect(resident: PolyGlueWeakRef<Resident>, sighting: Sighting): Sighting = Sighting("${sighting.name} redirected", resident, sighting.target)
```

Lists, maps and results hold weak references too, and each one stays weak.

📄 **IDL · Line Up Residents Weakly**

```idl
interface Retoucher +kotlin {
    line(residents: list<WeakRef<Resident>>): list<WeakRef<Resident>>;
    rooms(rooms: map<string, WeakRef<Resident>>): map<string, WeakRef<Resident>>;
    first(residents: list<WeakRef<Resident>>): Result<WeakRef<Resident>, string>;
}

interface Shelter +cpp {
    occupant(rooms: map<string, WeakRef<Resident>>, room: string): Result<WeakRef<Resident>, string>;
}
```

🤖 **Kotlin · Find the Resident of a Room**

```kotlin
val occupant = shelter.occupant(mapOf("attic" to weak), "attic")

if (occupant is PolyGlueResult.Success) {
    val name = occupant.value.lock()?.name()
}
```

🤖 **Kotlin · Receive and Return Lists, Maps and Results of Weak References**

```kotlin
override fun line(residents: List<PolyGlueWeakRef<Resident>>): List<PolyGlueWeakRef<Resident>> = residents.reversed()

override fun rooms(rooms: Map<String, PolyGlueWeakRef<Resident>>): Map<String, PolyGlueWeakRef<Resident>> = rooms.filterKeys { it.first() in "aeiou" }

override fun first(residents: List<PolyGlueWeakRef<Resident>>): PolyGlueResult<PolyGlueWeakRef<Resident>, String> = residents.firstOrNull()?.let { PolyGlueResult.Success(it) } ?: PolyGlueResult.Failure("nobody")
```

A record field holds lists, maps and results of weak references the same way.

📄 **IDL · Group Residents Weakly in a Record**

```idl
record Crowd {
    members: list<WeakRef<Resident>>;
    rooms: map<string, WeakRef<Resident>>;
    lead: Result<WeakRef<Resident>, string>;
}
```

🤖 **Kotlin · Regroup a Crowd**

```kotlin
val crowd = Crowd(listOf(weak, backup), mapOf("attic" to weak), PolyGlueResult.Success(backup))
val regrouped = shelter.regroup(crowd)
val first = regrouped.members.first().lock()?.name()
```

Async operations pass weak references the same way, directly and inside records, in both directions.

📄 **IDL · Await Weak Residents**

```idl
interface Clinic +cpp {
    async noticeLater(resident: WeakRef<Resident>): WeakRef<Resident>;
    async regroupLater(lead: WeakRef<Resident>, crowd: Crowd): Crowd;
}

interface Retoucher +kotlin {
    async regroupLater(lead: WeakRef<Resident>, crowd: Crowd): Crowd;
}
```

🤖 **Kotlin · Regroup a Crowd Later**

```kotlin
override suspend fun regroupLater(lead: PolyGlueWeakRef<Resident>, crowd: Crowd): Crowd {
    delay(1)
    return crowd.copy(members = crowd.members.reversed(), lead = PolyGlueResult.Success(lead))
}
```

🤖 **Kotlin · Await Weak Residents**

```kotlin
val clinic = Clinic.create()
val noticed = clinic.noticeLater(weak)
val regrouped = clinic.regroupLater(weak, crowd)
```

Streams pass weak references the same way, as items and inside the records they stream, in both directions.

📄 **IDL · Stream Weak Residents**

```idl
interface Clinic +cpp {
    members(crowd: Crowd): Stream<WeakRef<Resident>>;
}

interface Retoucher +kotlin {
    members(crowd: Crowd): Stream<WeakRef<Resident>>;
}
```

🤖 **Kotlin · Stream the Members**

```kotlin
override fun members(crowd: Crowd): Flow<PolyGlueWeakRef<Resident>> = crowd.members.asFlow()
```

🤖 **Kotlin · Read Weak Residents**

```kotlin
val members = clinic.members(crowd).toList()
```

## 🧱 Buffers

A `DataRef` is a `polyglue.support.PolyGlueData`, which owns shared native bytes. A `DataView` or `MutableDataView` parameter also takes a `PolyGlueData`. The JNI glue lends its storage to native code under a scoped lease for the call, so native code reads or writes the bytes in place and nothing is copied. A `ByteArray` lives on the movable JVM heap, so it enters only through `PolyGlueData.copyOf(bytes)` and leaves only through `toByteArray()`, and the runtime counts each copy.

🤖 **Kotlin · Process Pixels in Shared Data**

```kotlin
val owner = PolyGlueData.copyOf(pixels)
processor.processInPlace(layout, owner)
val gray = owner.toByteArray()
```

The garbage collector frees a `PolyGlueData` when nothing refers to it, and a call that uses it keeps it until the call returns. `release()` frees it at once, which is worth it for large storage you are done with. A second call does nothing, and a later use throws `PolyGlueStatus.StaleHandle`. Storage lives while any reference, slice or native owner still refers to it.

A mutable view needs the only reference to its storage, so a slice or a second reference makes the call fail with `InvalidState` until the collector or `release()` frees it. `PolyGlueData.copyCount()` reports the copies the runtime made, which [examples/camera](../../examples/camera) checks exactly on the desktop JVM with CheckJNI.

A Kotlin implementation receives buffers too. A `DataView` or `MutableDataView` is a `PolyGlueData` that lives only for the call: read it with `toByteArray()` or change it with `write(bytes)` there, because any use after the call returns throws `PolyGlueStatus.StaleHandle`. A `DataRef` it receives is its own reference, so it can keep it. A `PolyGlueData` it returns goes to C++ without a copy. A `DataRef` inside a record, an optional, a list, a map value or a `Result` follows the same rules in both directions, so the implementation may keep the one it receives. A Kotlin lambda passed as a callback receives buffers the same way.

📄 **IDL · Describe a Retoucher Written in Kotlin**

```idl
interface Retoucher +kotlin {
    measure(photo: DataView): uint32;
    brighten(photo: MutableDataView): void;
    pin(photo: DataRef): void;
    print(size: int32): DataRef;
}
```

🤖 **Kotlin · Retouch the Photo C++ Lends**

```kotlin
internal class KotlinRetoucher : Retoucher {
    var pinned: PolyGlueData? = null
        private set

    override fun measure(photo: PolyGlueData): UInt = photo.toByteArray().sumOf { it.toUByte().toUInt() }

    override fun brighten(photo: PolyGlueData) {
        photo.write(photo.toByteArray().map { (it + 10).toByte() }.toByteArray())
    }

    override fun pin(photo: PolyGlueData) {
        pinned = photo
    }

    override fun print(size: Int): PolyGlueData {
        val printed = PolyGlueData.allocate(size.toLong())
        printed.write(ByteArray(size) { (7 + it).toByte() })
        return printed
    }
}
```

This comes from [KotlinRetoucher.kt](../../examples/shelter/app/KotlinRetoucher.kt), which runs on the desktop JVM and on Android.

An async operation takes and returns a `DataRef` too, in both directions. The operation keeps its own reference until it completes, so a `suspend` implementation can read it after a delay.

📄 **IDL · Rinse a Photo Asynchronously**

```idl
interface Groomer +kotlin {
    async rinse(photo: DataRef): DataRef;
}
```

🤖 **Kotlin · Rinse the Photo C++ Passes**

```kotlin
override suspend fun rinse(photo: PolyGlueData): PolyGlueData {
    delay(1)
    return PolyGlueData.copyOf(photo.toByteArray().map { (it + 1).toByte() }.toByteArray())
}
```

🤖 **Kotlin · Develop a Photo in C++**

```kotlin
val developed = clinic.develop(PolyGlueData.copyOf(byteArrayOf(1, 2, 3)))
```

A `DataRef` also crosses inside the records, lists and optionals of an async operation, in both directions. The operation keeps every one of them until it ends, so an implementation may keep them too.

📄 **IDL · Mount Proofs Asynchronously**

```idl
record Proof {
    photo: DataRef;
    caption: string;
}

interface Groomer +kotlin {
    async mount(proofs: list<Proof>): optional<Proof>;
}

interface Clinic +cpp {
    async album(proof: Proof): list<Proof>;
}
```

🤖 **Kotlin · Mount the Proofs C++ Passes**

```kotlin
override suspend fun mount(proofs: List<Proof>): Proof? {
    delay(1)
    return proofs.lastOrNull()?.let { Proof(it.photo, "${it.caption} mounted") }
}
```

🤖 **Kotlin · Build an Album in C++**

```kotlin
val album = clinic.album(Proof(PolyGlueData.copyOf(byteArrayOf(4, 5, 6)), "noon"))
```

## 🚀 Next Steps

- [Getting started](../getting-started.md)
- [Call code across languages](../cross-layer-calls.md)
- [IDL feature guide](../idl-feature-guide.md)
- Runnable example: [examples/android](../../examples/android)
