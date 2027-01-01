# 🟪 PolyGlue for C#

PolyGlue generates C# for .NET 11. Your C# code calls C++ objects directly, passes C# objects to C++, and shares services with every other language. The code below comes from [examples/csharp](../../examples/csharp), which CI builds and runs on Linux and Windows.

## ⚙️ Configure

📄 **YAML · Declare the Ledger Module**

```yaml
module:
  name: ledger
sources: [ledger.idl]
targets:
  cpp:
    namespace: app::ledger
  csharp:
    namespace: Books
```

- `targets.csharp.namespace` sets the C# namespace. The default is the module name in PascalCase.
- `module.binary`, or `project.binary` in a project file, sets the name of the app binary. The default is the module name in snake_case, here `ledger`. See [The App Binary](../configuration.md#-the-app-binary).

A type cannot have the same name as a part of its namespace, because C# code that imports the namespace could not reach it. The generator reports `CSHARP_NAME_COLLISION` and you set another namespace. It reports the same error for the few other names C# cannot express, such as a type named `Internal`, a record field named `clone`, an operation named `dispose` or a variant case named `Value`. Rename those with `@csharp.name`.

## 🛠️ Generate and Build

💻 **Shell · Write the Support and the Code**

```bash
polyglue support --config module.yaml
polyglue generate --config module.yaml
```

📁 **Files · The Generated Code and the Support**

```text
generated/
  csharp/                Your C# API, one .cs file per type
    Internal/            The code that registers the module when the app starts
  cpp/ledger/            The C++ headers your C++ code implements
  bridge/                The C++ code that connects both sides
  support/               The PolyGlue support, one copy for the app
    csharp/              ServiceRegistry, PolyGlueException and the rest, in C#
    core/  c/  cpp/  wire/  cmake/
```

You read the files in `csharp` and `cpp/ledger`. The file of a type also has the code that converts it, in the namespace `Books.Internal`, which your code never imports. `Internal` and `bridge` compile with your app, and you never open them.

Your build does two things: CMake builds the native library, and .NET compiles the C# code.

### 🔨 Build the Native Library

C# does not load C++ code by itself. You build one native library, the app binary, with your C++ code and the generated C++ code. The generated C# opens it by name on the first call.

🛠️ **CMake · Build the App Binary**

```cmake
cmake_minimum_required(VERSION 3.25)
project(ledger LANGUAGES C CXX)

include(generated/support/cmake/polyglue.cmake)

add_library(ledger SHARED cpp/ledger.cpp)
polyglue_add_module(ledger generated LANGUAGES cpp csharp)
```

`polyglue_add_module` adds the generated C++ code of the module, its header folders and the support they need. Your C++ code includes the header of each declaration it uses, such as `#include <ledger/Bank.hpp>`. The file is `libledger.so` on Linux, `libledger.dylib` on macOS and `ledger.dll` on Windows. [CMake](../build-integration.md#-cmake) explains the function and lists what another build system compiles.

💻 **Shell · Build the App Binary and Run the App**

```bash
cmake -S . -B build/native -DCMAKE_BUILD_TYPE=Release
cmake --build build/native --config Release
dotnet run --configuration Release
```

### 🟣 Compile the C# Code

Your project file lists the generated code and the C# code of the support. It also copies the app binary to a `native` folder next to the program, where it never meets an assembly of the same name.

📄 **XML · Add the Generated Code to the Project File**

```xml
<PropertyGroup>
  <AllowUnsafeBlocks>true</AllowUnsafeBlocks>
  <EnableDefaultCompileItems>false</EnableDefaultCompileItems>
</PropertyGroup>

<ItemGroup>
  <Compile Include="app/**/*.cs" />
  <Compile Include="generated/csharp/**/*.cs" />
  <Compile Include="generated/support/csharp/**/*.cs" />
  <None Include="build/native/**/libledger.so;build/native/**/libledger.dylib;build/native/**/ledger.dll" CopyToOutputDirectory="PreserveNewest" Link="native/%(Filename)%(Extension)" />
</ItemGroup>
```

- **Unsafe code.** The support passes pointers to native code, so it needs `AllowUnsafeBlocks`.
- **Several modules.** All of them compile into the same .NET assembly. Add the `generated/csharp` folder of each module, and the support once. [.NET](../build-integration.md#-net) has the complete project file.
- **A missing binary.** The first call and every later one throw `PolyGlueException` with `PolyGlueStatus.MissingBinary`, and the message names the file.
- **An old binary.** The first call also checks that the binary was built from the same IDL as the C# code. When it was not, calls throw `PolyGlueException` with `PolyGlueStatus.IncompatibleContract`. Generate again and rebuild both.

The example app has four modules: `ledger`, `rates`, which `ledger` imports, and the shared `camera` and `subscriptions` samples. Its [CMake file](../../examples/csharp/cpp/CMakeLists.txt) and its [project file](../../examples/csharp/app/LedgerChecks.csproj) do all of this.

## 🔢 Types

| IDL | C# |
| --- | --- |
| `bool` | `bool` |
| `int8`, `int16`, `int32`, `int64` | `sbyte`, `short`, `int`, `long` |
| `uint8`, `uint16`, `uint32`, `uint64` | `byte`, `ushort`, `uint`, `ulong` |
| `float32`, `float64` | `float`, `double` |
| `string` | `string`, always valid UTF-8 |
| `bytes` | `byte[]`, copied in and out |
| `optional<T>` | `T?` |
| `array<T>`, and `list<T>` of numbers, `bool`, enums or flags | `T[]`, copied in and out |
| `list<T>` of anything else | `IReadOnlyList<T>` |
| `set<T>` | `IReadOnlySet<T>` |
| `map<K, V>` | `IReadOnlyDictionary<K, V>` |
| `date` | `DateOnly` |
| `time` | `TimeOnly`. The part below a microsecond is dropped |
| `timestamp` | `DateTimeOffset`, always in UTC when C# receives it |
| `duration` | `TimeSpan` |
| `uuid` | `Guid` |
| `Result<T, E>` | `PolyGlueResult<T, E>`, with the empty `ValueTuple` for a `void` success |
| `interface` | An `interface`. One that only other languages implement extends `IDisposable` |
| `callback` | A `delegate` |
| `Stream<T>` | `IAsyncEnumerable<T>` |
| `DataRef`, `DataView`, `MutableDataView` | `PolyGlueData` |
| `WeakRef<T>` | `PolyGlueWeakRef<T>` |
| `variant` | An abstract record whose cases are nested sealed records, such as `Discount.Percent` |
| `Page<Product>` | A sealed record named after its `specialize` name, such as `ProductPage`, or else after its arguments, such as `PageProduct` |
| `record` | a `sealed record` with one property per field, in the order of the IDL |
| `enum` | an `enum` of `int` |
| `flags` | a `[Flags]` `enum` of `uint` |

You can pass a `DateTimeOffset` of any time zone, and it crosses as the same instant. An instant counts microseconds, so a finer part is dropped and `DateTimeOffset.UtcNow` always converts. A `TimeSpan` counts units of 100 nanoseconds, and a duration native code sends with a finer part is rounded down to one. A `TimeSpan` longer than about 292 years fails with `PolyGlueStatus.InvalidArgument`. A native day or instant outside the years 1 to 9999 fails with `PolyGlueStatus.InvalidDescriptor`.

### 📦 Records

You create a record with its fields in the order of the IDL, and you can leave out the fields with a default. A record never changes. To get a changed one, copy it with `with`.

📄 **IDL · Describe a Receipt With Defaults**

```idl
record Receipt {
    payee: string;
    cents: int64 = 100;
    tags: list<string> = ["paid"];
    currency: string = "BRL";
    kind: Kind = Kind.Expense;
    rate: float32 = 0.25;
    note: optional<string> = null;
}
```

🟪 **C# · Create, Copy and Compare Receipts**

```csharp
var receipt = new Receipt("ana");
var larger = receipt with { Cents = 250 };
var same = receipt == new Receipt("ana");
```

A record holds the arrays and collections you give it and does not copy them, so do not change a list after you put it in a record. The collections C# receives are read-only. `null` in a field or an argument that is not optional throws `ArgumentNullException` when you pass the value to a call.

Records and variants compare by content with `==`, `Equals()` and `GetHashCode()`. Bytes, arrays and lists compare their items in order, and sets and maps compare regardless of order. All NaN values are equal, and `+0` differs from `-0`. A record that holds an interface, a callback, a `DataRef` or a weak reference compares that object by identity, and its collections by reference.

Every value is checked when it crosses. An enum value the IDL does not declare, a flags bit it does not declare and text with an unpaired surrogate fail with `PolyGlueStatus.InvalidArgument` before they reach your C++ code.

### 🔁 Overloads

Operations with the same name become C# overloads, also when a derived interface overloads an operation it inherits. C# ignores the `?` of a class type in a method signature, so two overloads whose parameters differ only that way, such as `string` and `optional<string>`, fail generation with `CSHARP_NAME_COLLISION`. `int32` and `optional<int32>` stay distinct.

📄 **IDL · Describe a Savings Account With a Formal Name**

```idl
interface Account +cpp +csharp {
    name(): string;
}

interface Savings : Account +cpp +csharp {
    name(formal: bool): string;
}
```

🟪 **C# · Implement Both Names**

```csharp
public sealed class HomeSavings : Savings
{
    public string Name() => "home";

    public string Name(bool formal) => formal ? "home savings" : Name();
}
```

🟪 **C# · Read Both Names**

```csharp
var name = savings.Name();
var formal = savings.Name(true);
```

## 🔌 Call C++

An IDL interface becomes a C# interface, or a static class when it has only static operations or constants. C# cannot implement an interface that only C++ implements (`+cpp`), so you get its objects from a static factory or from another call:

📄 **IDL · Describe the Ledger Interface**

```idl
interface Ledger +cpp {
    static create(owner: string): Ledger;
    add(entry: Entry): int32;
    find(title: string): optional<Entry>;
}
```

🟪 **C# · Add and Find an Entry in the Ledger**

```csharp
var ledger = Ledger.Create("Ana");
ledger.Add(new Entry("rent", new Amount(150_000, "BRL"), Kind.Expense, Marks.Starred, null, null, 0, 0));
var rent = ledger.Find("rent");
```

The C++ side defines the static operation:

🟦 **C++ · Define the Create Operation**

```cpp
std::shared_ptr<app::ledger::Ledger> app::ledger::Ledger::create(std::string holder) {
    return std::make_shared<CppLedger>(std::move(holder));
}
```

## 🔌 References Inside Values

A record field, an optional, a `Result`, a variant case or an element of a list or a value of a map can hold an interface reference. Each one works like a direct argument: C# lends its own objects for the call, and a reference C# receives keeps its object alive until the collector frees it.

🟪 **C# · Read the References a Branch Holds**

```csharp
var branch = Ledger.Branch();
var earned = branch.Vault.Earn(5);
var owed = branch.Loan is Loan loan ? loan.Owed() : 0;
```

## ♻️ Release a Reference

A reference to a C++ object keeps that object alive. You do not need to free it. When your code no longer uses the reference, the garbage collector finalizes it and PolyGlue releases the C++ object.

Call `Dispose()` only when the object holds something heavy, such as a camera, a file or a network connection, and you want it freed now instead of whenever the collector runs:

🟪 **C# · Release a Camera Ledger Right Away**

```csharp
var camera = Ledger.Create("Camera");
camera.Add(new Entry("rent", new Amount(150_000, "BRL"), Kind.Expense, Marks.Starred, null, null, 0, 0));
camera.Dispose();
```

`Dispose()` releases the native reference at once, and calling it again does nothing. After it, a call through the object throws `ObjectDisposedException`.

C# can also call `Dispose()` for you when a block ends. It does so when the block ends normally, when the code returns from inside it, and when an exception is thrown inside it. Use it for an object you need only for a short task.

A `using` declaration releases the object when the method or block that contains it ends:

🟪 **C# · Release a Ledger When the Method Ends**

```csharp
using var ledger = Ledger.Create("Ana");
ledger.Add(new Entry("rent", new Amount(150_000, "BRL"), Kind.Expense, Marks.Starred, null, null, 0, 0));
```

A `using` statement releases the object at its closing brace, so the rest of the method runs after the object is gone:

🟪 **C# · Release a Ledger When the Braces End**

```csharp
using (var ledger = Ledger.Create("Ana"))
{
    ledger.Add(new Entry("rent", new Amount(150_000, "BRL"), Kind.Expense, Marks.Starred, null, null, 0, 0));
}
```

An interface that only other languages implement extends `IDisposable`. One that C# can also implement does not, because your own class has nothing to release. Its references from other languages can still be released, so ask for `IDisposable`:

🟪 **C# · Release an Accountant of Another Language**

```csharp
var accountant = ServiceRegistry.Get<Accountant>();
(accountant as IDisposable)?.Dispose();
```

## 🧩 Implement in C#

You implement an interface that names C# (`+csharp`) or names no language:

📄 **IDL · Describe the Accountant Interface**

```idl
interface Accountant +cpp +csharp {
    onEntry(entry: Entry): void;
}
```

🟪 **C# · Implement the Accountant in C#**

```csharp
public sealed class RecordingAccountant : Accountant
{
    public List<string> Titles { get; } = new();

    public void OnEntry(Entry entry)
    {
        Titles.Add(entry.Title);
    }
}
```

Pass it to C++ as an argument, and C++ calls it during the call:

🟪 **C# · Watch the Ledger With an Accountant**

```csharp
ledger.Watch(new RecordingAccountant(), "rent");
```

C++ may call it from any thread. An exception you throw reaches the caller as `PolyGlueStatus.ProviderFailed`, and a `PolyGlueException` keeps its status. Either way the caller also gets the message.

When another language gives your object back, you get the same object and not a copy or a wrapper. Only `ServiceRegistry.Get` returns a reference of its own, which follows the service slot.

## 🗂️ Services

Every interface also has one process-wide service slot, shared with every language. Use it when you want one instance for the whole app:

🟪 **C# · Implement the Clock**

```csharp
public sealed class FixedClock(long now) : Clock
{
    public long Now() => now;
}
```

🟪 **C# · Set, Get and Clear the Clock Service**

```csharp
ServiceRegistry.Set<Clock>(new FixedClock(42));
var clock = ServiceRegistry.Get<Clock>();
ServiceRegistry.Clear<Clock>();
```

`Set` takes your own object when C# can implement the interface, or a reference you got from PolyGlue. The last set wins, and a call made while the slot is empty fails with `PolyGlueStatus.MissingService`.

`Close` detaches C# from the app binary. It clears the services C# set and waits until native code has released every C# object. The time is the longest wait. Every reference C# still holds then fails with `ClosedAttachment`, and the next use attaches C# again. Most programs never call it, because the process ends. [Detach a Language](../threading.md#-detach-a-language) explains when to use it.

🟪 **C# · Detach C#**

```csharp
ServiceRegistry.Close(TimeSpan.FromSeconds(5));
```

## 🗂️ Create a Service on First Use

Name your C# class in the IDL, and PolyGlue creates it the first time any language calls the service. You never call `Set` for it.

📄 **IDL · Name the C# Teller**

```idl
@csharp.implementation("LedgerChecks.CSharpTeller")
interface Teller +csharp {
    greet(name: string): string;
}
```

🟪 **C# · Implement the Teller**

```csharp
using Books;

namespace LedgerChecks;

public sealed class CSharpTeller : Teller
{
    public string Greet(string name)
    {
        return $"Olá, {name}";
    }
}
```

The class needs a public constructor without arguments, and the compiler checks that it implements the interface. C# lets native code create it after its first PolyGlue call, which most apps make at startup. If C++ calls the service before that, the call fails with `NotReady` and a message that says so. A constructor that throws fails the call with `ProviderFailed` and the exception's message, and the class is not created again.

## ⏳ Async Operations

An async operation of an interface implemented in another language returns a `Task`, and its name ends with `Async`. Only genuinely async operations get the suffix:

📄 **IDL · Describe the Bank Interface**

```idl
interface Bank +cpp {
    async settle(delay: int32): Amount;
}
```

🟪 **C# · Settle an Amount With the Bank**

```csharp
var bank = ServiceRegistry.Get<Bank>();
var amount = await bank.SettleAsync(3);
```

Each async method takes an optional `CancellationToken`. Cancelling asks native code to cancel the operation, and the task ends as cancelled when it settles that way. A token that is already cancelled returns a cancelled task, and the call never reaches native code. The task always completes on the thread pool.

A static operation can return an interface with async operations that C# only calls. `Create()` returns a new C++ object, and `Shared()` returns the one object the C++ code keeps.

📄 **IDL · Describe an HTTP Client**

```idl
interface HttpClient +cpp {
    static create(): HttpClient;
    static shared(): HttpClient;
    async fetch(url: string): HttpResponse;
}
```

🟪 **C# · Fetch a Page With the Shared Client**

```csharp
using HttpClient = Books.HttpClient;

var response = await HttpClient.Shared().FetchAsync("https://example.com");
```

A new .NET project already imports `System.Net.Http`, which has an `HttpClient` of its own. The `using` line says that the name means the one of your module.

[Program.cs](../../examples/csharp/app/Program.cs) checks `Create()` and `Shared()` on the C++ bank.

A `static async` operation of a C++ interface is a static method that returns a `Task`, so you call it without an instance. It also takes an optional `CancellationToken`.

📄 **IDL · Describe a Bank That Audits Later**

```idl
interface Bank +cpp {
    static async audit(cents: int64): string;
}
```

🟪 **C# · Audit an Amount**

```csharp
var report = await Bank.AuditAsync(250);
```

### ⏳ Implement Async Operations in C#

A C# class implements an async operation with a method that returns a `Task`. Its last parameter is a `CancellationToken`, which is cancelled when the caller cancels the call.

📄 **IDL · Describe an Exchange That C# Implements**

```idl
@csharp.implementation("LedgerChecks.CSharpExchange")
interface Exchange +csharp {
    async quote(currency: string): Amount;
}
```

🟪 **C# · Implement the Exchange**

```csharp
public sealed class CSharpExchange : Exchange
{
    public async Task<Amount> QuoteAsync(string currency, CancellationToken cancellationToken)
    {
        await Task.Delay(10, cancellationToken);
        return new Amount(520, currency);
    }
}
```

🟪 **C# · Ask the Exchange for a Quote**

```csharp
var quote = await ServiceRegistry.Get<Exchange>().QuoteAsync("BRL");
```

The task can finish on any thread. A task that throws `PolyGlueException` fails the call with its status, a cancelled task fails it with `Cancelled`, and any other exception fails it with `ProviderFailed`. The caller also gets the message of the exception. Only `NotReady` and `DrainPending` become `ProviderFailed`, because they describe a call that is not over. [CSharpExchange.cs](../../examples/csharp/app/CSharpExchange.cs) is the class the example checks.

### 🔗 Interfaces Inside Async Values

An async operation also takes and returns interfaces inside a list, a record, an optional, a map, a `Result` or a variant, in both directions. PolyGlue keeps each one alive until the operation ends, so you do not need to hold them. [Program.cs](../../examples/csharp/app/Program.cs) checks both directions.

📄 **IDL · Describe a Ticker and an Exchange That Pass Tellers**

```idl
record Booth {
    teller: Teller;
    window: int32;
}

interface Ticker +cpp {
    async seat(booths: list<Booth>): optional<Booth>;
}

interface Exchange +csharp {
    async staff(booth: Booth): list<Teller>;
}
```

🟪 **C# · Seat Two Tellers**

```csharp
var booth = await ticker.SeatAsync([new Booth(new CSharpTeller(), 1), new Booth(new CSharpTeller(), 2)]);
```

🟪 **C# · Staff a Booth With a Task**

```csharp
public async Task<IReadOnlyList<Teller>> StaffAsync(Booth booth, CancellationToken cancellationToken)
{
    await Task.Yield();
    return [booth.Teller];
}
```

## 📞 Callbacks

A `callback` is a C# delegate. You pass a lambda or a method, and C++ calls it within its lifetime.

📄 **IDL · Describe a Scheduler That Reports Progress**

```idl
callback Progress(done: int32, total: int32): bool;

interface Scheduler +cpp {
    static create(): Scheduler;
    run(steps: int32, progress: Progress): int32;
    keep(@ownership("retained") progress: Progress): void;
}
```

🟪 **C# · Run a Task and Report Progress**

```csharp
var scheduler = Scheduler.Create();
var done = scheduler.Run(5, (done, total) => done < 3);
scheduler.Keep((done, total) => done == total);
```

A scoped callback, the default, works only during the call. If C++ keeps it and calls it later, the call fails with `PolyGlueStatus.StaleHandle`. A `retained` callback stays callable until C++ drops it. An exception your delegate throws fails the C++ call with `PolyGlueStatus.ProviderFailed` and its message.

A C# implementation receives C++ functions as delegates too. It calls a scoped one only during its operation and may keep a retained one:

🟪 **C# · Keep a Retained Progress From C++**

```csharp
public sealed class CountingAuditor : Auditor
{
    public static Progress? Followed { get; private set; }

    public void Follow(Progress progress)
    {
        Followed = progress;
    }
}
```

### 🔖 Interfaces in Callbacks

A callback takes and returns interface references. A C# delegate may keep a reference it receives after the call. This code comes from [examples/csharp](../../examples/csharp).

📄 **IDL · Describe Callbacks That Pass Stamps**

```idl
callback Inspect(stamp: Stamp): string;

callback Carve(text: string): Stamp;

interface Scheduler +cpp {
    inspect(inspect: Inspect): string;
    carve(carve: Carve): string;
}
```

🟪 **C# · Inspect and Carve Stamps**

```csharp
var mark = scheduler.Inspect(stamp => stamp.Mark());
var carved = scheduler.Carve(text => new CSharpStamp(text + "?"));
```

🟪 **C# · Read the Stamp a C++ Function Returns**

```csharp
public string StampWith(Carve carve)
{
    return carve("late").Mark();
}
```

### ↩️ Returned Callbacks

An operation can return a callback. The caller owns it, so it may keep the delegate and call it later. This code comes from [examples/csharp](../../examples/csharp).

📄 **IDL · Describe an Exchange That Returns a Caption**

```idl
callback Caption(title: string): string;

interface Exchange +csharp {
    titler(prefix: string): Caption;
}
```

🟪 **C# · Return a Caption Delegate**

```csharp
public Caption Titler(string prefix)
{
    return title => prefix + title;
}
```

🟪 **C# · Call the Returned Pacer Later**

```csharp
var pace = scheduler.Pacer(2);
var goesOn = pace(1, 3);
```

### ❔ Optional Callbacks

An operation can take an optional callback as a nullable delegate. Pass `null` for no callback. A present callback has the lifetime of its parameter. This code comes from [examples/csharp](../../examples/csharp).

📄 **IDL · Describe an Exchange That Takes an Optional Caption**

```idl
interface Exchange +csharp {
    recaption(title: string, caption: optional<Caption>): string;
}
```

🟪 **C# · Caption the Title With an Optional Delegate**

```csharp
public string Recaption(string title, Caption? caption)
{
    return caption is null ? title : caption(title);
}
```

🟪 **C# · Pass No Delegate, Then One**

```csharp
var quiet = scheduler.Maybe(3, null);
var counted = scheduler.Maybe(3, (done, total) => done != 2);
```

### 🪆 Callbacks That Take Callbacks

A callback can take a callback or return one. A callback it receives lasts for that call, and a callback it returns belongs to the caller.

📄 **IDL · Describe a Survey and a Brand**

```idl
callback Progress(done: int32, total: int32): bool;
callback Caption(title: string): string;
callback Survey(count: int32, progress: Progress): int32;
callback Brand(prefix: string): Caption;

interface Exchange +csharp {
    survey(count: int32, survey: Survey): int32;
    brand(brand: Brand): string;
}
```

🟪 **C# · Hand the Survey a Progress Delegate**

```csharp
public int Survey(int count, Survey survey)
{
    return survey(count, (done, total) => done % 2 == 1);
}

public string Brand(Brand brand)
{
    return brand("<")("x");
}
```

🟪 **C# · Pass a Survey and a Brand**

```csharp
var accepted = scheduler.Survey(4, (count, progress) => Enumerable.Range(1, count).Count(done => progress(done, count)));
var branded = scheduler.Brand(prefix => title => prefix + title);
```

### 🧺 Callbacks in Values

A record, a list, an optional value or a `Result` can hold callbacks, also in async operations. Whoever reads such a value owns its callbacks, so it may keep them and call them later. A record that holds a callback compares its callbacks by identity.

📄 **IDL · Describe an Envelope That Holds Caption Callbacks**

```idl
callback Caption(title: string): string;

record Envelope {
    name: string;
    caption: Caption;
    spare: optional<Caption>;
}

interface Exchange +csharp {
    envelope(prefix: string): Envelope;
    seal(envelope: Envelope): string;
    reseal(title: string): string;
    captions(prefixes: list<string>): list<Caption>;
    attempt(prefix: string): Result<Caption, Refusal>;
}
```

🟪 **C# · Return and Keep Caption Delegates Inside Values**

```csharp
private Envelope? sealedEnvelope;

private Caption Titler(string prefix) => title => prefix + title;

public Envelope Envelope(string prefix)
{
    return new Envelope("csharp", title => prefix + title, title => title + "?");
}

public string Seal(Envelope envelope)
{
    sealedEnvelope = envelope;
    return envelope.Caption("w");
}

public IReadOnlyList<Caption> Captions(IReadOnlyList<string> prefixes)
{
    return prefixes.Select(Titler).ToArray();
}

public PolyGlueResult<Caption, Refusal> Attempt(string prefix)
{
    return prefix.Length > 0 ? PolyGlueResult<Caption, Refusal>.Success(Titler(prefix)) : PolyGlueResult<Caption, Refusal>.Failure(Refusal.Frozen);
}
```

🟪 **C# · Pass an Envelope and Call the Callbacks a Value Holds**

```csharp
scheduler.Seal(new Envelope("csharp", title => title + "!", null));
var envelope = scheduler.Envelope("#");
var captioned = envelope.Caption("x");
var captions = scheduler.Captions(["a", "b"]);
var attempted = scheduler.Attempt("t");
```

A variant case and a map value hold callbacks the same way, and their reader owns them.

📄 **IDL · Describe a Seal and a Board of Captions**

```idl
variant Seal {
    Plain: string;
    Captioned: Caption;
}

interface Exchange +csharp {
    sealOf(prefix: string): Seal;
    boards(prefixes: list<string>): map<string, Caption>;
}
```

🟪 **C# · Return Captions in a Variant and a Map**

```csharp
public Seal SealOf(string prefix)
{
    return new Seal.Captioned(title => prefix + title);
}

public IReadOnlyDictionary<string, Caption> Boards(IReadOnlyList<string> prefixes)
{
    return prefixes.ToDictionary(prefix => prefix, prefix => (Caption)(title => prefix + title));
}
```

🟪 **C# · Call the Captions a Variant and a Map Hold**

```csharp
var captioned = scheduler.SealOf("#") is Seal.Captioned sealOf ? sealOf.Value("x") : "";
var boards = scheduler.Boards(["m", "n"]);
var boarded = boards["m"]("x");
```

### 🔁 Callbacks in Async Operations

An async operation takes delegates too. The operation keeps a plain callback until the implementation finishes the operation, so the implementation may call it from another thread meanwhile, and a call after that fails with `PolyGlueStatus.StaleHandle`. An async operation also takes optional callbacks and completes with a callback that the caller owns. This code comes from [examples/csharp](../../examples/csharp).

📄 **IDL · Describe a Settlement That Reports Progress Later**

```idl
interface Ticker +cpp {
    async settle(steps: int32, progress: Progress): int32;
}

interface Exchange +csharp {
    async track(legs: int32, progress: Progress): int32;
}
```

🟪 **C# · Settle While Checking the Progress**

```csharp
var settled = await ticker.SettleAsync(4, (done, total) => done < 3);
```

🟪 **C# · Report Each Leg From an Async Method**

```csharp
public async Task<int> TrackAsync(int legs, Progress progress, CancellationToken cancellationToken)
{
    var done = 0;

    while (done < legs && progress(done + 1, legs))
    {
        await Task.Yield();
        done++;
    }

    return done;
}
```

📄 **IDL · Describe a Pace That Arrives Later**

```idl
interface Ticker +cpp {
    async pacing(step: int32): Progress;
}
```

🟪 **C# · Keep the Progress Callback**

```csharp
var pacing = await ticker.PacingAsync(2);
Console.WriteLine(pacing(1, 3));
```

🟪 **C# · Complete With a Progress Callback**

```csharp
public async Task<Progress> PacingAsync(int step, CancellationToken cancellationToken)
{
    await Task.Yield();
    return (done, total) => done + step <= total;
}
```

### ⏳ Async Callbacks

An `async callback` is a delegate that returns a `Task`. Its last parameter is a `CancellationToken`, which is cancelled when the caller stops waiting. The [IDL feature guide](../idl-feature-guide.md#-async-callbacks) shows a full example in every language.

## 🌊 Read Streams

A `Stream<T>` result is an `IAsyncEnumerable<T>`, so you read it with `await foreach`. It asks C++ for one item at a time, so the producer never runs ahead of your loop. Items can be any type, including interface references and `DataRef` buffers, which you may keep after the loop.

📄 **IDL · Describe a Payment Feed**

```idl
interface Ticker +cpp {
    static create(): Ticker;
    payments(count: int32): Stream<Amount>;
    async replay(count: int32): Stream<int32>;
}
```

🟪 **C# · Read the Payments**

```csharp
var ticker = Ticker.Create();

await foreach (var payment in ticker.Payments(3))
{
    Console.WriteLine(payment.Cents);
}
```

An async operation returns the stream in a `Task`, so you await it first:

🟪 **C# · Read a Stream From an Async Operation**

```csharp
await foreach (var item in await ticker.ReplayAsync(3))
{
    Console.WriteLine(item);
}
```

Leaving the loop with `break` stops the producer. To stop from outside the loop, pass a token with `WithCancellation`, and the loop throws `OperationCanceledException` when you cancel it. A stream that C++ ends with a failure throws `PolyGlueException` with that status and the message the producer gave. You can read a stream once, and a second loop over the same stream throws `PolyGlueException` with `PolyGlueStatus.StaleHandle`. The collector releases a stream you never read.

🟪 **C# · Stop Reading When a Token Is Cancelled**

```csharp
using var cancellation = new CancellationTokenSource(TimeSpan.FromSeconds(5));

await foreach (var payment in ticker.Payments(1000).WithCancellation(cancellation.Token))
{
    Console.WriteLine(payment.Cents);
}
```

### 🌊 Produce Streams in C#

An interface that C# implements returns a stream as an `IAsyncEnumerable<T>`, so a C# class produces one with an `async` iterator. PolyGlue asks the iterator for the next item only when the reader wants one, and it runs on .NET continuations, without a thread of its own.

📄 **IDL · Describe an Auditor That C# Implements**

```idl
interface Auditor +cpp +csharp {
    tally(count: int32): Stream<Amount>;
}
```

🟪 **C# · Produce the Amounts**

```csharp
public sealed class CountingAuditor : Auditor
{
    public async IAsyncEnumerable<Amount> Tally(int count)
    {
        for (var step = 1; step <= count; step++)
        {
            await Task.Yield();
            yield return new Amount(step, "EUR");
        }
    }
}
```

🟦 **C++ · Read the Amounts**

```cpp
auto amounts = polyglue::ServiceRegistry::get<app::ledger::Auditor>()->tally(3).subscribe();

while (const auto amount = amounts.next()) {
    std::cout << amount->cents << amount->currency << "\n";
}
```

An item can also hold interfaces and `PolyGlueData` buffers, directly or inside a record, an optional, a list, a map, a `Result` or a variant, in both directions. Each item holds its own references, so the iterator may drop its own after it yields the item.

📄 **IDL · Stream Attachments in Both Directions**

```idl
interface Exchange +csharp {
    async clippings(count: int32): Stream<Attachment>;
}

interface Ticker +cpp {
    prints(): Stream<Attachment>;
}
```

🟪 **C# · Stream New Attachments to C++**

```csharp
public async Task<IAsyncEnumerable<Attachment>> ClippingsAsync(int count, CancellationToken cancellationToken)
{
    await Task.Yield();
    return Clippings(count);
}

private static async IAsyncEnumerable<Attachment> Clippings(int count)
{
    for (var index = 0; index < count; index++)
    {
        await Task.Yield();
        yield return new Attachment($"clip {index}", PolyGlueData.Copy([(byte)index, 7]));
    }
}
```

🟪 **C# · Read the Attachments C++ Streams**

```csharp
await foreach (var print in ticker.Prints())
{
    Console.WriteLine($"{print.Title} has {print.Image.ToArray().Length} bytes");
}
```

An async operation returns a `Task<IAsyncEnumerable<T>>`. When the reader stops early, PolyGlue disposes your iterator, so its `finally` blocks run. An iterator that waits for its own source also needs to know at once. Give it a token parameter with `[EnumeratorCancellation]`, which PolyGlue cancels when the reader leaves, and pass the token to whatever the iterator waits for. Without it, the iterator stops only after its current wait ends.

🟪 **C# · Stop a Quiet Stream When Its Reader Leaves**

```csharp
using System.Runtime.CompilerServices;

private static async IAsyncEnumerable<Amount> Waiting([EnumeratorCancellation] CancellationToken cancellationToken = default)
{
    try
    {
        yield return new Amount(1, "EUR");
        await Task.Delay(Timeout.Infinite, cancellationToken);
    }
    finally
    {
        WaitStopped.TrySetResult();
    }
}
```

An iterator that throws `PolyGlueException` ends the stream with that status, and any other exception ends it with `ProviderFailed`. Either way the reader receives the exception's message. An item that cannot be sent, such as text with half a surrogate pair, also ends the stream with `ProviderFailed` and the reason.

## 🧱 Share Buffers

`DataView`, `MutableDataView` and `DataRef` map to `PolyGlueData` from the `PolyGlue` namespace. It owns one reference to shared native bytes. A call lends the buffer, and C++ reads or writes the bytes in place without a copy. A returned `DataRef` is a new `PolyGlueData` that shares the same bytes.

📄 **IDL · Describe a Receipt Scanner**

```idl
interface Scanner +cpp {
    static create(): Scanner;
    checksum(receipt: DataView): uint32;
    invert(receipt: MutableDataView): void;
    blank(size: int32): DataRef;
}
```

🟪 **C# · Invert a Receipt Image**

```csharp
var scanner = Scanner.Create();
var receipt = PolyGlueData.Copy([1, 2, 3, 250]);
scanner.Invert(receipt);
var inverted = receipt.ToArray();
```

A `DataRef` also crosses inside a record, an optional, a list, a map value and a `Result`, in both directions, and directly or inside these values as an argument or result of an async operation. The operation keeps every one of them until it ends, so an implementation may keep them too.

📄 **IDL · Mount Attachments Asynchronously**

```idl
record Attachment {
    title: string;
    image: DataRef;
}

interface Exchange +csharp {
    async mount(attachments: list<Attachment>): optional<Attachment>;
}

interface Ticker +cpp {
    async album(attachment: Attachment): list<Attachment>;
}
```

🟪 **C# · Mount the Attachments C++ Passes**

```csharp
public async Task<Attachment?> MountAsync(IReadOnlyList<Attachment> attachments, CancellationToken cancellationToken)
{
    await Task.Yield();
    return attachments.Count == 0 ? null : new Attachment(attachments[^1].Title + " mounted", attachments[^1].Image);
}
```

🟪 **C# · Build an Album in C++**

```csharp
var album = await ticker.AlbumAsync(new Attachment("noon", PolyGlueData.Copy([4, 5, 6])));
```

`PolyGlueData.Copy()`, `ToArray()` and `Write()` are the only copies, and `PolyGlueData.CopyCount()` counts them. `Allocate(size)` makes zero-filled bytes and `Slice(offset, length)` shares a range. Bytes that another owner also holds, such as a `DataRef` that C++ kept, are read-only, and `Write()` fails with `PolyGlueStatus.InvalidState`.

The collector releases the bytes when nothing uses the `PolyGlueData`. Call `Dispose()` to free a large buffer at once, for example after you upload a receipt. A buffer used after `Dispose()` throws `ObjectDisposedException`.

🟪 **C# · Free the Buffer at the End of a Block**

```csharp
using var receipt = PolyGlueData.Copy([1, 2, 3, 250]);
scanner.Invert(receipt);
```

### 🧾 Receive Buffers in a C# Implementation

A C# implementation receives a `DataView` or `MutableDataView` as a `PolyGlueData` that reads or writes the caller's bytes in place. The caller lends the bytes only for the call, so a `PolyGlueData` kept after the call fails with `PolyGlueStatus.StaleHandle`. A `DataRef` it receives is its own reference, which it may keep, and a `DataRef` it returns shares its bytes with the caller.

📄 **IDL · Describe a Receipt Auditor**

```idl
interface Auditor +cpp +csharp {
    weigh(receipt: DataView): uint32;
    mark(receipt: MutableDataView): void;
    archive(receipt: DataRef): void;
    archived(): DataRef;
}
```

🟪 **C# · Implement the Auditor**

```csharp
public sealed class ReceiptAuditor : Auditor
{
    private PolyGlueData? storedArchived;

    public uint Weigh(PolyGlueData receipt) => (uint)receipt.ToArray().Sum(item => item);

    public void Mark(PolyGlueData receipt) => receipt.Write([7]);

    public void Archive(PolyGlueData receipt) => storedArchived = receipt;

    public PolyGlueData Archived() => storedArchived ?? PolyGlueData.Allocate(0);
}
```

🟦 **C++ · Lend a Receipt to the Auditor**

```cpp
const auto auditor = polyglue::ServiceRegistry::get<app::ledger::Auditor>();
std::vector<std::uint8_t> receipt{1, 2, 3, 250};
const auto weight = auditor->weigh(receipt);
auditor->mark(receipt);
auditor->archive(polyglue::DataRef::copy(receipt));
```

A C# delegate passed as a callback receives buffers the same way.

🟪 **C# · Tint a Receipt in a Delegate**

```csharp
var tinted = Scanner.Tint((receipt, stamp) =>
{
    var offset = stamp.ToArray()[0];
    receipt.Write(receipt.ToArray().Select(value => (byte)(value + offset)).ToArray());
    return PolyGlueData.Copy([4, 2]);
});
```

## 🪶 Weak References

`WeakRef<T>` names an implementation without keeping it alive. It becomes `PolyGlueWeakRef<T>`, and `Lock()` returns the implementation while some owner still holds it, or `null` after the last owner has gone. A weak reference crosses as a parameter, a result, a record field, an optional value, a list element, a map value and a `Result` value, in synchronous and async operations and in streams, in both directions. This code comes from [examples/csharp](../../examples/csharp).

📄 **IDL · Remember a Scanner Weakly**

```idl
record Sighting {
    name: string;
    target: WeakRef<Scanner>;
    backup: optional<WeakRef<Scanner>>;
}

interface Spotter +csharp {
    notice(scanner: WeakRef<Scanner>): WeakRef<Scanner>;
    redirect(scanner: WeakRef<Scanner>, sighting: Sighting): Sighting;
}

interface Scanner +cpp {
    static create(): Scanner;
    remember(scanner: WeakRef<Scanner>): void;
    recall(): WeakRef<Scanner>;
    resight(sighting: Sighting): Sighting;
}
```

🟦 **C++ · Keep a Weak Scanner**

```cpp
void remember(polyglue::WeakRef<Scanner> scanner) override {
    storedRemembered = std::move(scanner);
}

polyglue::WeakRef<Scanner> recall() override {
    return storedRemembered;
}
```

🟪 **C# · Hand C++ a Weak Scanner**

```csharp
var scanner = Scanner.Create();
var keeper = Scanner.Create();
var weak = new PolyGlueWeakRef<Scanner>(scanner);
keeper.Remember(weak);
var sighted = keeper.Resight(new Sighting("door", weak, null));
var locked = sighted.Target.Lock();
```

🟪 **C# · Receive and Return Weak Scanners in an Implementation**

```csharp
private PolyGlueWeakRef<Scanner>? noticed;

public PolyGlueWeakRef<Scanner> Notice(PolyGlueWeakRef<Scanner> scanner)
{
    noticed = scanner;
    return scanner;
}

public Sighting Redirect(PolyGlueWeakRef<Scanner> scanner, Sighting sighting)
{
    return new Sighting(sighting.Name + " redirected", scanner, sighting.Target);
}
```

Lists, dictionaries and results hold weak references too, and each one stays weak.

📄 **IDL · Line Up Scanners Weakly**

```idl
interface Spotter +csharp {
    line(scanners: list<WeakRef<Scanner>>): list<WeakRef<Scanner>>;
    first(scanners: list<WeakRef<Scanner>>): Result<WeakRef<Scanner>, string>;
}

interface Scanner +cpp {
    occupant(named: map<string, WeakRef<Scanner>>, name: string): Result<WeakRef<Scanner>, string>;
}
```

🟪 **C# · Find the Scanner of a Name**

```csharp
var named = new Dictionary<string, PolyGlueWeakRef<Scanner>> { ["attic"] = weak };
var occupant = keeper.Occupant(named, "attic");

if (occupant.IsSuccess)
{
    var locked = occupant.Value.Lock();
}
```

🟪 **C# · Receive and Return Lists and Results of Weak References**

```csharp
public IReadOnlyList<PolyGlueWeakRef<Scanner>> Line(IReadOnlyList<PolyGlueWeakRef<Scanner>> scanners)
{
    return scanners.Reverse().ToList();
}

public PolyGlueResult<PolyGlueWeakRef<Scanner>, string> First(IReadOnlyList<PolyGlueWeakRef<Scanner>> scanners)
{
    return scanners.Count > 0 ? PolyGlueResult<PolyGlueWeakRef<Scanner>, string>.Success(scanners[0]) : PolyGlueResult<PolyGlueWeakRef<Scanner>, string>.Failure("nobody");
}
```

A record field holds lists, maps and results of weak references the same way.

📄 **IDL · Group Scanners Weakly in a Record**

```idl
record Crowd {
    members: list<WeakRef<Scanner>>;
    rooms: map<string, WeakRef<Scanner>>;
    lead: Result<WeakRef<Scanner>, string>;
}
```

🟪 **C# · Regroup a Crowd**

```csharp
var named = new Dictionary<string, PolyGlueWeakRef<Scanner>> { ["attic"] = weak };
var backup = new PolyGlueWeakRef<Scanner>(keeper);
var crowd = new Crowd([weak, backup], named, PolyGlueResult<PolyGlueWeakRef<Scanner>, string>.Success(backup));
var regrouped = keeper.Regroup(crowd);
var first = regrouped.Members[0].Lock();
```

Async operations pass weak references the same way, directly and inside records, in both directions.

📄 **IDL · Await Weak Scanners**

```idl
interface Ticker +cpp {
    async noticeLater(scanner: WeakRef<Scanner>): WeakRef<Scanner>;
    async regroupLater(lead: WeakRef<Scanner>, crowd: Crowd): Crowd;
}

interface Spotter +csharp {
    async regroupLater(lead: WeakRef<Scanner>, crowd: Crowd): Crowd;
}
```

🟪 **C# · Regroup a Crowd Later**

```csharp
public async Task<Crowd> RegroupLaterAsync(PolyGlueWeakRef<Scanner> lead, Crowd crowd, CancellationToken cancellationToken)
{
    await Task.Yield();
    return new Crowd(crowd.Members.Reverse().ToList(), crowd.Rooms, PolyGlueResult<PolyGlueWeakRef<Scanner>, string>.Success(lead));
}
```

🟪 **C# · Await Weak Scanners**

```csharp
var ticker = Ticker.Create();
var noticed = await ticker.NoticeLaterAsync(weak);
var regrouped = await ticker.RegroupLaterAsync(weak, crowd);
```

Streams pass weak references the same way, as items and inside the records they stream, in both directions.

📄 **IDL · Stream Weak Scanners**

```idl
interface Ticker +cpp {
    members(crowd: Crowd): Stream<WeakRef<Scanner>>;
}

interface Spotter +csharp {
    members(crowd: Crowd): Stream<WeakRef<Scanner>>;
}
```

🟪 **C# · Stream the Members**

```csharp
public async IAsyncEnumerable<PolyGlueWeakRef<Scanner>> Members(Crowd crowd)
{
    foreach (var member in crowd.Members)
    {
        await Task.Yield();
        yield return member;
    }
}
```

🟪 **C# · Read Weak Scanners**

```csharp
var members = new List<PolyGlueWeakRef<Scanner>>();

await foreach (var member in ticker.Members(crowd))
{
    members.Add(member);
}
```

`new PolyGlueWeakRef<T>(reference)` takes a reference you got from PolyGlue, such as the scanner C++ created. An object of your own class has no native owner, so it fails with `PolyGlueStatus.InvalidArgument`. The object `Lock()` returns is a strong reference, so the implementation stays alive until you dispose it or the collector frees it. The weak reference has its own `Dispose()`, which frees the weak ticket at once and never affects the implementation.

🟪 **C# · Dispose a Weak Reference With `using`**

```csharp
using var weak = new PolyGlueWeakRef<Scanner>(scanner);
keeper.Remember(weak);
```

## 📥 Import Another Module

A module can use the records, enums and interfaces of another module of the app. Every module keeps its own namespace, and all of them compile into one native library and one .NET assembly with one copy of the support.

📄 **IDL · Use the Rates of Another Module**

```idl
import rates.{Rate, RateSource};

interface Ledger +cpp {
    static spot(pair: string): Rate;
    static ask(source: RateSource, pair: string): int32;
}
```

🟪 **C# · Implement the Imported Rate Source**

```csharp
public sealed class CSharpRateSource : RateSource
{
    public Rate Current(string pair)
    {
        return new Rate(pair, 5400, Quote.Forward);
    }
}
```

🟪 **C# · Use the Imported Types**

```csharp
var spot = Ledger.Spot("BRL/EUR");
var basis = Ledger.Ask(new CSharpRateSource(), "USD/BRL");
```

A type may have the name of a type its module imports, because each module has its own namespace. Your own files add `using Forex;`, the namespace the [rates module](../../examples/csharp/rates/module.yaml) sets. A module cannot share a namespace with a module it imports. The generator reports `CSHARP_NAME_COLLISION` and you set another namespace.

### 🧬 Inherit an Interface of Another Module

📄 **IDL · Describe a Spot Source That Inherits the Rates Source**

```idl
import rates.{Rate, RateSource};

interface SpotSource : RateSource +cpp +csharp {
    spread(): int32;
}
```

🟪 **C# · Implement a Spot Source**

```csharp
public sealed class CSharpSpotSource : SpotSource
{
    public Rate Current(string pair)
    {
        return new Rate(pair, 5300, Quote.Spot);
    }

    public int Spread()
    {
        return 3;
    }
}
```

🟪 **C# · Store the Spot Source as the Rates Source**

```csharp
ServiceRegistry.Set<RateSource>(new CSharpSpotSource());

if (ServiceRegistry.Get<RateSource>() is SpotSource spotSource)
{
    Console.WriteLine(spotSource.Spread());
}
```

Every module registers its derived interfaces when the assembly loads, under each base they inherit, even a base of another module. So a reference the rates module returns or stores is already the ledger's `SpotSource` when its provider offers it, and a C# `SpotSource` passed or stored as a `RateSource` keeps its spread. [Program.cs](../../examples/csharp/app/Program.cs) checks a C++ and a C# `SpotSource` and a C++ `LiveFeed` that inherits the rates `Feed`.

### 🧬 Inherit an Interface with Async Operations

An interface that inherits an async operation is async too, and its base may be async or synchronous.

📄 **IDL · Describe a Smart Wallet That Is Also a Wallet**

```idl
interface Wallet +cpp +csharp {
    async pay(cents: int64): int64;
}

interface SmartWallet : Wallet +cpp +csharp {
    async receipt(): string;
    cards(): int32;
}
```

🟪 **C# · Implement a Smart Wallet**

```csharp
public sealed class CSharpSmartWallet : SmartWallet
{
    public async Task<long> PayAsync(long cents, CancellationToken cancellationToken)
    {
        await Task.Yield();
        return cents - 10;
    }

    public Task<string> ReceiptAsync(CancellationToken cancellationToken)
    {
        return Task.FromResult("sent");
    }

    public int Cards()
    {
        return 2;
    }
}
```

🟪 **C# · Store a Smart Wallet as the Wallet**

```csharp
ServiceRegistry.Set<Wallet>(new CSharpSmartWallet());
long paid = await ServiceRegistry.Get<Wallet>().PayAsync(100);
```

The slot binds the object as a smart wallet, so the payment it inherits reaches it and C++ casts it down with `std::dynamic_pointer_cast`. A C++ smart wallet returned as a wallet is a `SmartWallet` in C#. [Program.cs](../../examples/csharp/app/Program.cs) also checks a `Trust` that inherits the synchronous `Account`.

## 🚨 Errors

A failed call throws `PolyGlueException`. Its `Status` is a `PolyGlueStatus`, such as `PolyGlueStatus.InvalidArgument`, and its `Message` holds the status and the message of the side that failed. Your own implementation throws one to report a status of its choice.

📄 **IDL · Describe an Exchange That Can Refuse an Amount**

```idl
interface Exchange +csharp {
    async convert(cents: int64): int64;
}
```

🟪 **C# · Refuse a Negative Amount**

```csharp
public sealed class CarefulExchange : Exchange
{
    public async Task<long> ConvertAsync(long cents, CancellationToken cancellationToken)
    {
        await Task.Yield();

        if (cents < 0)
        {
            throw new PolyGlueException(PolyGlueStatus.InvalidArgument, "The exchange cannot convert a negative amount");
        }

        return cents * 2;
    }
}
```

🟪 **C# · Handle a Refused Amount**

```csharp
try
{
    await ServiceRegistry.Get<Exchange>().ConvertAsync(-1);
}
catch (PolyGlueException error) when (error.Status == PolyGlueStatus.InvalidArgument)
{
    Console.WriteLine(error.Message);
}
```

## 📌 Constants

Constants are members of a generated class named after the module, such as `LedgerConstants` for the module `ledger`, with their exact values, including the `long.MinValue` extreme and the bits of every float. An optional constant is nullable. A list of text is an `IReadOnlyList<string>`. Bytes, an array and a list of numbers, `bool`, enums or flags are a `ReadOnlySpan<T>`, so no code can change them.

📄 **IDL · Declare the Limits of the Ledger**

```idl
const MaxEntries: int32 = 100;
const Currencies: list<string> = ["BRL", "EUR"];
const Weights: array<uint8> = [1, 255];
```

🟪 **C# · Read the Limits of the Ledger**

```csharp
var limit = LedgerConstants.MaxEntries;
var currency = LedgerConstants.Currencies[0];
var heaviest = LedgerConstants.Weights[1];
```

### 📇 Constants of an Interface

Constants of an interface are `const` members of it, such as `BannerKind.Large`. The [IDL feature guide](../idl-feature-guide.md#-constants-of-an-interface) shows the IDL and every language.

## 🚀 Next Steps

- [Getting started](../getting-started.md)
- [IDL feature guide](../idl-feature-guide.md)
- [Call code across languages](../cross-layer-calls.md)
- [External types](../external-types.md) shows how to use the types of your app in the IDL.
- [Configuration](../configuration.md)
- Runnable example: [examples/csharp](../../examples/csharp)
