# 🤖 PolyGlue for Kotlin

PolyGlue generates Kotlin interfaces, data classes and enums for your IDL, plus the JNI bridge that connects them to C++. An Android app can call services written in C++ and can provide services that C++ calls. This page shows how to build the generated code, call and implement interfaces, use service slots and use each IDL feature in Kotlin.

## 📱 Android Versions

The generated Kotlin works from Android 5.0, which is API 21. PolyGlue sets no `minSdk`, so your app keeps its own. The generated code is the same for every Android version.

| What your IDL uses | What the app needs |
| --- | --- |
| No dates or times | `minSdk` 21 or higher, and nothing else |
| `date`, `time`, `timestamp` or `duration` | `minSdk` 26 or higher, or 21 to 25 with [desugaring turned on](#-dates-instants-and-durations) |

Desugaring is a feature of the Android build tools. It puts newer Java classes inside your app, so they also work on older devices.

## 🛠️ Generate and Build

Generate Kotlin for the app and C++ for the native core.

📄 **YAML · Name the Kotlin Package**

```yaml
targets:
  kotlin:
    package: com.example.demo
  cpp: {}
```

💻 **Shell · Write the Support and the Code**

```bash
polyglue support --config module.yaml
polyglue generate --config module.yaml
```

📁 **Files · The Generated Code and the Support**

```text
generated/
  cpp/demo/            The C++ headers your C++ code implements
  bridge/              The JNI bridge, in C++
  kotlin/              Kotlin code, in the package you chose
  support/             The PolyGlue support, one copy for the app
    kotlin/            ServiceRegistry, coroutines and flows, in Kotlin
    jvm/               The JVM runtime, in Java
    jni/  core/  c/  cpp/  cmake/
```

Your build does two things: Gradle compiles the Kotlin code, and CMake builds the native library.

### 🐘 Compile the Kotlin Code

Add `generated/kotlin` and `generated/support/kotlin` to the Kotlin folders, and `generated/support/jvm` to the Java folders. Kotlin needs the `jvm` folder too, because it holds the JNI runtime. The support uses coroutines, so add `kotlinx-coroutines-core`. The Android tools use an older CMake by default, and the `CMakeLists.txt` below asks for 3.25, so name a newer version.

🤖 **Kotlin · Point Gradle at the Generated Code**

```kotlin
android {
    externalNativeBuild {
        cmake {
            path = file("CMakeLists.txt")
            version = "4.1.2"
        }
    }

    sourceSets.named("main") {
        kotlin.directories.addAll(listOf("generated/kotlin", "generated/support/kotlin"))
        java.directories.add("generated/support/jvm")
    }
}

dependencies {
    implementation("org.jetbrains.kotlinx:kotlinx-coroutines-core:1.11.0")
}
```

An app with several modules adds the `kotlin` folder of each module and the support once. [Android](../build-integration.md#-android) has the complete build file with several modules, and [JVM](../build-integration.md#-jvm) has the one of a desktop or server app.

### 🔨 Build the Native Library

Build one shared library with your C++ code, the JNI bridge and the PolyGlue runtime. This is the app binary, and its name comes from the YAML: `demo` for the `demo` module by default, or the name you set in `project.binary` or `module.binary`. See [The App Binary](../configuration.md#-the-app-binary).

🛠️ **CMake · Build the Native Code**

```cmake
cmake_minimum_required(VERSION 3.25)
project(demo LANGUAGES C CXX)

include(generated/support/cmake/polyglue.cmake)

add_library(demo SHARED app-core.cpp)
polyglue_add_module(demo generated LANGUAGES cpp kotlin)
```

`polyglue_add_module` adds the C++ code and the JNI bridge of the module, its header folders and the support they need. Your C++ code includes the header of each declaration it uses, such as `#include <demo/Store.hpp>`. [CMake](../build-integration.md#-cmake) explains the function and lists what another build system compiles.

The JNI support defines `JNI_OnLoad`. If your library defines its own, turn the support's off and return `polyglue_jni_on_load(vm)` from yours, after your own setup.

🛠️ **CMake · Turn Off the JNI Loader Hook of the Support**

```cmake
set(POLYGLUE_JNI_ON_LOAD OFF)
polyglue_add_module(demo generated LANGUAGES cpp kotlin)
```

### 📦 Load the Library

Your app loads its library, as with any other JNI library. Load it once, before the first call to generated code and before `ServiceRegistry`, `PolyGlueData` or a parcel, which use the library too. On Android, the `Application` class is a good place, because Android creates it before any activity:

🤖 **Kotlin · Load the Library When the Android App Starts**

```kotlin
import android.app.Application

class DemoApplication : Application() {
    companion object {
        init {
            System.loadLibrary("demo")
        }
    }
}
```

Name the class in `android:name` of the `application` element of your manifest. On a desktop JVM, call it in the first line of `main`:

🤖 **Kotlin · Load the Library in a Desktop App**

```kotlin
fun main() {
    System.loadLibrary("demo")
}
```

- 🏷️ **Use the name you built.** `System.loadLibrary("demo")` opens `libdemo.so` on Android and Linux, `libdemo.dylib` on macOS and `demo.dll` on Windows.
- 🧩 **Load from a class of your app.** Native code finds the generated classes through the class loader of the class that loads the library.
- 🎯 **Load it from Kotlin also when Dart opens it.** In a Flutter app, the library that Dart opened does not know the JVM until Kotlin or Java loads it.
- 🚫 **A missing file or a call before the load throws `UnsatisfiedLinkError`.** [Troubleshooting](../troubleshooting.md#-kotlin-or-java-throws-unsatisfiedlinkerror) explains both. It is an `Error` and not an `Exception`, so `catch (error: Exception)` does not see it.

The complete working project is [examples/android](../../examples/android). It runs on the Android emulator in CI with CheckJNI turned on.

The same code runs on a desktop JVM. There, CMake finds the JNI headers of the JDK, and you put the folder of the library on `java.library.path`, such as `-Djava.library.path=build/lib`. [examples/jvm](../../examples/jvm) builds the JNI library with CMake and runs the Kotlin checks with Gradle on Linux and Windows in CI, with `-Xcheck:jni`.

### 📉 Shrink the App With R8

R8 removes and renames classes that no Kotlin or Java code uses. Native code creates and reads the generated classes by name, which R8 cannot see, so a release build with `isMinifyEnabled = true` needs these rules. Replace `com.acme.shop` with the package of your module, and repeat that rule for each package.

🛡️ **R8 · Keep What Native Code Finds by Name**

```proguard
# Native code creates and reads the values of the generated code and calls its functions by name.
-keep,includedescriptorclasses class polyglue.support.** { *; }
-keep,includedescriptorclasses class com.acme.shop.** { *; }

# Kotlin gives native code Unit, its unsigned numbers and its functions. An app with only Java bindings leaves these two out.
-keep class kotlin.U* { *; }
-keep class kotlin.jvm.functions.Function* { *; }
```

R8 still shrinks and renames everything else, such as your own classes and adapters. When a rule is missing, the first call that needs the class fails with `PolyGlueStatus.IncompatibleContract`, and the message names the class.

- **In an app:** Put the rules in the file that `proguardFiles` names in the `release` build type.
- **In a library:** Put them in the file that `consumerProguardFiles` names in `defaultConfig`. The AAR then carries them, and every app that uses the library gets them.

[examples/oldest-android](../../examples/oldest-android) runs a minified app with these rules.

## 🔌 Create and Call C++ Objects

An interface marked `+cpp` is implemented in C++. Kotlin sees an interface it can call but not implement: passing a Kotlin object for it fails with `InvalidArgument`. A `static` factory is a function on the interface's companion object, so you create the object on the type itself, with no registration. Use it like any other Kotlin object. The garbage collector frees the C++ object when nothing refers to it anymore.

🤖 **Kotlin · Create a Greeter and Greet Someone**

```kotlin
val greeter = Greeter.create("Hello")
println(greeter.greet("Ana").text)
greeter.announce(KotlinGreetingListener(), "Bia")
```

An interface marked `+kotlin` is one that Kotlin implements. Pass your implementation as an ordinary argument, and C++ calls it back during the call. A Kotlin implementation can take and return interfaces. An object it receives is its own reference, and it may keep it as long as it needs. Returning an object gives the caller its own reference, so the implementation can keep using the one it has. This code comes from [examples/greetings](../../examples/greetings).

An interface can also sit inside a record or an optional, in arguments and results. A record you pass keeps your object alive until the call returns. Objects inside a record or optional that C++ returns are your own references, which the garbage collector frees. Async operations take and return interfaces too, directly or inside these values. This code comes from [examples/subscriptions](../../examples/subscriptions).

🤖 **Kotlin · Subscribe a Reader to the News Feed**

```kotlin
val feed = NewsFeed.create()
feed.subscribe(Subscription("news", KotlinReader()), KotlinReader())
feed.latest()?.read("direct")
```

## ♻️ Release a C++ Object Now

You do not have to release anything. When your Kotlin code no longer refers to an object, the garbage collector finds it and PolyGlue releases the C++ object behind it.

The collector runs when it decides to, so that can be a little later. When an object holds something heavy, such as a camera, a file or a network connection, and you want it freed right now, pass it to `PolyGlue.release`:

🤖 **Kotlin · Release a Shelter Right Away**

```kotlin
val shelter = Shelter.create()
shelter.describe(KotlinDog("rex"))
PolyGlue.release(shelter)
```

After that, a call through that object fails with `PolyGlueStatus.StaleHandle`. A second release does nothing, and so does releasing an object that Kotlin implements.

## 🗂️ Get a Service

Every interface has one service slot for the whole app. The C++ core sets its services when it starts. After that, Kotlin gets them by interface class.

🤖 **Kotlin · Get the Store From Its Slot**

```kotlin
import com.example.demo.Store
import polyglue.support.kotlin.ServiceRegistry

val store = ServiceRegistry.get(Store::class)
val total = store.count()
```

`ServiceRegistry` belongs to the support and takes the class of any generated interface. Each call goes to the implementation that is in the slot at that moment. You can call `get` before any layer sets the service. A call made while the slot is empty throws `PolyGlueRuntimeError` with the status `PolyGlueStatus.MissingService`.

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

Give an interface with async operations a `CoroutineScope`, and PolyGlue runs every call in it. Without one, the calls run on `Dispatchers.Default`.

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

The class needs a constructor without arguments. When the class is also a `CoroutineScope`, its async operations run there, and otherwise they run on `Dispatchers.Default`. The creation happens once, on the calling thread. A `set` before the first call wins, `get` and `contains` never create, and after `clear` the class is not created again. On Android, keep the class in the app's own code, because the generated binding creates it. [Create an implementation on first use](../cross-layer-calls.md#-create-an-implementation-on-first-use) has the full rules.

[Call code across languages](../cross-layer-calls.md#-service-slots) shows services in every language, and [examples/player](../../examples/player) implements a media player with Android's `MediaPlayer` and `synchronized` that C++ controls.

## 🚪 Detach Kotlin

Most apps never detach. Do it when the Kotlin part of your app ends before the process does, such as a plugin that the app unloads. Kotlin and Java share one JVM, so they leave together, and the other languages keep working. The call waits until native code has released your objects, for at most the time you give in milliseconds, so call it from a worker thread and never from the UI thread.

🤖 **Kotlin · Detach Kotlin and Java**

```kotlin
ServiceRegistry.close(5_000)
```

[Detach a language](../threading.md#-detach-a-language) explains what the call ends, what happens when the time runs out and how to attach again.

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
| record | `data class`, which compares bytes and arrays by content |
| enum | `enum class` with a `rawValue` |
| flags | `data class` with a `rawValue`, `or`, `and` and `in` |
| interface | `interface` |
| `callback` | A `typealias` of a function type, such as `(code: Int) -> Boolean` |
| `DataRef`, `DataView`, `MutableDataView` | `PolyGlueData` |
| `WeakRef<T>` | `PolyGlueWeakRef<T>` |
| `Result<T, E>` | `PolyGlueResult<T, E>` |
| variant | `sealed interface` with one class per case |
| `date` | `java.time.LocalDate` |
| `time` | `java.time.LocalTime` |
| `timestamp` | `java.time.Instant` |
| `duration` | `java.time.Duration` |
| `uuid` | `java.util.UUID` |
| `Stream<T>` | `kotlinx.coroutines.flow.Flow<T>` |
| generic record | a generic `data class`, such as `Page<Visit>`, plus a `typealias` for each `specialize` name |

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

### 🎒 Put Records in a Bundle

Android passes values between screens in a `Bundle`, which takes `Parcelable` values. Set `parcelable` and every generated record and variant implements it. You need no Gradle plugin and no annotation.

Turn it on only in a module whose records pass between screens, and in the modules that those records use. It is off by default, because records that never leave the data layer do not need the extra code.

📄 **YAML · Make the Records Parcelable**

```yaml
targets:
  kotlin:
    parcelable: true
```

📄 **IDL · Describe a Book With an Author**

```idl
record Author {
    name: string;
}

record Book {
    id: int64;
    title: string;
    author: Author;
    tags: list<string>;
    publishedAt: timestamp;
}
```

🤖 **Kotlin · Store a Book and Read It Back**

```kotlin
val arguments = Bundle()
arguments.putParcelable("book", book)

val received = BundleCompat.getParcelable(arguments, "book", Book::class.java)
```

`BundleCompat` is in `androidx.core`. From API 33 you can also call `arguments.getParcelable("book", Book::class.java)`.

The value you read back is equal to the one you stored, also with nested records, lists, maps, bytes, dates, enums, flags and optional values.

For a large record or a list, pass only its ID. The next screen loads the data with it, as [Android recommends](https://developer.android.com/guide/navigation/use-graph/pass-data).

🤖 **Kotlin · Pass Only the ID of a Book**

```kotlin
arguments.putLong("bookId", book.id)
```

Keep the values small, because Android [limits their size](https://developer.android.com/guide/components/activities/parcelables-and-bundles):

| Where | Limit |
| --- | --- |
| Extras of an `Intent` | A few KB |
| Saved state of a screen | Less than 50 KB |
| Everything in transit in the app at the same time | 1 MB. From Android 7.0 the system throws `TransactionTooLargeException` |

- A generic record, such as `Page<T>`, is not `Parcelable` itself, because Android cannot tell its type arguments at run time. A record that holds a `Page<Visit>` is.
- The bindings then need the Android SDK, so they no longer build for the desktop JVM.
- A record that holds an interface, a callback, a weak reference or a `DataRef` cannot be stored, because the object does not exist after Android restarts the app. Generation fails with `PARCELABLE_FIELD` and names the field. Keep such records in another module.
- Pass a file path instead of large bytes.
- Text with half of a surrogate pair fails when Android stores the value.
- A time keeps its microseconds and drops the smaller part. Use `truncatedTo(ChronoUnit.MICROS)` on `Instant.now()` when the value you read back must be equal to the one you stored.
- Do not save a `Parcel` to disk or send it to another app. Its layout changes when the record changes.

When the module also declares Java, Java declares the records, so set `targets.java.parcelable` instead. [examples/booking](../../examples/booking) sends every kind of value through a `Bundle`.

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
val decoded = Availability.entries.first { it.rawValue == 1 }
```

### 🚩 Flags

📄 **IDL · Describe Read and Write Sharing Rights**

```idl
flags Sharing { Read = 1, Write = 2 }
```

🤖 **Kotlin · Combine Sharing Rights and Check One**

```kotlin
val sharing = Sharing.READ or Sharing.WRITE
val canWrite = Sharing.WRITE in sharing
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

Every list you receive is read-only, and [Change a List You Receive](#-change-a-list-you-receive) shows how to edit a copy. An enum or flags element that the IDL does not declare fails with `PolyGlueStatus.InvalidArgument`. A list of interfaces, or of records that hold them, works as an argument or result of synchronous and async operations and inside a record, an optional or a result. A Kotlin implementation can return a reference it received, even several times, and keeps using it afterwards. A list element can hold another list of records or interfaces, such as `list<list<Visit>>`. This code comes from [examples/shelter](../../examples/shelter).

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

#### ✍️ Change a List You Receive

Any Kotlin `List` goes in, such as `listOf("Morning")`. A list you receive is read-only, so it has no `add` or `remove`. Copy it with `toMutableList()` and change the copy:

📄 **IDL · Describe a Playlist**

```idl
interface Playlist +cpp {
    static create(): Playlist;
    songs(): list<string>;
    play(songs: list<string>): int32;
}
```

🤖 **Kotlin · Add a Song to a Copy of the List**

```kotlin
val playlist = Playlist.create()
val songs = playlist.songs().toMutableList()
songs.add("Morning")
val played = playlist.play(songs)
```

The copy never changes the list it came from. Use `toMutableSet()` and `toMutableMap()` for sets and maps. Some Android methods take only an `ArrayList`, such as `Intent.putStringArrayListExtra`, so pass them `ArrayList(playlist.songs())`.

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

Keys can be `bool`, integers, `string`, `uuid` and enums. Strings compare by their exact Unicode characters, so `"\u00e9"` and `"e\u0301"` are two keys. Every set and map you receive is read-only. When native code sends the same key twice, the call fails with `PolyGlueStatus.InvalidDescriptor` instead of keeping one of them. Map values can be any type Kotlin passes, including other sets and maps and interfaces.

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

Constants are top-level values named in `SCREAMING_SNAKE_CASE`. A number, a bool or text is a `const val`, so an annotation can use it. When the module also declares Java, the constants are in the Java class named after the module, such as `ShopConstants` for the module `shop`. A list constant is read-only, and an array or `bytes` constant returns a new copy each time you read it. An `optional` constant is nullable and `null` when the IDL sets it to `null`.

#### 📇 Constants of an Interface

Constants of an interface are `const val`s of its `object`, or of its companion object when it also has operations, such as `BannerKind.LARGE`. An annotation can use them. The [IDL feature guide](../idl-feature-guide.md#-constants-of-an-interface) shows the IDL and every language.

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

Async operations are `suspend` functions. Cancelling the coroutine ends the call at once and asks the other side to stop, and what the other side answers later is ignored. An implementation writes a `suspend` function and runs in the scope given to `set`. When its caller cancels, PolyGlue cancels the coroutine of the implementation, so a suspended call inside it ends with a `CancellationException`. An implementation that throws fails the call with its message, and one that runs out of its own `withTimeout` fails it with `PolyGlueStatus.DeadlineExceeded`.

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

An implementation returns `PolyGlueResult.Success("Ana")` or `PolyGlueResult.Failure(LoginError.INVALID_CREDENTIALS)`.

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

A variant is a `sealed interface`. A case without a payload is a `data object`, and a case with a payload holds it in `value`. A case can hold an interface, such as a Kotlin implementation that C++ calls back. A tag that the IDL does not declare fails with `PolyGlueStatus.InvalidDescriptor`.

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
val later = calendar.later(Instant.now(), Duration.ofMinutes(5))
```

A `date` is a `LocalDate` from year 1 to 9999, a `time` is a `LocalTime` in microseconds, a `timestamp` is an `Instant` in microseconds and a `duration` is a `Duration` in nanoseconds. PolyGlue never reads the device time zone. An `Instant` and a `LocalTime` drop the part below a microsecond, so `Instant.now()` always works. A value outside the range fails with `PolyGlueStatus.InvalidArgument`.

These types use `java.time`, which is part of Android from API 26. When the `minSdk` of your app is 26 or higher, you have nothing to do.

When it is lower, turn on Android core library desugaring in the app, and the same code works from API 21. Your IDL and YAML do not change. If you forget it, the app builds and then fails on its first date on an older device.

🤖 **Gradle · Turn On Desugaring in the App**

```kotlin
android {
    defaultConfig { minSdk = 21 }
    compileOptions { isCoreLibraryDesugaringEnabled = true }
}

dependencies {
    coreLibraryDesugaring("com.android.tools:desugar_jdk_libs:2.1.5")
}
```

The app that builds the APK must turn desugaring on, also when the generated Kotlin comes in a prebuilt AAR. The `desugar_jdk_libs_minimal` library does not have `java.time`.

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

A callback is a Kotlin function type with the IDL name, so you pass a lambda. The other language may call a plain callback only during the call, and a `@ownership("retained")` callback until it lets it go.

When your Kotlin implementation receives a callback, it gets a function that calls the other language. A plain callback works only during your method, and calling it later fails with `PolyGlueStatus.StaleHandle`. A retained callback works as long as you keep it. Drop it when you are done, and the garbage collector releases the native callback:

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

An operation can take an optional callback, which Kotlin sees as a nullable function type. Pass `null` for no callback. A present callback has the lifetime of its parameter. This code comes from [examples/shelter](../../examples/shelter).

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

An async operation takes callbacks too. The operation keeps a plain callback until the implementation finishes the operation, so the implementation may call it from another thread meanwhile, and a call after that fails with `PolyGlueStatus.StaleHandle`. An async operation also takes optional callbacks and completes with a callback that the caller owns. This code comes from [examples/shelter](../../examples/shelter).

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

#### ⏳ Async Callbacks

An `async callback` is a `suspend` function type. A function you pass runs in a coroutine on `Dispatchers.Default`, so switch with `withContext` when it needs the main thread. A coroutine that a synchronous implementation launches can only call it when the parameter is `@ownership("retained")`. The [IDL feature guide](../idl-feature-guide.md#-async-callbacks) shows a full example in every language.

### 📥 Modules That Import Other Modules

📄 **IDL · Describe a Kitchen That Uses the Pantry Module**

```idl
import pantry.{Item, Scale};

interface Kitchen +cpp {
    weigh(scale: Scale, item: Item): int32;
}
```

The generated Kotlin of `kitchen` uses `Item` and `Scale` from the package of the `pantry` module, so both modules share one Kotlin type. Add the `kotlin` folder of both modules to the same Gradle module, and call `polyglue_add_module` for both on the app binary. A runnable example is in [examples/linked-modules](../../examples/linked-modules).

### ☕ Share Models With Java

One module can declare both the `java` and the `kotlin` target, and one app can use both bindings. Java then declares the records, enums, flags, variants and public constants, and the Kotlin bindings use those Java classes, so a value made in Java passes to Kotlin as it is. Kotlin reads the constants from the Java class, such as `ShopConstants.MAX_CART_ITEMS`. Kotlin still declares its own interfaces, in the Java package plus `.kotlin`.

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

In Kotlin, `Item` is the Java record, so its fields read as `item.name()` and its unsigned fields have the [Java types](java.md#-types), such as `long` for `uint32`. Enums and flags are the Java types. The number of an enum is its field `rawValue`, and the one of flags is `rawValue()`. Add `generated/java` and `generated/support/java` to the Java folders of the same Gradle module, next to the Kotlin folders, and call `polyglue_add_module` with `LANGUAGES cpp java kotlin`. A runnable example is in [examples/paired](../../examples/paired).

Set `targets.kotlin.model_source: kotlin` when the Java and Kotlin bindings of a module run in separate apps, so each declares its own models. The Java and Kotlin packages must differ, and generation fails with `JVM_PACKAGE_CONFLICT` when they are the same.

### 🧬 Inheritance

A derived IDL interface is a Kotlin interface that extends its base, so a `Dog` is also an `Animal` and a `Resident`. Kotlin calls every inherited operation on a C++ object, and C++ calls them on a Kotlin object.

🤖 **Kotlin · Admit a Resident and Treat It as a Dog**

```kotlin
val resident = shelter.admit("fido", true)
(resident as? Dog)?.bark(2)
```

`as? Dog` gives the same object as a `Dog`, or `null` when it does not offer that interface. Passing a C++ object as one of its base interfaces lends its own reference, and passing a Kotlin object binds it through the most derived interface it implements, so C++ can cast it back. Kotlin can implement a derived interface only when it can also implement every interface the derived one inherits.

The base can also come from a module you import, such as a kitchen `TareScale` that inherits the pantry `Scale`. A Kotlin object keeps its derived view even when the pantry module passes or stores it. This code comes from [LinkedModulesChecks.kt](../../examples/linked-modules/android/LinkedModulesChecks.kt).

🤖 **Kotlin · Read the Tare Scale Stored as the Pantry Scale**

```kotlin
ServiceRegistry.set(Scale::class, KotlinTareScale())
val tare = (ServiceRegistry.get(Scale::class) as? TareScale)?.tare()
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
val lamp = (feeder as? NightFeeder)?.lamp()
```

The stored night feeder runs its async operations in the scope the service set gives. A night feeder stored in the slot of a synchronous base, or passed as an argument, runs them on `Dispatchers.Default`. [FeederChecks.kt](../../examples/shelter/app/FeederChecks.kt) also checks a C++ night feeder and an `Aviary` that inherits the synchronous `Resident`.

### 🧪 Generic Records

A generic record is a generic Kotlin class, so `Page<Visit>` and `Page<string>` are `Page<Visit>` and `Page<String>`. A `specialize Page<Visit> as VisitPage;` adds `typealias VisitPage = Page<Visit>`. An importing module uses the generic class of its dependency with its own types, such as `Tally<Portion>`.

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

`@kotlin.name` renames one declaration in Kotlin, and `@c.name` changes nothing there. `targets.kotlin.package` chooses the package.

Your types can reuse the names of PolyGlue support types and of Kotlin types, such as `ServiceRegistry` or `List`, because generated code then names the other type with its package. The file of an interface or a callback also has a `private` class with the ending `Proxy`, and the one of an interface with `@kotlin.implementation` has one with the ending `Implementation`. A type of yours cannot have the name of one of them, and PolyGlue reports it as `KOTLIN_NAME_COLLISION`. Give the type another name with `@kotlin.name`.

### 🪶 Weak References

`WeakRef<T>` names an implementation without keeping it alive. It becomes `PolyGlueWeakRef<T>`, and `lock()` returns the implementation while some owner still holds it, or `null` after the last owner has gone. It crosses alone and inside records, optional values, lists, maps and results, in synchronous and async operations and in streams, in both directions. This code comes from [examples/shelter](../../examples/shelter).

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
val weak = PolyGlueWeakRef(resident)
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

`PolyGlueWeakRef(resident)` names a reference that another language implements, such as the resident C++ returned. Weakening a Kotlin implementation fails with `PolyGlueStatus.InvalidArgument`, because it has no native owner to weaken. The object `lock()` returns is a strong reference, so the implementation stays alive until the collector frees it or you pass it to `PolyGlue.release`. The weak reference has its own `release()`, which frees the weak ticket at once and never affects the implementation.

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
val backup = PolyGlueWeakRef(spare)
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

A `DataRef` is a `polyglue.support.PolyGlueData`, which owns shared native bytes. A `DataView` or `MutableDataView` parameter also takes a `PolyGlueData`. The JNI bridge lends its storage to native code under a scoped lease for the call, so native code reads or writes the bytes in place and nothing is copied. A `ByteArray` lives on the movable JVM heap, so it enters only through `PolyGlueData.copyOf(bytes)` and leaves only through `toByteArray()`, and the runtime counts each copy.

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
- [External types](../external-types.md) shows how to use the types of your app in the IDL.
- [IDL feature guide](../idl-feature-guide.md)
- Runnable example: [examples/android](../../examples/android)
