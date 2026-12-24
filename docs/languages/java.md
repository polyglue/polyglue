# ☕ PolyGlue for Java

PolyGlue generates Java classes, interfaces and enums for your IDL, plus a JNI bridge to the shared C layer. A Java app can call services written in C++ and can provide services that C++ calls. Java and Kotlin share the same JNI bridge and native support. This page shows how to build the generated code, call and implement interfaces and use service slots from Java.

The code on this page comes from [examples/java](../../examples/java), which CI builds and runs on a desktop JVM on Linux and Windows.

## 🛠️ Generate and Build

Generate Java for the app and C++ for the native core.

📄 **YAML · Declare the Ledger Module**

```yaml
module:
  name: ledger
sources: [ledger.idl]
targets:
  cpp:
    namespace: app::ledger
  java:
    package: polyglue.example.ledger
```

💻 **Shell · Generate the Java and C++ Code**

```bash
polyglue generate --config module.yaml
```

The Java folder contains:

- `java/`: the generated Java sources, in the package you chose.
- `ledger-java.cpp`: the JNI bridge. Compile it into your native library.
- `support/jvm/`: The PolyGlue JVM runtime, such as `ServiceRegistry` and `PolyGlueRuntimeError`, shared with the Kotlin target.
- `support/java/`: The PolyGlue Java helpers for futures, flows and `java.time` values.
- `support/jni/`: the JNI support library.
- `support/CMakeLists.txt`: the PolyGlue runtime.

Add `java/`, `support/jvm/` and `support/java/` to your Java sources. The generated code needs Java 17 and no other library.

🤖 **Kotlin · Add the Generated Sources to Gradle**

```kotlin
sourceSets {
    main {
        java.srcDirs(ledgerJavaBundle.resolve("java"), ledgerJavaBundle.resolve("support/jvm"), ledgerJavaBundle.resolve("support/java"))
    }
}
```

Build the JNI bridge into one shared library with your C++ code. This is the app binary, and its name comes from the YAML: `ledger_native` for the `ledger` module by default, or the name you set in `project.binary` or `module.binary`. See [The App Binary](../configuration.md#-the-app-binary).

🛠️ **CMake · Build the Native Ledger Module**

```cmake
add_subdirectory("${POLYGLUE_LEDGER_JAVA_BUNDLE}/support" support)
include("${POLYGLUE_LEDGER_JAVA_BUNDLE}/support/jni/jni-target.cmake")

add_library(ledger_native SHARED "${POLYGLUE_LEDGER_JAVA_BUNDLE}/ledger-java.cpp")
target_link_libraries(ledger_native PRIVATE polyglue::cpp polyglue::jni ledger-fixture)
```

Put the folder of the library on `java.library.path`, such as `-Djava.library.path=build/lib`. You write no loading code: the first call that needs the library loads it with `System.loadLibrary`. When the file is missing, that call and every later one throw `PolyGlueRuntimeError` with `PolyGlueStatus.MissingBinary`, and the message names the file, such as `libledger_native.so`.

The JNI support defines `JNI_OnLoad`. If your library defines its own, set the CMake variable `POLYGLUE_JNI_ON_LOAD` to `OFF` before you include `jni-target.cmake`, and return `polyglue_jni_on_load(vm)` from yours.

## 🔢 Types

| IDL | Java |
| --- | --- |
| `bool` | `boolean` |
| `int8`, `int16`, `int32`, `int64` | `byte`, `short`, `int`, `long` |
| `uint8`, `uint16`, `uint32` | `short`, `int`, `long`, checked against the unsigned range when they cross |
| `uint64` | `java.math.BigInteger`, checked against the unsigned range |
| `float32`, `float64` | `float`, `double` |
| `string` | `String`, as strict UTF-8 |
| `bytes` | `byte[]`, copied when it enters and leaves a record, like arrays and lists |
| `date`, `timestamp`, `duration` | `java.time.LocalDate`, `java.time.Instant` and `java.time.Duration` |
| `uuid` | `java.util.UUID` |
| `optional<T>` | The boxed type of `T`, where `null` means absent |
| `array<T>` | A Java array, such as `int[]`, with unsigned elements widened and checked, `BigInteger[]` for `uint64` and `boolean[]` for `bool` |
| `list<T>` | An unmodifiable `java.util.List` of the boxed element, where only an `optional` element may be `null` |
| `set<K>`, `map<K, V>` | An unmodifiable `java.util.Set` or `java.util.Map` in native key order, where only an `optional` value may be `null` |
| `record` | A final class with a constructor, accessors, `equals`, `hashCode` and `toString` |
| `enum` | A Java enum with `rawValue()` and `fromRawValue` |
| `flags` | A final class with constants, `or`, `and`, `xor`, `inverted`, `contains` and `fromBits` |
| Generic `record` | One final class per instance, named after its `specialize` name, such as `ProductPage`, or after its arguments, such as `PageProduct`. One instance can have only one `specialize` name in Java |
| `variant` | An abstract sealed class with one nested final class per case, such as `new Discount.Percent(15.0)`, and an `INSTANCE` for a case without a value |
| `Result<T, E>` | `polyglue.support.PolyGlueResult<T, E>`, either a `Success` with `value()` or a `Failure` with `error()`. `Result<void, E>` succeeds with `PolyGlueResult.success(null)` |
| `interface` | A Java interface, or an abstract class when Java may only call it. A derived interface extends its base, and `Derived.cast(base)` returns the same object as the derived interface, or `null` when it does not offer it |
| `CancellationToken` | `polyglue.support.CancellationToken`, made by a `polyglue.support.CancellationSource`. An async call also links it to the source that cancelling its `CompletableFuture` requests. A token a Java implementation receives in a synchronous operation is lent for the call, and `retain()` keeps it. In an async operation the implementation owns its token |
| `DataRef`, `DataView`, `MutableDataView` | `polyglue.support.PolyGlueData`, which owns shared native bytes. Native code reads or writes them in place for the call, so nothing is copied. A `byte[]` enters only through `PolyGlueData.copyOf(bytes)` and leaves only through `toByteArray()`. A mutable view needs the only reference to its storage, so release a slice before writing. `release()` frees large storage at once |
| `Stream<T>` | `java.util.concurrent.Flow.Publisher<T>` that accepts one subscriber. Items arrive as the subscriber requests them, and cancelling the subscription stops the producer. An `async` operation returns a `CompletableFuture` of the publisher. Items can be interface references and `PolyGlueData` buffers, each holding its own reference |
| `callback` | A functional interface with one `invoke` method, so a Java lambda can be passed. A scoped callback works only during its call, a one-shot callback once and a retained one until the collector frees it |

A value outside its range, such as `uint8` 256, an instant finer than a microsecond or a string with an unpaired surrogate, fails with `PolyGlueRuntimeError` before it crosses.

### 🔁 Overloads

Operations with the same name become Java overloads, also when a derived interface overloads an operation it inherits. Two overloads whose parameters become the same JVM types fail generation, for example `list<int32>` and `list<string>`, or `string` and `optional<string>`.

📄 **IDL · Describe a Volunteer With a Formal Nickname**

```idl
interface Visitor +java {
    nickname(): string;
}

interface Volunteer : Visitor +java {
    nickname(formal: bool): string;
}
```

☕ **Java · Implement Both Nicknames**

```java
final class Helper implements Volunteer {
    @Override
    public String nickname() {
        return "Bo";
    }

    @Override
    public String nickname(boolean formal) {
        return formal ? "volunteer Bo" : nickname();
    }
}
```

## 📌 Constants and Defaults

The constants of a module are `public static final` fields of one class named after the module, such as `ShopConstants.MAX_CART_ITEMS`. Arrays and `bytes` can be changed in Java, so an array or `bytes` constant is a method, such as `ShopConstants.limits()`, that returns a new copy on every call.

Java has no default arguments. A record whose fields declare defaults gets a second constructor that takes only the fields without a default and fills in the rest:

📄 **IDL · Describe a Basket**

```idl
record Basket {
    owner: string;
    items: int32 = 1;
}
```

☕ **Java · Create a Basket With Its Defaults**

```java
Basket basket = new Basket("Ana");
```

## 🔌 Call C++

An interface that only C++ implements, marked `+cpp`, is an abstract class in Java. Java cannot subclass it, and its static operations are static methods.

☕ **Java · Save and Find a Member in the Ledger**

```java
Ledger ledger = Ledger.create("bank");
Receipt receipt = ledger.save(member);
Member found = ledger.find("Ana");
```

Use the object like any other Java object. When nothing refers to it anymore, the garbage collector finds it and PolyGlue releases the C++ object behind it.

## ♻️ Release a C++ Object Now

The garbage collector runs when it decides to, so it can free an object a little later. When an object holds something heavy, such as a camera, a file or a network connection, and you want it freed right now, call `release()`:

☕ **Java · Release a Ledger Right Away**

```java
Ledger ledger = Ledger.create("heavy");
ledger.save(member);
ledger.release();
```

After `release()`, a call through that object fails with `PolyGlueStatus.StaleHandle`. Calling `release()` again does nothing. Your own Java implementation can override `release()` to free its own resources.

## 🧩 Implement an Interface in Java

An interface marked `+java` is a Java interface. Pass your implementation as an argument, and C++ calls it during the call or keeps it.

☕ **Java · Implement the Notifier in Java**

```java
private static final class JavaNotifier implements Notifier {
    @Override
    public int deliver(String message) {
        return message.length();
    }
}

int answer = ledger.announce(new JavaNotifier(), "hi");
```

### 🌊 Send a Stream

A Java implementation returns any `Flow.Publisher<T>` for a `Stream<T>`. PolyGlue subscribes once and requests one item at a time, only after C++ took the previous one. When C++ cancels, PolyGlue cancels the subscription at once, also while the publisher has nothing to offer. A publisher that calls `onError` with a `PolyGlueRuntimeError` ends the stream with its status, and any other error ends it with `ProviderFailed`. Either way the reader receives the error's message, and a Java reader gets it from `getMessage()` of the `PolyGlueRuntimeError` that `onError` receives. An `async` operation that returns a stream returns a `CompletableFuture` of the publisher. This code comes from [examples/java](../../examples/java), where `CountingPublisher` publishes items as they are requested.

☕ **Java · Send Walks as a Stream**

```java
@Override
public Flow.Publisher<Walk> litter(int count) {
    return new CountingPublisher<>(count, index -> new Walk("pup " + index, (int) index, List.of(), null), null);
}
```

An item can also hold interface references and `PolyGlueData` buffers, directly or inside a record, an optional, a list, a map, a `Result` or a variant, in both directions. Each item holds its own references, so the publisher may drop its own after it publishes the item.

📄 **IDL · Stream Snapshots in Both Directions**

```idl
interface Breeder +java {
    snapshots(): Stream<Snapshot>;
}

interface Kennel +cpp {
    snapshots(count: int32): Stream<Snapshot>;
}
```

☕ **Java · Send Snapshots as a Stream**

```java
@Override
public Flow.Publisher<Snapshot> snapshots() {
    List<Snapshot> snapshots = List.of(new Snapshot("a", PolyGlueData.copyOf(new byte[] {1, 2})), new Snapshot("b", PolyGlueData.copyOf(new byte[] {3, 4, 5})));
    return new CountingPublisher<>(snapshots.size(), index -> snapshots.get((int) index), null);
}
```

☕ **Java · Read the Snapshots C++ Streams**

```java
Collector<Snapshot> snapshots = new Collector<Snapshot>(Integer.MAX_VALUE);
kennel.snapshots(2).subscribe(snapshots);
List<Snapshot> received = snapshots.await().items();
```

### 🧱 Receive Buffers

A Java implementation receives buffers as `PolyGlueData`. A `DataView` or `MutableDataView` lives only for the call: read it with `toByteArray()` or change it with `write(bytes)` there, because any use after the call returns throws `PolyGlueStatus.StaleHandle`. A `DataRef` it receives is its own reference, so it can keep it. A `PolyGlueData` it returns goes to C++ without a copy. A `DataRef` inside a record, an optional, a list, a map value or a `Result` follows the same rules in both directions, so the implementation may keep the one it receives. A Java lambda passed as a callback receives buffers the same way.

📄 **IDL · Describe a Retoucher Written in Java**

```idl
interface Retoucher +java {
    measure(photo: DataView): uint32;
    brighten(photo: MutableDataView): void;
    pin(photo: DataRef): void;
    print(size: int32): DataRef;
}
```

☕ **Java · Brighten the Photo C++ Lends**

```java
@Override
public void brighten(PolyGlueData photo) {
    byte[] bytes = photo.toByteArray();

    for (int index = 0; index < bytes.length; index++) {
        bytes[index] += 10;
    }

    photo.write(bytes);
}

@Override
public PolyGlueData print(int size) {
    byte[] bytes = new byte[size];

    for (int index = 0; index < size; index++) {
        bytes[index] = (byte) (7 + index);
    }

    PolyGlueData printed = PolyGlueData.allocate(size);
    printed.write(bytes);
    return printed;
}
```

This comes from [JavaRetoucher.java](../../examples/java/src/main/java/polyglue/example/JavaRetoucher.java).

An async operation takes and returns a `DataRef` too, in both directions. The operation keeps its own reference until it completes, so the future may read it on another thread.

📄 **IDL · Develop a Photo Asynchronously**

```idl
interface Clock +java {
    async develop(photo: DataRef): DataRef;
}
```

☕ **Java · Develop the Photo C++ Passes**

```java
@Override
public CompletableFuture<PolyGlueData> develop(PolyGlueData photo) {
    return CompletableFuture.supplyAsync(() -> {
        byte[] bytes = photo.toByteArray();

        for (int index = 0; index < bytes.length; index++) {
            bytes[index] += 1;
        }

        return PolyGlueData.copyOf(bytes);
    });
}
```

☕ **Java · Develop a Photo in C++**

```java
PolyGlueData developed = bank.develop(PolyGlueData.copyOf(new byte[] {1, 2, 3})).get(5, TimeUnit.SECONDS);
```

A `DataRef` also crosses inside the records, lists and optionals of an async operation, in both directions. The operation keeps every one of them until it ends, so an implementation may keep them too.

📄 **IDL · Mount Snapshots Asynchronously**

```idl
record Snapshot {
    label: string;
    photo: DataRef;
}

interface Clock +java {
    async mount(snapshots: list<Snapshot>): optional<Snapshot>;
}

interface Bank +cpp {
    async album(snapshot: Snapshot): list<Snapshot>;
}
```

☕ **Java · Mount the Snapshots C++ Passes**

```java
@Override
public CompletableFuture<Snapshot> mount(List<Snapshot> snapshots) {
    Snapshot last = snapshots.isEmpty() ? null : snapshots.get(snapshots.size() - 1);
    return CompletableFuture.supplyAsync(() -> last == null ? null : new Snapshot(last.label() + " mounted", last.photo()));
}
```

☕ **Java · Build an Album in C++**

```java
List<Snapshot> album = bank.album(new Snapshot("noon", PolyGlueData.copyOf(new byte[] {4, 5, 6}))).get(5, TimeUnit.SECONDS);
```

## 🗂️ Service Slots

Every interface has one service slot that every language shares. Reach it through the interface class.

☕ **Java · Set, Get and Clear Services**

```java
ServiceRegistry.set(Clock.class, new JavaClock());

Bank bank = ServiceRegistry.get(Bank.class);
long total = bank.total(40, 2).get();

ServiceRegistry.clear(Bank.class);
boolean present = ServiceRegistry.contains(Bank.class);
```

`set` works only for interfaces Java may implement. A call on an empty slot fails with `PolyGlueStatus.MissingService`. Call `ServiceRegistry.drainDeferredReleases()` from a JVM thread to release Java implementations whose last native reference was dropped on a thread without a JVM.

☕ **Java · Observe a Slot**

```java
ServiceChanges observation = ServiceRegistry.observe(Bank.class, () -> System.out.println("Bank changed"));
ServiceRegistry.notify(Bank.class);
observation.close();
```

`observe` runs the listener once at once and again after every `set`, `clear` and `notify` of the slot, on the thread that made the change. It keeps observing until you call `close()`. A listener that throws reaches the uncaught exception handler of that thread.

## 🗂️ Create a Service on First Use

Name the class in the IDL, and PolyGlue creates it the first time any language calls through the empty slot. Nothing in Java has to run first, so C++ can call it at startup.

📄 **IDL · Name the Java Clock**

```idl
@java.implementation("com.example.app.SystemClock")
interface Clock +java {
    now(): timestamp;
}
```

☕ **Java · Implement the Clock**

```java
package com.example.app;

import java.time.Instant;
import polyglue.example.ledger.Clock;

public final class SystemClock implements Clock {
    public SystemClock() {}

    @Override
    public Instant now() {
        return Instant.now();
    }
}
```

The class is public and has a public constructor without arguments. The creation happens once, on the calling thread. A `set` before the first call wins, `get` and `contains` never create, and after `clear` the class is not created again. [examples/java](../../examples/java) names its clock this way, and C++ calls it before any Java code touches it. [Create an implementation on first use](../cross-layer-calls.md#-create-an-implementation-on-first-use) has the full rules.

## ⏳ Async Operations

An async operation returns `java.util.concurrent.CompletableFuture`. A failure completes the future exceptionally with `PolyGlueRuntimeError`, and cancelling the future cancels the native operation. When C++ cancels an operation your Java class runs, PolyGlue cancels the `CompletableFuture` it returned. A future that fails sends its message to the caller.

☕ **Java · Ask the Bank for a Total**

```java
CompletableFuture<Long> total = bank.total(40, 2);
```

A `static async` operation of a C++ interface is a static method that returns a future too, so you call it without an instance.

📄 **IDL · Describe a Bank That Converts Later**

```idl
interface Bank +cpp {
    static async convert(cents: int64, currency: string): string;
}
```

☕ **Java · Convert an Amount**

```java
CompletableFuture<String> converted = Bank.convert(250, "EUR");
```

A Java implementation of an async operation returns a future, and C++ waits for it. The future may complete on any thread.

☕ **Java · Implement an Async Operation With a Future**

```java
@Override
public CompletableFuture<Instant> later(Duration by) {
    return CompletableFuture.supplyAsync(() -> Instant.now().plus(by));
}
```

An async operation that declares a `CancellationToken` gives the Java implementation a token of its own, which works as long as the implementation uses it. Cancelling the token also cancels the caller's call and the future the implementation returned, while the work behind that future runs until it reads the token.

☕ **Java · Idle Until the Caller Cancels**

```java
@Override
public CompletableFuture<Boolean> idle(CancellationToken token) {
    return CompletableFuture.supplyAsync(() -> {
        while (!token.isCancelled()) {
            Thread.onSpinWait();
        }

        return true;
    });
}
```

A static operation can return an interface with async operations that Java only calls. `create()` returns a new C++ object, and `shared()` returns the one object the C++ code keeps.

📄 **IDL · Describe an HTTP Client**

```idl
interface HttpClient +cpp {
    static create(): HttpClient;
    static shared(): HttpClient;
    async fetch(url: string): HttpResponse;
}
```

☕ **Java · Fetch a Page With the Shared Client**

```java
CompletableFuture<HttpResponse> response = HttpClient.shared().fetch("https://example.com");
```

[LedgerChecks.java](../../examples/java/src/main/java/polyglue/example/LedgerChecks.java) checks `create()` and `shared()` on the C++ bank.

### 📣 Interfaces in Callbacks

A callback takes and returns interface references. A Java lambda may keep a reference it receives after the call. This code comes from [examples/java](../../examples/java).

📄 **IDL · Describe Callbacks That Pass Notifiers**

```idl
callback Reach(notifier: Notifier): int32;

callback Make(channel: string): Notifier;

interface Packer +cpp {
    reach(reach: Reach): int32;
    make(make: Make): int32;
}
```

☕ **Java · Reach and Make Notifiers**

```java
Notifier[] reached = {null};
int sent = packer.reach(notifier -> {
    reached[0] = notifier;
    return notifier.deliver("hello");
});
int made = packer.make(channel -> new JavaNotifier());
```

☕ **Java · Deliver Through the Notifier a C++ Lambda Returns**

```java
@Override
public int hire(Make make) {
    return make.invoke("audit").deliver("hired");
}
```

### ↩️ Returned Callbacks

An operation can return a callback. The caller owns it, so it may keep the lambda and call it later. This code comes from [examples/java](../../examples/java).

📄 **IDL · Describe a Sorter That Returns a Label**

```idl
callback Label(value: string): string;

interface Sorter +java {
    tagger(prefix: string): Label;
}
```

☕ **Java · Return a Label Lambda**

```java
@Override
public Label tagger(String prefix) {
    return text -> prefix + text;
}
```

☕ **Java · Call the Returned Pacer Later**

```java
Progress pace = packer.pacer(2);
boolean goesOn = pace.invoke(1, 3);
```

### ❔ Optional Callbacks

A synchronous operation can take an optional callback. Pass `null` for no callback. A present callback has the lifetime of its parameter. This code comes from [examples/java](../../examples/java).

📄 **IDL · Describe a Sorter That Takes an Optional Label**

```idl
interface Sorter +java {
    relabel(text: string, label: optional<Label>): string;
}
```

☕ **Java · Name the Text With an Optional Label**

```java
@Override
public String relabel(String text, Label label) {
    return label == null ? text : label.invoke(text);
}
```

☕ **Java · Pass No Lambda, Then One**

```java
int quiet = packer.maybe(3, null);
int counted = packer.maybe(3, (done, total) -> done != 2);
```

### 🪆 Callbacks That Take Callbacks

A callback can take a callback or return one. A callback it receives lasts for that call, and a callback it returns belongs to the caller.

📄 **IDL · Describe a Survey and a Brand**

```idl
callback Progress(done: int32, total: int32): bool;
callback Label(value: string): string;
callback Survey(count: int32, progress: Progress): int32;
callback Brand(prefix: string): Label;

interface Sorter +java {
    survey(count: int32, survey: Survey): int32;
    brand(brand: Brand): string;
}
```

☕ **Java · Hand the Survey a Progress Lambda**

```java
@Override
public int survey(int count, Survey survey) {
    return survey.invoke(count, (done, total) -> done % 2 == 1);
}

@Override
public String brand(Brand brand) {
    return brand.invoke("<").invoke("x");
}
```

☕ **Java · Pass a Survey and a Brand**

```java
int accepted = packer.survey(4, (count, progress) -> {
    int counted = 0;

    for (int done = 1; done <= count; done++) {
        counted += progress.invoke(done, count) ? 1 : 0;
    }

    return counted;
});
String branded = packer.brand(prefix -> text -> prefix + text);
```

### 🧺 Callbacks in Values

A record, a list, an optional value or a `Result` can hold callbacks, also in async operations. Whoever reads such a value owns its callbacks, so it may keep them and call them later. A record that holds a callback compares its callbacks by identity.

📄 **IDL · Describe a Parcel That Holds Label Callbacks**

```idl
callback Label(value: string): string;

record Parcel {
    name: string;
    label: Label;
    spare: optional<Label>;
}

interface Sorter +java {
    parcel(prefix: string): Parcel;
    wrap(parcel: Parcel): string;
    rewrap(text: string): string;
    labels(prefixes: list<string>): list<Label>;
    attempt(prefix: string): Result<Label, Decline>;
}
```

☕ **Java · Return and Keep Label Lambdas Inside Values**

```java
private Parcel wrapped;

@Override
public Parcel parcel(String prefix) {
    return new Parcel("java", text -> prefix + text, text -> text + "?");
}

@Override
public String wrap(Parcel parcel) {
    wrapped = parcel;
    return parcel.label().invoke("w");
}

@Override
public List<Label> labels(List<String> prefixes) {
    return prefixes.stream().<Label>map(prefix -> text -> prefix + text).toList();
}

@Override
public PolyGlueResult<Label, Decline> attempt(String prefix) {
    return prefix.isEmpty() ? PolyGlueResult.failure(Decline.EXPIRED) : PolyGlueResult.success(text -> prefix + text);
}
```

☕ **Java · Pass a Parcel and Call the Callbacks a Value Holds**

```java
packer.wrap(new Parcel("java", text -> text + "!", null));
Parcel parcel = packer.parcel("#");
String named = parcel.label().invoke("x");
List<Label> labels = packer.labels(List.of("a", "b"));
PolyGlueResult<Label, Decline> attempted = packer.attempt("t");
```

A variant case and a map value hold callbacks the same way, and their reader owns them.

📄 **IDL · Describe a Tag and a Board of Labels**

```idl
variant Tag {
    Plain: string;
    Named: Label;
}

interface Sorter +java {
    tagOf(prefix: string): Tag;
    boards(prefixes: list<string>): map<string, Label>;
}
```

☕ **Java · Return Labels in a Variant and a Map**

```java
@Override
public Tag tagOf(String prefix) {
    return new Tag.Named(text -> prefix + text);
}

@Override
public Map<String, Label> boards(List<String> prefixes) {
    Map<String, Label> boards = new HashMap<>();

    for (String prefix : prefixes) {
        boards.put(prefix, text -> prefix + text);
    }

    return boards;
}
```

☕ **Java · Call the Labels a Variant and a Map Hold**

```java
String named = packer.tagOf("#") instanceof Tag.Named tagOf ? tagOf.value().invoke("x") : "";
Map<String, Label> boards = packer.boards(List.of("m", "n"));
String boarded = boards.get("m").invoke("x");
```

### 🔁 Callbacks in Async Operations

An async operation takes callbacks too. The operation keeps a plain callback until the implementation finishes the operation, so the implementation may call it from another thread meanwhile, and a call after that fails with `PolyGlueStatus.StaleHandle`. A one-shot callback works once until the operation completes. An async operation also takes optional callbacks and completes with a callback that the caller owns.

📄 **IDL · Describe a Count That Reports Progress Later**

```idl
callback Progress(done: int32, total: int32): bool;

interface Bank +cpp {
    async count(steps: int32, progress: Progress): int32;
}

interface Clock +java {
    async pace(steps: int32, progress: Progress): int32;
}
```

☕ **Java · Count While Checking the Progress**

```java
CompletableFuture<Integer> counted = bank.count(4, (done, total) -> done < 3);
```

☕ **Java · Report Progress From Another Thread**

```java
@Override
public CompletableFuture<Integer> pace(int steps, Progress progress) {
    return CompletableFuture.supplyAsync(() -> {
        int done = 0;

        while (done < steps && progress.invoke(done + 1, steps)) {
            done++;
        }

        return done;
    });
}
```

📄 **IDL · Describe a Pace That Arrives Later**

```idl
interface Bank +cpp {
    async pacing(step: int32): Progress;
}
```

☕ **Java · Keep the Progress Callback**

```java
Progress pacing = bank.pacing(2).get(5, TimeUnit.SECONDS);
System.out.println(pacing.invoke(1, 3));
```

☕ **Java · Complete With a Progress Callback**

```java
@Override
public CompletableFuture<Progress> pacing(int step) {
    return CompletableFuture.supplyAsync(() -> (done, total) -> done + step <= total);
}
```

## 📋 Lists of Interfaces

An operation can take or return a `list<T>` of interface references, or of records that hold them, and a `map<K, V>` whose values hold them, in both directions, as a whole value or inside a record, an optional or a result. Java receives a read-only `List<T>` or `Map<K, V>`, and every reference in it is released like any other. A Java implementation can return a reference it received, even several times, and keeps using it afterwards.

📄 **IDL · Describe Notifiers and Branches**

```idl
interface Ledger +cpp {
    broadcast(notifiers: list<Notifier>, message: string): int32;
    branches(owners: list<string>): list<Ledger>;
    reorder(desk: Desk): Desk;
}

interface Roster +java {
    order(ledgers: list<Ledger>): list<Ledger>;
}

record Desk {
    notifiers: list<Notifier>;
    spare: optional<list<Notifier>>;
    picked: Result<list<Notifier>, Decline>;
}

interface Clerk +java {
    arrange(desk: Desk): Desk;
}
```

☕ **Java · Broadcast to Notifiers and Order Branches**

```java
Notifier email = new JavaNotifier();
Notifier sms = new JavaNotifier();
int delivered = ledger.broadcast(List.of(email, sms), "all");
List<Ledger> branches = ledger.branches(List.of("north", "south"));
Roster roster = ledgers -> List.of(ledgers.get(1), ledgers.get(0));
Desk reordered = ledger.reorder(new Desk(List.of(email, sms), null, PolyGlueResult.failure(Decline.EXPIRED)));
Clerk clerk = desk -> new Desk(List.of(new JavaNotifier(), desk.notifiers().get(0)), desk.notifiers(), PolyGlueResult.success(desk.notifiers()));
```

These snippets come from the [Java example](../../examples/java), where C++ calls each Java notifier, creates the branches and hands a Java roster its own ledgers.

### ⏳ Interfaces Inside Async Values

An async operation also takes and returns interfaces inside a list, a record, an optional, a map, a `Result` or a variant, in both directions. PolyGlue keeps each one alive until the operation ends, so you do not need to hold them.

📄 **IDL · Describe a Bank and a Clock That Pass Notifiers**

```idl
record Seat {
    notifier: Notifier;
    name: string;
}

interface Bank +cpp {
    async seat(seats: list<Seat>): optional<Seat>;
}

interface Clock +java {
    async assign(seat: Seat): list<Notifier>;
}
```

☕ **Java · Seat Two Notifiers**

```java
Seat last = bank.seat(List.of(new Seat(email, "ana"), new Seat(sms, "bo"))).get();
```

☕ **Java · Assign a Seat With a Future**

```java
@Override
public CompletableFuture<List<Notifier>> assign(Seat seat) {
    return CompletableFuture.supplyAsync(() -> List.of(seat.notifier()));
}
```

## 🧾 Results Inside Values

A result can be a parameter, a record field, a list element, an optional payload or part of an async operation's values, as well as a return value. A `Result<void, E>` succeeds with `PolyGlueResult.success(null)`.

📄 **IDL · Describe a Verdict That Holds Results**

```idl
record Verdict {
    points: Result<int32, Decline>;
    note: Result<string, string>;
    history: list<Result<int32, Decline>>;
    pending: optional<Result<void, string>>;
}

interface Statistics +cpp {
    review(verdict: Verdict): Verdict;
    close(done: Result<void, string>): string;
}
```

☕ **Java · Review a Verdict and Close It**

```java
Verdict verdict = new Verdict(PolyGlueResult.success(4), PolyGlueResult.failure("late"), List.of(PolyGlueResult.success(1), PolyGlueResult.failure(Decline.BLOCKED)), null);
Verdict reviewed = statistics.review(verdict);
String closed = statistics.close(PolyGlueResult.success(null));
```

These snippets come from the [Java example](../../examples/java), where C++ reviews the verdict and a Java cashier receives one from C++.

## 📥 Modules That Import Other Modules

📄 **IDL · Describe a Kitchen That Uses the Pantry Module**

```idl
import pantry.{Item, Scale};

interface Kitchen +cpp {
    weigh(scale: Scale, item: Item): int32;
}
```

☕ **Java · Weigh With a Java Scale**

```java
int weight = Kitchen.create().weigh(item -> item.grams() * 2, new Item("sugar", 5));
```

The generated Java of the importing module uses `Item` and `Scale` from the package of the `pantry` module, so both modules share one Java type. Generate each module on its own, compile both Java folders into the same app and both `-java.cpp` files into the app binary. Set `targets.java.include_prefix` in the imported module, so the native code of the importing module can include its header from `include/<prefix>`. The binding classes of a module are public only so an importing module can reach them, and they are not part of the API. [examples/java](../../examples/java) imports [examples/java/pantry](../../examples/java/pantry).

### 🧬 Inherit an Interface of Another Module

📄 **IDL · Describe a Tare Scale That Inherits the Pantry Scale**

```idl
import pantry.{Item, Scale};

interface TareScale : Scale {
    tare(): int32;
}
```

☕ **Java · Implement a Tare Scale**

```java
final class JavaTareScale implements TareScale {
    @Override
    public int weigh(Item item) {
        return item.grams() - 3;
    }

    @Override
    public int tare() {
        return 3;
    }
}
```

☕ **Java · Store a Java Tare Scale as the Pantry Scale**

```java
ServiceRegistry.set(Scale.class, new JavaTareScale());
TareScale tareScale = TareScale.cast(ServiceRegistry.get(Scale.class));
```

A derived interface extends its base from the other package and `polyglue.support.PolyGlueInherited`. Its `polyglueProvide` default, which generated code calls, binds a Java object as the derived interface, so the object keeps its derived view even when the pantry module passes or stores it. A call-only class has a protected constructor, so a call-only class of another package can extend it, and passing a Java object for it still fails with `InvalidArgument`. [LedgerChecks.java](../../examples/java/src/main/java/polyglue/example/LedgerChecks.java) checks a C++ and a Java `TareScale` and a C++ `OvenTimer` that inherits the pantry `Timer`.

#### 🧬 Inherit an Interface with Async Operations

An interface that inherits an async operation is async too, and its base may be async or synchronous.

📄 **IDL · Describe an Instant Payout That Is Also a Payout**

```idl
interface Payout +cpp +java {
    async wire(cents: int64): int64;
}

interface InstantPayout : Payout +cpp +java {
    async receipt(): string;
    fee(): int32;
}
```

☕ **Java · Implement an Instant Payout**

```java
final class JavaInstantPayout implements InstantPayout {
    @Override
    public CompletableFuture<Long> wire(long cents) {
        return CompletableFuture.supplyAsync(() -> cents - 10);
    }

    @Override
    public CompletableFuture<String> receipt() {
        return CompletableFuture.completedFuture("sent");
    }

    @Override
    public int fee() {
        return 10;
    }
}
```

☕ **Java · Store an Instant Payout as the Payout and Cast It Back**

```java
ServiceRegistry.set(Payout.class, new JavaInstantPayout());
Payout payout = ServiceRegistry.get(Payout.class);
long sent = payout.wire(100).get();
String receipt = InstantPayout.cast(payout).receipt().get();
```

C++ casts a Java instant payout passed as a payout down to an instant payout. [LedgerChecks.java](../../examples/java/src/main/java/polyglue/example/LedgerChecks.java) also checks a C++ instant payout and a `Donor` that inherits the synchronous `Visitor`.

## 🟣 Share Models With Kotlin

A module that declares both the `java` and the `kotlin` target gives its records, enums, flags and variants to Java. The Kotlin bindings use these Java classes, so one app passes the same `Item` between Java, Kotlin and C++.

☕ **Java · Add an Item to a Cart Kotlin Also Uses**

```java
Cart cart = Cart.create();
Item ice = new Item("ice", 7, Size.LARGE);
Basket basket = cart.add(ice);
```

When a module declares both Java and Kotlin, the Kotlin package defaults to the Java package plus `.kotlin`, so the generated types do not collide. Java then declares the records, enums, flags and variants, and the Kotlin bindings use those Java classes, so one app uses both bindings. The [Kotlin guide](kotlin.md#-share-models-with-java) shows the Kotlin side, the build and the `targets.kotlin.model_source` setting.

## 🪶 Weak References

`WeakRef<T>` names an implementation without keeping it alive. It becomes `PolyGlueWeakRef<T>`, and `lock()` returns the implementation while some owner still holds it, or `null` after the last owner has gone. A weak reference crosses as a parameter, a result, a record field, an optional value, a list element, a map value and a `Result` value of a synchronous operation, in both directions. This code comes from [examples/java](../../examples/java).

📄 **IDL · Remember a Darkroom Weakly**

```idl
interface Darkroom +cpp {
    static create(): Darkroom;
    remember(room: WeakRef<Darkroom>): void;
    recall(): WeakRef<Darkroom>;
}

interface Retoucher +java {
    notice(room: WeakRef<Darkroom>): WeakRef<Darkroom>;
}
```

🟦 **C++ · Keep a Weak Darkroom**

```cpp
void remember(polyglue::WeakRef<Darkroom> room) override {
    storedRemembered = std::move(room);
}

polyglue::WeakRef<Darkroom> recall() override {
    return storedRemembered;
}
```

☕ **Java · Hand C++ a Weak Darkroom**

```java
Darkroom room = Darkroom.create();
Darkroom keeper = Darkroom.create();
PolyGlueWeakRef<Darkroom> weak = Darkroom.weaken(room);
keeper.remember(weak);
Darkroom locked = keeper.recall().lock();
```

☕ **Java · Receive and Return a Weak Darkroom in an Implementation**

```java
private PolyGlueWeakRef<Darkroom> storedNoticed;

@Override
public PolyGlueWeakRef<Darkroom> notice(PolyGlueWeakRef<Darkroom> room) {
    storedNoticed = room;
    return room;
}
```

Each interface with instances gets a static `weaken()`, which weakens a reference that another language implements, such as the darkroom C++ created. Weakening a Java implementation fails with `PolyGlueStatus.InvalidArgument`, because it has no native owner to weaken. The object `lock()` returns is a strong reference, so the implementation stays alive until the collector frees it or you call its `release()`. The weak reference has its own `release()`, which frees the weak ticket at once and never affects the implementation.

A record field or an optional value holds a weak reference the same way, and an absent optional is `null`.

📄 **IDL · Hold a Weak Darkroom in a Record**

```idl
record Sighting {
    name: string;
    target: WeakRef<Darkroom>;
    backup: optional<WeakRef<Darkroom>>;
}

interface Darkroom +cpp {
    resight(sighting: Sighting): Sighting;
}

interface Retoucher +java {
    pickSighted(sighting: Sighting): WeakRef<Darkroom>;
    redirect(room: WeakRef<Darkroom>, sighting: Sighting): Sighting;
}
```

☕ **Java · Pass a Weak Darkroom Inside a Record**

```java
PolyGlueWeakRef<Darkroom> backup = Darkroom.weaken(keeper);
Sighting sighted = keeper.resight(new Sighting("door", weak, backup));
Darkroom locked = sighted.target().lock();
```

☕ **Java · Receive and Return Records That Hold Weak References**

```java
@Override
public PolyGlueWeakRef<Darkroom> pickSighted(Sighting sighting) {
    return sighting.backup() != null ? sighting.backup() : sighting.target();
}

@Override
public Sighting redirect(PolyGlueWeakRef<Darkroom> room, Sighting sighting) {
    return new Sighting(sighting.name() + " redirected", room, sighting.target());
}
```

Lists, maps and results hold weak references too, and each one stays weak.

📄 **IDL · Line Up Darkrooms Weakly**

```idl
interface Retoucher +java {
    line(rooms: list<WeakRef<Darkroom>>): list<WeakRef<Darkroom>>;
    first(rooms: list<WeakRef<Darkroom>>): Result<WeakRef<Darkroom>, string>;
}

interface Darkroom +cpp {
    occupant(named: map<string, WeakRef<Darkroom>>, name: string): Result<WeakRef<Darkroom>, string>;
}
```

☕ **Java · Find the Darkroom of a Name**

```java
PolyGlueResult<PolyGlueWeakRef<Darkroom>, String> occupant = keeper.occupant(Map.of("attic", weak), "attic");

if (occupant instanceof PolyGlueResult.Success<PolyGlueWeakRef<Darkroom>, String> found) {
    Darkroom locked = found.value().lock();
}
```

☕ **Java · Receive and Return Lists and Results of Weak References**

```java
@Override
public List<PolyGlueWeakRef<Darkroom>> line(List<PolyGlueWeakRef<Darkroom>> rooms) {
    List<PolyGlueWeakRef<Darkroom>> reversed = new ArrayList<>(rooms);
    Collections.reverse(reversed);
    return reversed;
}

@Override
public PolyGlueResult<PolyGlueWeakRef<Darkroom>, String> first(List<PolyGlueWeakRef<Darkroom>> rooms) {
    return rooms.isEmpty() ? PolyGlueResult.failure("nobody") : PolyGlueResult.success(rooms.get(0));
}
```

A record field holds lists, maps and results of weak references the same way.

📄 **IDL · Group Darkrooms Weakly in a Record**

```idl
record Crowd {
    members: list<WeakRef<Darkroom>>;
    rooms: map<string, WeakRef<Darkroom>>;
    lead: Result<WeakRef<Darkroom>, string>;
}
```

☕ **Java · Regroup a Crowd**

```java
Crowd crowd = new Crowd(List.of(weak, backup), Map.of("attic", weak), PolyGlueResult.success(backup));
Crowd regrouped = keeper.regroup(crowd);
Darkroom first = regrouped.members().get(0).lock();
```

Async operations pass weak references the same way, directly and inside records, in both directions.

📄 **IDL · Await Weak Darkrooms**

```idl
interface Bank +cpp {
    async noticeLater(room: WeakRef<Darkroom>): WeakRef<Darkroom>;
    async regroupLater(lead: WeakRef<Darkroom>, crowd: Crowd): Crowd;
}

interface Retoucher +java {
    async regroupLater(lead: WeakRef<Darkroom>, crowd: Crowd): Crowd;
}
```

☕ **Java · Regroup a Crowd Later**

```java
@Override
public CompletableFuture<Crowd> regroupLater(PolyGlueWeakRef<Darkroom> lead, Crowd crowd) {
    return CompletableFuture.supplyAsync(() -> new Crowd(List.copyOf(crowd.members()), crowd.rooms(), PolyGlueResult.success(lead)));
}
```

☕ **Java · Await Weak Darkrooms**

```java
Bank bank = Bank.create();
PolyGlueWeakRef<Darkroom> noticed = bank.noticeLater(weak).get(5, TimeUnit.SECONDS);
Crowd regrouped = bank.regroupLater(weak, crowd).get(5, TimeUnit.SECONDS);
```

Streams pass weak references the same way, as items and inside the records they stream, in both directions.

📄 **IDL · Stream Weak Darkrooms**

```idl
interface Bank +cpp {
    members(crowd: Crowd): Stream<WeakRef<Darkroom>>;
}

interface Retoucher +java {
    members(crowd: Crowd): Stream<WeakRef<Darkroom>>;
}
```

☕ **Java · Stream the Members**

```java
@Override
public Flow.Publisher<PolyGlueWeakRef<Darkroom>> members(Crowd crowd) {
    return new CountingPublisher<>(crowd.members().size(), index -> crowd.members().get((int) index), null);
}
```

☕ **Java · Read Weak Darkrooms**

```java
Collector<PolyGlueWeakRef<Darkroom>> collector = new Collector<>(Integer.MAX_VALUE);
bank.members(crowd).subscribe(collector);
List<PolyGlueWeakRef<Darkroom>> members = collector.await().items();
```

## 🚨 Errors

A failed call throws `PolyGlueRuntimeError`, whose `getStatus()` returns a `PolyGlueStatus` such as `PolyGlueStatus.InvalidArgument`. A Java implementation that throws `PolyGlueRuntimeError` reports its status to the caller, and any other exception becomes `PolyGlueStatus.ProviderFailed`. `getDetails()` returns the failing operation, the phase and the safe message the other side published, and `getMessage()` is that message. A Java implementation's exception message reaches the caller the same way.
