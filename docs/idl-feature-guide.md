# 📘 IDL feature guide

This page shows everything you can write in a PolyGlue IDL file, and the code you write for it in every supported language. Each feature shows the IDL, the implementation and the usage, language by language.

## 👋 How to read this page

Every code block starts with a label that names its language:

| Label | Language |
| --- | --- |
| 📄 **IDL** | The PolyGlue interface definition |
| ⚙️ **C** | C11 |
| 🟦 **C++** | C++20 |
| 🍎 **Swift** | Swift 6 |
| 🅾️ **Objective-C** | Objective-C with ARC |
| 🤖 **Kotlin** | Kotlin on Android or a desktop JVM |
| ☕ **Java** | Java on a desktop JVM |
| 🎯 **Dart** | Dart and Flutter |
| 🟨 **JavaScript / TypeScript** | ESM with TypeScript declarations, over WebAssembly |
| 🐍 **Python** | CPython |
| 🟪 **C#** | .NET |

When a language does not generate a feature yet, a 🚫 line says so in its place. A module that uses such a feature stops `polyglue generate` with `NATIVE_UNSUPPORTED` for that target and writes nothing.

## 📋 Which language has what

| Feature | C | C++ | Swift | Obj-C | Kotlin | Java | Dart | JS/TS | Python | C# |
| --- | --- | --- | --- | --- | --- | --- | --- | --- | --- | --- |
| [Create and shared](#-create-and-shared) | ✅ | ✅ | ✅ | ✅ | ✅ | ✅ | ✅ | ✅ | ✅ | ✅ |
| [Interfaces you implement](#-interfaces-you-implement) | ✅ | ✅ | ✅ | ✅ | ✅ | ✅ | ✅ | ✅ | ✅ | ✅ |
| [Records, enums, flags, optionals](#-records-enums-flags-and-optionals) | ✅ | ✅ | ✅ | ✅ | ✅ | ✅ | ✅ | ✅ | ✅ | ✅ |
| [Service slots](#-service-slots) | ✅ | ✅ | ✅ | ✅ | ✅ | ✅ | ✅ | ✅ | ✅ | ✅ |
| [Implementations created on first use](#-create-a-service-on-first-use) | 🚫 | 🚫 | ✅ | ✅ | ✅ | ✅ | ✅ | ✅ | ✅ | ✅ |
| [Async calls](#-async-an-http-request) | ✅ | ✅ | ✅ | ✅ | ✅ | ✅ | ✅ | ✅ | 🚫 | ✅ |
| [Async implementations](#-implementing-an-async-operation) | ✅ | ✅ | ✅ | ✅ | ✅ | ✅ | ✅ | ✅ | 🚫 | 🚫 |
| [Lists and arrays](#-lists-and-arrays) | ✅ | ✅ | ✅ | ✅ | ✅ | 🚫 | ✅ | ✅ | 🚫 | 🚫 |
| [Sets and maps](#-sets-and-maps) | ✅ | ✅ | ✅ | ✅ | ✅ | 🚫 | ✅ | ✅ | 🚫 | 🚫 |
| [Variants](#-variants) | ✅ | ✅ | ✅ | ✅ | ✅ | 🚫 | ✅ | ✅ | ✅ | 🚫 |
| [Results](#-results) | ✅ | ✅ | ✅ | ✅ | ✅ | 🚫 | ✅ | ✅ | 🚫 | 🚫 |
| [Date, time and uuid](#-date-time-and-uuid) | ✅ | ✅ | ✅ | ✅ | ✅ | ✅ | ✅ | ✅ | 🚫 | 🚫 |
| [Constants](#-constants) | ✅ | ✅ | ✅ | ✅ | ✅ | 🚫 | ✅ | ✅ | 🚫 | ✅ |
| [Callbacks](#-callbacks) | ✅ | ✅ | ✅ | ✅ | ✅ | 🚫 | ✅ | ✅ | 🚫 | 🚫 |
| [Inheritance](#-inheritance) | ✅ | ✅ | ✅ | ✅ | ✅ | 🚫 | 🚫 | ✅ | 🚫 | 🚫 |
| [Generic records](#-generic-records) | ✅ | ✅ | ✅ | ✅ | ✅ | 🚫 | ✅ | ✅ | 🚫 | 🚫 |
| [Cancellation](#-cancellation) | ✅ | ✅ | ✅ | ✅ | ✅ | 🚫 | 🚫 | ✅ | 🚫 | 🚫 |
| [Streams](#-streams) | ✅ | ✅ | ✅ | 🚫 | ✅ | 🚫 | 🚫 | ✅ | 🚫 | 🚫 |
| [Custom names](#-custom-names) | ✅ | ✅ | ✅ | ✅ | ✅ | ✅ | ✅ | ✅ | ✅ | 🚫 |
| [Documentation and deprecation](#-documentation-and-deprecation) | ✅ | ✅ | ✅ | ✅ | ✅ | ✅ | ✅ | ✅ | ✅ | ✅ |

## 🧱 The model in one minute

PolyGlue follows the Djinni model. You describe values and interfaces once, and you say which languages implement each interface.

- 🏷️ **Markers** after an interface name say who implements it: `+cpp`, `+c`, `+swift`, `+objc`, `+kotlin`, `+java`, `+dart`, `+js`, `+python` and `+csharp`.
- 📞 **Call-only.** A language that a marker does not name only calls the interface. It never implements it.
- 🏭 **Static operations** live on interfaces implemented in C or C++. Every language calls them directly, such as `Library.create(...)`, with no registration and no lookup.
- 🆕 **`create`** returns a new instance on every call.
- 🌍 **`shared`** returns one instance that the whole process shares. The C++ implementation is thread-safe.
- 🔌 **Service slots** are the other way to share one instance, whichever language implements it. See [Service slots](#-service-slots) and [Share services between layers](cross-layer-calls.md).

## 📁 The example module

Every example on this page belongs to one module. Its `module.yaml` declares every target:

📄 **module.yaml**

```yaml
module:
  name: shop
sources: [shop.idl]
targets:
  c: {}
  cpp:
    namespace: shop
  swift:
    module: Shop
  objc: {}
  kotlin:
    package: com.example.shop
  java:
    package: com.example.shop.java
  dart:
    package: shop
  wasm: {}
  python:
    package: shop
  csharp:
    namespace: Example.Shop
```

📄 **IDL**

```idl
/// The kind of a book.
enum Genre {
    Novel = 0,
    Poetry = 1,
}

/// Marks a book can carry at the same time.
flags Badges {
    Signed = 1,
    Rare = 2,
}

/// A plain value that every language copies.
record Book {
    title: string;
    pages: int32;
    genre: Genre;
    badges: Badges;
    note: optional<string>;
}

/// A listener that each calling language implements and C++ calls back.
interface Listener +cpp +c +swift +objc +kotlin +java +dart +js +python +csharp {
    onAdded(book: Book): void;
}

/// A library implemented in C++.
interface Library +cpp {
    /// Returns a new library each time.
    static create(name: string): Library;

    /// Returns the one library the whole process shares.
    static shared(): Library;

    add(book: Book): int32;
    count(): int32;
    watch(listener: Listener): void;
}
```

## 🏭 Create and shared

`Library` is implemented in C++. C++ defines both static operations: `create` builds a new library, and `shared` returns the same library every time.

### 🔧 Implementation

🟦 **C++**

```cpp
#include "shop.hpp"

#include <memory>
#include <mutex>
#include <string>
#include <utility>
#include <vector>

namespace app {

class CppLibrary final : public shop::Library {
   public:
    explicit CppLibrary(std::string name) : storedName(std::move(name)) {}

    int32_t add(shop::Book book) override {
        std::vector<std::shared_ptr<shop::Listener>> listeners;
        int32_t count = 0;

        {
            std::lock_guard lock(storedMutex);
            storedBooks.push_back(book);
            listeners = storedListeners;
            count = static_cast<int32_t>(storedBooks.size());
        }

        // Listeners run outside the lock, because foreign code never runs under an internal lock.
        for (const auto& listener : listeners) {
            listener->onAdded(book);
        }

        return count;
    }

    int32_t count() override {
        std::lock_guard lock(storedMutex);
        return static_cast<int32_t>(storedBooks.size());
    }

    void watch(std::shared_ptr<shop::Listener> listener) override {
        std::lock_guard lock(storedMutex);
        storedListeners.push_back(std::move(listener));
    }

   private:
    std::string storedName;
    std::mutex storedMutex;
    std::vector<shop::Book> storedBooks;
    std::vector<std::shared_ptr<shop::Listener>> storedListeners;
};

}  // namespace app

std::shared_ptr<shop::Library> shop::Library::create(std::string name) {
    return std::make_shared<app::CppLibrary>(std::move(name));
}

std::shared_ptr<shop::Library> shop::Library::shared() {
    // C++ initializes a function-local static once, even when several threads call at the same time.
    static const std::shared_ptr<shop::Library> instance = std::make_shared<app::CppLibrary>("Shared");
    return instance;
}
```

Compile the generated `shop.cpp` together with this file. It connects the static operations to every other language.

### 📞 Usage

⚙️ **C**

```c
#include <string.h>

#include "shop.h"

static int add_one_book(void) {
    const char* name = "Downtown";
    polyglue_token library = {{0, 0}, 0, 0};
    polyglue_error_details* details = NULL;

    if (shop_library_create((polyglue_bytes_view){(const uint8_t*)name, strlen(name)}, &library, &details) != POLYGLUE_OK) {
        polyglue_error_details_destroy(details);
        return -1;
    }

    const shop_book book = {{(const uint8_t*)"Dune", 4}, 412, SHOP_GENRE_NOVEL, SHOP_BADGES_SIGNED, {0, {NULL, 0}}};
    int32_t count = 0;
    const polyglue_status status = shop_library_add(library, book, &count, &details);
    polyglue_error_details_destroy(details);
    polyglue_provider_release(library);
    return status == POLYGLUE_OK ? count : -1;
}
```

`shop_library_shared(&library, &details)` returns the shared library the same way.

🟦 **C++**

```cpp
auto library = shop::Library::create("Downtown");
const auto count = library->add({"Dune", 412, shop::Genre::Novel, shop::Badges::Signed, std::nullopt});

auto everyone = shop::Library::shared();
```

🍎 **Swift**

```swift
import Shop

let library = try Library.create(name: "Downtown")
let count = try library.add(book: Book(title: "Dune", pages: 412, genre: .novel, badges: .signed))

let everyone = try Library.shared()
```

🅾️ **Objective-C**

```objc
NSError *error = nil;
ShopLibrary *library = [ShopLibrary create:@"Downtown" error:&error];
ShopBook *book = [[ShopBook alloc] initWithTitle:@"Dune" pages:412 genre:ShopGenreNovel badges:ShopBadgesSigned note:nil];
int32_t count = 0;
[library add:book result:&count error:&error];

ShopLibrary *everyone = [ShopLibrary sharedWithError:&error];
```

🤖 **Kotlin**

```kotlin
import com.example.shop.Badges
import com.example.shop.Book
import com.example.shop.Genre
import com.example.shop.Library

val library = Library.create("Downtown")
val count = library.add(Book("Dune", 412, Genre.Novel, Badges.Signed))

val everyone = Library.shared()
```

☕ **Java**

```java
import com.example.shop.java.Badges;
import com.example.shop.java.Book;
import com.example.shop.java.Genre;
import com.example.shop.java.Library;

Library library = Library.create("Downtown");
int count = library.add(new Book("Dune", 412, Genre.Novel, Badges.Signed, null));

Library everyone = Library.shared();
```

🎯 **Dart**

```dart
import 'package:shop/shop.dart';

final library = Library.create('Downtown');
final count = library.add(Book('Dune', 412, Genre.Novel, Badges.Signed));

final everyone = Library.shared();
```

🟨 **JavaScript / TypeScript**

```ts
import { Badges, Book, Genre, Library, PolyGlue } from "./shop/shop.mjs";

await PolyGlue.load();
const library = Library.create("Downtown");
const count = library.add(new Book("Dune", 412, Genre.Novel, Badges.Signed));

const everyone = Library.shared();
```

🐍 **Python**

```python
from shop.api import Badges, Book, Genre, Library

library = Library.create("Downtown")
count = library.add(Book("Dune", 412, Genre.NOVEL, Badges.SIGNED, None))

everyone = Library.shared()
```

🟪 **C#**

```csharp
using Example.Shop;

var library = Library.Create("Downtown");
var count = library.Add(new Book("Dune", 412, Genre.Novel, Badges.Signed, null));

var everyone = Library.Shared();
```

> 💡 You never have to release a reference. When nothing refers to it anymore, the garbage collector frees it in Kotlin, Java, Dart, JavaScript, Python and C#, and Swift, Objective-C and C++ free it with the last reference. C has no collector, so C code calls `polyglue_provider_release`. When an object holds something heavy, such as a camera, a file or a connection, call `release()` to free it at once, or `Dispose()` in C#. After that, a call through it fails with a stale handle, and a second `release()` does nothing. The `shared` instance lives as long as the process.

## 🎧 Interfaces you implement

`Listener` is marked for every language, so each language can implement it. C++ calls it back every time `add` runs.

### 🔧 Implementation and 📞 usage

⚙️ **C**

```c
static polyglue_status POLYGLUE_CALL on_added(void* cookie, shop_book book, polyglue_error_details** details) {
    (void)cookie;
    (void)details;
    printf("Added %.*s\n", (int)book.title.size, (const char*)book.title.data);
    return POLYGLUE_OK;
}

static const shop_listener_table listener_table = {{POLYGLUE_ABI_VERSION, sizeof(shop_listener_table)}, on_added};

static void watch_library(polyglue_token library) {
    polyglue_token context = {{0, 0}, 0, 0};
    polyglue_token listener = {{0, 0}, 0, 0};
    polyglue_runtime_context(&context);
    shop_listener_bind(context, &listener_table, NULL, NULL, &listener);
    shop_library_watch(library, listener, NULL);
    polyglue_provider_release(listener);
}
```

🟦 **C++**

```cpp
class CppListener final : public shop::Listener {
   public:
    void onAdded(shop::Book book) override { std::cout << "Added " << book.title << '\n'; }
};

library->watch(std::make_shared<CppListener>());
```

🍎 **Swift**

```swift
final class SwiftListener: Listener, Sendable {
    func onAdded(book: Book) throws {
        print("Added \(book.title)")
    }
}

try library.watch(listener: SwiftListener())
```

🅾️ **Objective-C**

```objc
@interface ObjcListener : NSObject <ShopListener>
@end

@implementation ObjcListener
- (BOOL)onAdded:(ShopBook *)book error:(NSError **)error {
    NSLog(@"Added %@", book.title);
    return YES;
}
@end

[library watch:[[ObjcListener alloc] init] error:&error];
```

🤖 **Kotlin**

```kotlin
class KotlinListener : Listener {
    override fun onAdded(book: Book) {
        println("Added ${book.title}")
    }
}

library.watch(KotlinListener())
```

☕ **Java**

```java
final class JavaListener implements Listener {
    @Override
    public void onAdded(Book book) {
        System.out.println("Added " + book.title());
    }
}

library.watch(new JavaListener());
```

🎯 **Dart**

```dart
final class DartListener implements Listener {
  @override
  void onAdded(Book book) => print('Added ${book.title}');
}

library.watch(DartListener());
await PolyGlue.drainCallbacks();
```

🟨 **JavaScript / TypeScript**

```ts
library.watch({ onAdded: (book) => console.log(`Added ${book.title}`) });
```

🐍 **Python**

```python
from shop.api import Book, Listener


class PythonListener(Listener):
    def on_added(self, book: Book) -> None:
        print(f"Added {book.title}")


library.watch(PythonListener())
```

🟪 **C#**

```csharp
sealed class CSharpListener : Listener
{
    public void OnAdded(Book book) => Console.WriteLine($"Added {book.Title}");
}

library.Watch(new CSharpListener());
```

> 💡 An interface Swift, Objective-C, Kotlin, Java, Dart, JS, Python or C# does not name in its markers is call-only in that language: you can call it, but the generated type cannot be implemented there.

## 📦 Records, enums, flags and optionals

A `record` is a plain value that every language copies. An `enum` is a closed set of named numbers, `flags` combine bits, and `optional<T>` may be absent.

| IDL | ⚙️ C | 🟦 C++ | 🍎 Swift | 🅾️ Objective-C | 🤖 Kotlin | ☕ Java | 🎯 Dart | 🟨 JS/TS | 🐍 Python | 🟪 C# |
| --- | --- | --- | --- | --- | --- | --- | --- | --- | --- | --- |
| `record Book` | `shop_book` | `shop::Book` | `struct Book` | `ShopBook` | `data class Book` | `final class Book` | `final class Book` | `class Book` | frozen `@dataclass Book` | `sealed record Book` |
| `enum Genre` | `shop_genre` | `enum class Genre` | `enum Genre` (`.novel`) | `ShopGenre` | `enum class Genre` | `enum Genre` | `enum Genre` | `Genre.Novel` | `Genre.NOVEL` | `enum Genre` |
| `flags Badges` | `shop_badges` | `Badges::Signed \| Badges::Rare` | `[.signed, .rare]` | `ShopBadgesSigned \| …` | `Badges.Signed or Badges.Rare` | `Badges.Signed.or(Badges.Rare)` | `Badges.Signed \| Badges.Rare` | `Badges.combine(...)` | `Badges.SIGNED \| Badges.RARE` | `Badges.Signed \| Badges.Rare` |
| `optional<string>` | `shop_optional_string` | `std::optional<std::string>` | `String?` | `NSString * _Nullable` | `String?` | `String` or `null` | `String?` | `string \| null` | `str \| None` | `string?` |

⚙️ **C**

```c
const shop_book book = {{(const uint8_t*)"Odes", 4}, 90, SHOP_GENRE_POETRY, SHOP_BADGES_SIGNED | SHOP_BADGES_RARE, {1, {(const uint8_t*)"first", 5}}};
```

🟦 **C++**

```cpp
const shop::Book book{"Odes", 90, shop::Genre::Poetry, shop::Badges::Signed | shop::Badges::Rare, "first"};
```

🍎 **Swift**

```swift
let book = Book(title: "Odes", pages: 90, genre: .poetry, badges: [.signed, .rare], note: "first")
```

🅾️ **Objective-C**

```objc
ShopBook *book = [[ShopBook alloc] initWithTitle:@"Odes" pages:90 genre:ShopGenrePoetry badges:ShopBadgesSigned | ShopBadgesRare note:@"first"];
```

🤖 **Kotlin**

```kotlin
val book = Book("Odes", 90, Genre.Poetry, Badges.Signed or Badges.Rare, note = "first")
```

☕ **Java**

```java
Book book = new Book("Odes", 90, Genre.Poetry, Badges.Signed.or(Badges.Rare), "first");
```

🎯 **Dart**

```dart
final book = Book('Odes', 90, Genre.Poetry, Badges.Signed | Badges.Rare, note: 'first');
```

🟨 **JavaScript / TypeScript**

```ts
const book = new Book("Odes", 90, Genre.Poetry, Badges.combine(Badges.Signed, Badges.Rare), { note: "first" });
```

🐍 **Python**

```python
book = Book("Odes", 90, Genre.POETRY, Badges.SIGNED | Badges.RARE, "first")
```

🟪 **C#**

```csharp
var book = new Book("Odes", 90, Genre.Poetry, Badges.Signed | Badges.Rare, "first");
```

> 🛡️ Every language checks values at the boundary. An undeclared enum value or flag bit, an integer out of range or invalid UTF-8 fails the call with a typed error instead of crossing.

## 🔌 Service slots

Each interface has one process-wide service slot. The language that implements the interface sets it, and every other language gets it. This is the shared-instance alternative to `static shared()`, and it works for any implementing language. [Share services between layers](cross-layer-calls.md) covers it in depth.

🟦 **C++** sets the slot:

```cpp
polyglue::ServiceRegistry::set<shop::Library>(shop::Library::shared());
```

⚙️ **C**

```c
polyglue_token library = {{0, 0}, 0, 0};
polyglue_service_get(shop_library_service_key(), &library);
```

🟦 **C++**

```cpp
auto library = polyglue::ServiceRegistry::get<shop::Library>();
```

🍎 **Swift**

```swift
let library = try ServiceRegistry.get(Library.self)
```

🅾️ **Objective-C**

```objc
ShopLibrary *library = [ShopLibraryService getWithError:&error];
```

🤖 **Kotlin**

```kotlin
val library = ServiceRegistry.get(Library::class)
```

☕ **Java**

```java
Library library = ServiceRegistry.get(Library.class);
```

🎯 **Dart**

```dart
final library = ServiceRegistry.get<Library>();
```

🟨 **JavaScript / TypeScript**

```ts
const library = ServiceRegistry.get(Library);
```

🐍 **Python**

```python
from polyglue_support.services import ServiceRegistry

library = ServiceRegistry.get(Library)
```

🟪 **C#**

```csharp
using PolyGlue;

var library = ServiceRegistry.Get<Library>();
```

### 🪄 Create a Service on First Use

An interface can name the Kotlin, Java, Swift, Objective-C, Dart, JavaScript, Python or C# class that implements it. PolyGlue creates that class the first time any language calls through the empty slot, so no layer has to set it first.

📄 **IDL · Name the Kotlin Implementation**

```text
@kotlin.implementation("com.example.app.AndroidTokenStore")
interface TokenStore +kotlin {
    token(): string;
}
```

🤖 **Kotlin · Implement the Token Store**

```kotlin
class AndroidTokenStore : TokenStore {
    override fun token(): String = "token"
}
```

☕ **Java · Implement the Token Store** (with `+java` and `@java.implementation("com.example.app.JavaTokenStore")`)

```java
public final class JavaTokenStore implements TokenStore {
    @Override
    public String token() {
        return "token";
    }
}
```

🍎 **Swift · Implement the Token Store** (with `+swift` and `@swift.implementation("SwiftTokenStore")`)

```swift
final class SwiftTokenStore: TokenStore, Sendable {
    func token() throws -> String {
        "token"
    }
}
```

🅾️ **Objective-C · Implement the Token Store** (with `+objc` and `@objc.implementation("ShopTokenStoreImpl")`)

```objc
@interface ShopTokenStoreImpl : NSObject <ShopTokenStore>
@end

@implementation ShopTokenStoreImpl

- (nullable NSString *)tokenWithError:(NSError **)error {
    return @"token";
}

@end
```

🎯 **Dart · Implement the Token Store** (with `+dart`, `@dart.implementation("DartTokenStore")` and `targets.dart.implementations: lib/token_store.dart`)

```dart
import 'package:shop/shop.dart';

final class DartTokenStore implements TokenStore {
  @override
  String token() => 'token';
}
```

🟨 **JavaScript · Implement the Token Store** (with `+js`, `@javascript.implementation("JsTokenStore")` and `targets.wasm.implementations: ./token-store.mjs`)

```js
export class JsTokenStore {
    token() {
        return "token";
    }
}
```

🐍 **Python · Implement the Token Store** (with `+python` and `@python.implementation("shop_app.services.PythonTokenStore")`)

```python
from shop.api import TokenStore


class PythonTokenStore(TokenStore):
    def token(self) -> str:
        return "token"
```

🟪 **C# · Implement the Token Store** (with `+csharp` and `@csharp.implementation("Example.App.DesktopTokenStore")`)

```csharp
namespace Example.App;

public sealed class DesktopTokenStore : TokenStore
{
    public string Token()
    {
        return "token";
    }
}
```

🟦 **C++ · Call It Before Any Other Language Runs**

```cpp
auto token = polyglue::ServiceRegistry::get<shop::TokenStore>()->token();
```

Python and C# name implementations of interfaces without async operations. Dart and JavaScript import the classes from the library the module YAML names. [Create an implementation on first use](cross-layer-calls.md#-create-an-implementation-on-first-use) has the rules.

## ⏳ Async: an HTTP request

Mark an operation `async` and every language gets its native async form: a C++ `Future`, Swift `async`, a Kotlin `suspend` function, a Java `CompletableFuture`, a Dart `Future`, a JS `Promise` and a C# `Task`.

📄 **IDL**

```idl
/// The answer to an HTTP request.
record HttpResponse {
    status: int32;
    body: string;
}

/// An HTTP client implemented in C++. C++ sets one instance in its service slot, and every language shares it.
interface HttpClient +cpp {
    async fetch(url: string): HttpResponse;
}

/// Only static operations: it puts the C++ HTTP client in its service slot.
interface HttpSetup +cpp {
    static install(): void;
}
```

> 🌍 `HttpClient` is shared through its service slot. A static operation can also return an interface with `async` operations, such as `static shared(): HttpClient`, in every language except Python, which has no async calls yet.

### 🔧 Implementation

🟦 **C++**

```cpp
#include "shop.hpp"

#include <memory>
#include <polyglue/service-registry.hpp>
#include <string>

namespace app {

class CppHttpClient final : public web::HttpClient::Provider {
   public:
    void fetch(std::string url, polyglue::Completion<web::HttpResponse> completion) override {
        // Placeholder: hand the request to your HTTP stack and complete when the response arrives, from any thread.
        (void)completion.complete(web::HttpResponse{200, "Hello from " + url});
    }
};

}  // namespace app

void web::HttpSetup::install() {
    polyglue::ServiceRegistry::set<web::HttpClient>(std::make_shared<app::CppHttpClient>());
}
```

> 🧵 Async is not a thread. PolyGlue never starts a thread per call: your provider completes when its own I/O finishes, and it may complete on any thread.

### 📞 Usage

⚙️ **C**

```c
static void POLYGLUE_CALL on_fetched(void* user, polyglue_status status, web_http_response_owned* response) {
    (void)user;

    if (status == POLYGLUE_OK) {
        printf("%d\n", response->status);
        web_http_response_owned_clear(response);
    }
}

static void fetch_page(void) {
    const char* url = "https://example.com";
    polyglue_token context = {{0, 0}, 0, 0};
    polyglue_token client = {{0, 0}, 0, 0};
    web_http_setup_install(NULL);
    polyglue_runtime_context(&context);
    polyglue_service_get(web_http_client_service_key(), &client);
    web_http_client_fetch_start_completion(context, client, (polyglue_bytes_view){(const uint8_t*)url, strlen(url)}, on_fetched, NULL);
    polyglue_provider_release(client);
}
```

🟦 **C++**

```cpp
web::HttpSetup::install();
auto client = polyglue::ServiceRegistry::get<web::HttpClient>();
const auto response = client->fetch("https://example.com").get();
```

In a C++ coroutine, `co_await client->fetch(url)` waits without blocking the thread.

🍎 **Swift**

```swift
try HttpSetup.install()
let client = try ServiceRegistry.get(HttpClient.self)
let response = try await client.fetch(url: "https://example.com")
```

🅾️ **Objective-C**

```objc
[WebHttpSetup installWithError:&error];
WebHttpClient *client = [WebHttpClientService getWithError:&error];
[client fetch:@"https://example.com" completion:^(WebHttpResponse *response, NSError *failure) {
    NSLog(@"%d %@", response.status, response.body);
}];
```

Swift imports the same method as `try await client.fetch("https://example.com")`.

🤖 **Kotlin**

```kotlin
HttpSetup.install()

val client = ServiceRegistry.get(HttpClient::class)
val response = client.fetch("https://example.com")
```

`fetch` is a `suspend` function, so call it from a coroutine. Cancelling the coroutine cancels the request.

☕ **Java**

```java
HttpSetup.install();
HttpClient client = ServiceRegistry.get(HttpClient.class);
client.fetch("https://example.com").thenAccept(response -> System.out.println(response.status()));
```

🎯 **Dart**

```dart
HttpSetup.install();
final client = ServiceRegistry.get<HttpClient>();
final response = await client.fetch('https://example.com');
```

🟨 **JavaScript / TypeScript**

```ts
HttpSetup.install();
const client = ServiceRegistry.get(HttpClient);
const response = await client.fetch("https://example.com");
```

🐍 **Python**

🚫 Python async operations are not generated yet.

🟪 **C#**

```csharp
using PolyGlue;

HttpSetup.Install();
var client = ServiceRegistry.Get<HttpClient>();
var response = await client.FetchAsync("https://example.com");
```

`FetchAsync` takes an optional `CancellationToken`.

## 🔁 Implementing an async operation

Any language can implement an async operation too. Here an access token comes from whichever language sets the `TokenStore` slot.

📄 **IDL**

```idl
/// A token store that each language can implement and set in its service slot.
interface TokenStore +cpp +c +swift +objc +kotlin +java +dart +js {
    async token(): string;
}
```

⚙️ **C**

```c
static polyglue_status POLYGLUE_CALL token(void* cookie, polyglue_token completion, polyglue_token execution) {
    (void)cookie;
    web_token_store_token_complete(completion, (polyglue_bytes_view){(const uint8_t*)"secret", 6});
    polyglue_async_execution_end(execution);
    polyglue_async_execution_release(execution);
    polyglue_async_completion_release(completion);
    return POLYGLUE_OK;
}
```

🟦 **C++**

```cpp
class CppTokens final : public web::TokenStore::Provider {
   public:
    void token(polyglue::Completion<std::string> completion) override { (void)completion.complete(std::string("secret")); }
};

polyglue::ServiceRegistry::set<web::TokenStore>(std::make_shared<CppTokens>());
```

🍎 **Swift**

```swift
final class SwiftTokens: TokenStore {
    func token() async throws -> String { "secret" }
}

try ServiceRegistry.set(TokenStore.self, SwiftTokens())
```

🅾️ **Objective-C**

```objc
@interface ObjcTokens : NSObject <WebTokenStore>
@end

@implementation ObjcTokens
- (void)tokenWithCompletion:(void (^)(NSString *, NSError *))completion {
    completion(@"secret", nil);
}
@end

[WebTokenStoreService set:[[ObjcTokens alloc] init] error:&error];
```

🤖 **Kotlin**

```kotlin
class KotlinTokens : TokenStore {
    override suspend fun token(): String = "secret"
}

ServiceRegistry.set(TokenStore::class, KotlinTokens())
```

☕ **Java**

```java
final class JavaTokens implements TokenStore {
    @Override
    public CompletableFuture<String> token() {
        return CompletableFuture.completedFuture("secret");
    }
}

ServiceRegistry.set(TokenStore.class, new JavaTokens());
```

🎯 **Dart**

```dart
final class DartTokens implements TokenStore {
  @override
  Future<String> token() async => 'secret';
}

ServiceRegistry.set<TokenStore>(DartTokens());
```

🟨 **JavaScript / TypeScript**

```ts
ServiceRegistry.set(TokenStore, { token: async () => "secret" });
```

🐍 **Python**

🚫 Python async operations are not generated yet.

🟪 **C#**

🚫 C# implementations of async operations are not generated yet. C# can call them, as the HTTP example shows.

## 🚨 Errors

A failure in the other language arrives as the language's own error, with a typed status and a safe message.

| Language | Error |
| --- | --- |
| ⚙️ C | `polyglue_status` return value plus optional `polyglue_error_details` |
| 🟦 C++ | `polyglue::RuntimeError` with `status()` returning `polyglue::Status` |
| 🍎 Swift | `PolyGlueRuntimeError` with `status` and `details` |
| 🅾️ Objective-C | `NSError` in `PolyGlueObjcErrorDomain` with a `PolyGlueStatus` code |
| 🤖 Kotlin | `PolyGlueRuntimeError` with `status` and `details` |
| ☕ Java | `PolyGlueRuntimeError` with `status()` and `details()` |
| 🎯 Dart | `PolyGlueError` with `status` |
| 🟨 JS/TS | `PolyGlueError` with `status` and `details` |
| 🐍 Python | `PolyGlueError` with `status` and `message` |
| 🟪 C# | `PolyGlueException` with `Status` |

🟦 **C++**

```cpp
try {
    library->add(book);
} catch (const polyglue::RuntimeError& error) {
    if (error.status() == polyglue::Status::ProviderFailed) {
        std::cerr << error.what() << '\n';
    }
}
```

🍎 **Swift**

```swift
do {
    _ = try library.add(book: book)
} catch let error as PolyGlueRuntimeError where error.status == .providerFailed {
    print(error)
}
```

🤖 **Kotlin**

```kotlin
try {
    library.add(book)
} catch (error: PolyGlueRuntimeError) {
    println(error.status)
}
```

🟨 **JavaScript / TypeScript**

```ts
try {
    library.add(book);
} catch (error) {
    if (error instanceof PolyGlueError && error.status === PolyGlueStatus.ProviderFailed) {
        console.error(error.message);
    }
}
```

The other languages follow the same shape with the error types in the table. Each language guide shows its own.

## 📚 Lists and arrays

📄 **IDL**

```idl
record Tag {
    name: string;
}

interface Shelf +cpp {
    static create(): Shelf;
    tags(): list<Tag>;
    names(): list<string>;
    sizes(): array<int32>;
}
```

🟦 **C++** implements `std::vector<Tag> tags()`, `std::vector<std::string> names()` and `std::vector<int32_t> sizes()`.

| Language | `list<Tag>` | `array<int32>` |
| --- | --- | --- |
| ⚙️ C | `lists_list_tag` | `polyglue_array_view` |
| 🟦 C++ | `std::vector<Tag>` | `std::vector<int32_t>` |
| 🍎 Swift | `[Tag]` | `[Int32]` |
| 🅾️ Objective-C | `NSArray<ListsTag *> *` | generated array object |
| 🤖 Kotlin | `List<Tag>` | `IntArray` |
| 🎯 Dart | `List<Tag>` | `Int32List` |
| 🟨 JS/TS | `ReadonlyArray<Tag>` | `Int32Array` |

🍎 **Swift**

```swift
let names = try shelf.tags().map(\.name)
```

🅾️ **Objective-C**

```objc
NSArray<ListsTag *> *tags = [shelf tagsWithError:&error];
```

🤖 **Kotlin**

```kotlin
val names = shelf.tags().map { it.name }
```

🎯 **Dart**

```dart
final names = shelf.tags().map((tag) => tag.name).toList();
```

🟨 **JavaScript / TypeScript**

```ts
const names = shelf.tags().map((tag) => tag.name);
```

🚫 Not generated yet for ☕ Java, 🐍 Python and 🟪 C#.

## 🔑 Sets and maps

📄 **IDL**

```idl
interface Index +cpp {
    static create(): Index;
    words(): set<string>;
    counts(): map<string, int32>;
}
```

🟦 **C++** implements `std::set<std::string> words()` and `std::map<std::string, int32_t> counts()`.

🍎 **Swift**

```swift
let counts: [PolyGlueTextKey: Int32] = try index.counts()
```

🅾️ **Objective-C**

```objc
NSDictionary<NSString *, NSNumber *> *counts = [index countsWithError:&error];
```

🤖 **Kotlin**

```kotlin
val counts: Map<String, Int> = index.counts()
```

🎯 **Dart**

```dart
final Map<String, int> counts = index.counts();
```

🟨 **JavaScript / TypeScript**

```ts
const counts: ReadonlyMap<string, number> = index.counts();
```

Swift keys text by its exact UTF-8 bytes with `PolyGlueTextKey`, so `é` and `e` plus a combining accent stay two keys.

🚫 Not generated yet for ☕ Java, 🐍 Python and 🟪 C#.

## 🎭 Variants

📄 **IDL**

```idl
variant Shape {
    Circle: float64;
    Label: string;
    Empty;
}

interface Painter +cpp {
    static create(): Painter;
    describe(shape: Shape): string;
}
```

🟦 **C++**

```cpp
std::string describe(Shape shape) override {
    if (const auto* circle = std::get_if<Shape::Circle>(&shape.value)) {
        return "circle " + std::to_string(circle->value);
    }

    return "other";
}
```

🍎 **Swift**

```swift
let text = try painter.describe(shape: .circle(1.5))
```

🅾️ **Objective-C**

```objc
NSString *text = [painter describe:[PolyGlueVariantsShape circle:1.5] error:&error];
```

🤖 **Kotlin**

```kotlin
val text = painter.describe(Shape.Circle(1.5))
```

🎯 **Dart**

```dart
final text = painter.describe(const ShapeCircle(1.5));
```

🟨 **JavaScript / TypeScript**

```ts
const text = painter.describe(Shape.Circle(1.5));
```

🐍 **Python**

```python
text = painter.describe(ShapeCircle(1.5))
```

🚫 Not generated yet for ☕ Java and 🟪 C#.

## ✅ Results

A `Result<T, E>` returns a business failure as a value, separate from runtime errors.

📄 **IDL**

```idl
enum Fault {
    NotFound = 0,
    Denied = 1,
}

interface Vault +cpp {
    static create(): Vault;
    open(code: string): Result<int32, Fault>;
}
```

🟦 **C++**

```cpp
polyglue::Result<int32_t, Fault> open(std::string code) override {
    return code == "1234" ? polyglue::Result<int32_t, Fault>::success(7) : polyglue::Result<int32_t, Fault>::failure(Fault::Denied);
}
```

🍎 **Swift**

```swift
switch try vault.open(code: "1234") {
case .success(let room): print(room)
case .failure(let fault): print(fault)
}
```

🅾️ **Objective-C**

```objc
ResultsInt32FaultResult *result = [vault open:@"1234" error:&error];
```

🤖 **Kotlin**

```kotlin
when (val result = vault.open("1234")) {
    is PolyGlueResult.Success -> println(result.value)
    is PolyGlueResult.Failure -> println(result.error)
}
```

🎯 **Dart**

```dart
final result = vault.open('1234');
print(result.isSuccess ? result.value : result.error);
```

🟨 **JavaScript / TypeScript**

```ts
const result = vault.open("1234");
console.log(result.ok ? result.value : result.error);
```

🚫 Not generated yet for ☕ Java, 🐍 Python and 🟪 C#.

## 📅 Date, time and uuid

📄 **IDL**

```idl
interface Planner +cpp {
    static create(): Planner;
    tomorrow(day: date): date;
    later(at: timestamp, by: duration): timestamp;
    id(): uuid;
}
```

| Language | `date` | `timestamp` | `duration` | `uuid` |
| --- | --- | --- | --- | --- |
| 🟦 C++ | `polyglue::Date` | `polyglue::Timestamp` | `std::chrono::nanoseconds` | `polyglue::Uuid` |
| 🍎 Swift | `PolyGlueDate` | `PolyGlueTimestamp` | `PolyGlueDuration` | `UUID` |
| 🅾️ Objective-C | `PolyGlueDate` | `PolyGlueTimestamp` | `PolyGlueDuration` | `NSUUID` |
| 🤖 Kotlin | `LocalDate` | `Instant` | `Duration` | `UUID` |
| ☕ Java | `LocalDate` | `Instant` | `Duration` | `UUID` |
| 🎯 Dart | `PolyGlueDate` | `PolyGlueTimestamp` | `PolyGlueDuration` | `PolyGlueUuid` |
| 🟨 JS/TS | `PolyGlueDate` | `bigint` microseconds | `bigint` nanoseconds | canonical `string` |

🤖 **Kotlin**

```kotlin
val next = planner.later(Instant.now(), Duration.ofMinutes(30))
```

☕ **Java**

```java
Instant next = planner.later(Instant.now(), Duration.ofMinutes(30));
```

🍎 **Swift**

```swift
let next = try planner.later(at: try PolyGlueTimestamp(Date()), by: PolyGlueDuration(nanoseconds: 1_800_000_000_000))
```

🟨 **JavaScript / TypeScript**

```ts
const next = planner.later(PolyGlueTimestamp.fromDate(new Date()), 1_800_000_000_000n);
```

Values never round silently: a time finer than a microsecond or out of range fails with a typed error.

🚫 Not generated yet for 🐍 Python and 🟪 C#.

## 🔢 Constants

📄 **IDL**

```idl
const MaxItems: int32 = 100;
const Greeting: string = "hello";
```

| Language | Name |
| --- | --- |
| ⚙️ C | `CONSTS_MAX_ITEMS` |
| 🟦 C++ | `consts::MAX_ITEMS` |
| 🍎 Swift | `maxItems` |
| 🅾️ Objective-C | `ConstsMaxItems` |
| 🤖 Kotlin | `MAX_ITEMS` |
| 🎯 Dart | `maxItems` |
| 🟨 JS/TS | `MAX_ITEMS` |
| 🟪 C# | `ConstsConstants.MaxItems` |

🚫 Not generated yet for ☕ Java and 🐍 Python.

## 🔁 Callbacks

📄 **IDL**

```idl
callback Progress(done: int32, total: int32): bool;

interface Downloader +cpp {
    static create(): Downloader;
    run(size: int32, progress: Progress): int32;
}
```

🟦 **C++**

```cpp
int32_t run(int32_t size, Progress progress) override {
    for (int32_t done = 1; done <= size; ++done) {
        if (!progress(done, size)) {
            return done;
        }
    }

    return size;
}
```

🍎 **Swift**

```swift
let sent = try downloader.run(size: 5) { done, total in done < 3 }
```

🅾️ **Objective-C**

```objc
int32_t sent = 0;
[downloader run:5 progress:^BOOL(int32_t done, int32_t total, BOOL *keepGoing, NSError **failure) {
    *keepGoing = done < 3;
    return YES;
} result:&sent error:&error];
```

🤖 **Kotlin**

```kotlin
val sent = downloader.run(5) { done, _ -> done < 3 }
```

🎯 **Dart**

```dart
final sent = downloader.run(5, (done, total) => done < 3);
```

🟨 **JavaScript / TypeScript**

```ts
const sent = downloader.run(5, (done, total) => done < 3);
```

Add `@ownership("retained")` above a callback parameter when C++ may keep the callback after the call returns.

🚫 Not generated yet for ☕ Java, 🐍 Python and 🟪 C#.

## 🧬 Inheritance

📄 **IDL**

```idl
interface Animal +cpp {
    name(): string;
}

interface Dog : Animal +cpp {
    static create(): Dog;
    bark(): string;
}
```

🍎 **Swift**

```swift
let dog = try Dog.create()
let animal: Animal = dog
let again = animal as? Dog
```

🤖 **Kotlin**

```kotlin
val dog = Dog.create()
val animal: Animal = dog
val again: Dog? = Dog.cast(animal)
```

🅾️ **Objective-C**

```objc
InheritDog *again = [InheritDog cast:animal error:&error];
```

🟨 **JavaScript / TypeScript**

```ts
const again = Dog.cast(animal);
```

A cast returns the same implementation, or nothing when it does not offer the derived interface.

🚫 Not generated yet for ☕ Java, 🎯 Dart, 🐍 Python and 🟪 C#.

## 🧩 Generic records

📄 **IDL**

```idl
record Page<T> {
    items: list<T>;
    total: int32;
}

specialize Page<int32> as Numbers;
```

Each instance becomes its own type named from its arguments: `Page<int32_t>` in 🟦 C++, `PageInt32` in 🍎 Swift, 🤖 Kotlin, 🎯 Dart and 🟨 JS/TS, and `GenericsPageInt32` in 🅾️ Objective-C. `specialize` adds the alias `Numbers`.

🚫 Not generated yet for ☕ Java, 🐍 Python and 🟪 C#.

## 🛑 Cancellation

📄 **IDL**

```idl
interface Worker +cpp {
    static create(): Worker;
    slow(token: CancellationToken): int32;
}
```

🟦 **C++**

```cpp
polyglue::CancellationSource source;
const auto value = worker->slow(source.token());
```

🍎 **Swift**

```swift
let source = try PolyGlueCancellationSource()
let value = try worker.slow(token: source.token)
```

🤖 **Kotlin**

```kotlin
val source = CancellationSource()
val value = worker.slow(source.token())
```

🟨 **JavaScript / TypeScript**

```ts
const controller = new AbortController();
const value = worker.slow(controller.signal);
```

A token only observes cancellation. Only its source can cancel.

🚫 Not generated yet for ☕ Java, 🎯 Dart, 🐍 Python and 🟪 C#.

## 🌊 Streams

📄 **IDL**

```idl
interface Ticker +cpp {
    static create(): Ticker;
    ticks(count: int32): Stream<int32>;
}
```

🍎 **Swift**

```swift
for try await tick in try ticker.ticks(count: 3) {
    print(tick)
}
```

🤖 **Kotlin**

```kotlin
ticker.ticks(3).collect { tick -> println(tick) }
```

🟨 **JavaScript / TypeScript**

```ts
for await (const tick of ticker.ticks(3)) {
    console.log(tick);
}
```

Items arrive in order, the consumer asks for more as it reads, and stopping early cancels the producer.

🚫 Not generated yet for 🅾️ Objective-C, ☕ Java, 🎯 Dart, 🐍 Python and 🟪 C#.

## 🔤 Custom names

Each language annotation goes on its own line above the declaration:

📄 **IDL**

```idl
/// A catalog implemented in C++.
interface Catalog +cpp {
    static create(): Catalog;

    /// Returns the title at an index.
    @swift.name("title(at:)")
    @kotlin.name("titleAt")
    @java.name("titleAt")
    @objc.selector("titleAtIndex:error:")
    @dart.name("titleAt")
    @javascript.name("titleAt")
    @typescript.name("titleAt")
    @python.name("title_at")
    title(index: int32): string;
}
```

| Language | Generated name |
| --- | --- |
| 🍎 Swift | `catalog.title(at: 0)` |
| 🅾️ Objective-C | `[catalog titleAtIndex:0 error:&error]` |
| 🤖 Kotlin | `catalog.titleAt(0)` |
| ☕ Java | `catalog.titleAt(0)` |
| 🎯 Dart | `catalog.titleAt(0)` |
| 🟨 JS/TS | `catalog.titleAt(0)` |
| 🐍 Python | `catalog.title_at(0)` |

🚫 `@csharp.name` is not generated yet. C# uses the default PascalCase name `Title`.

## 📝 Documentation and deprecation

`///` comments become each language's documentation: Doxygen, DocC, KDoc, Javadoc, dartdoc, JSDoc and Python docstrings. `@deprecated` marks a declaration in every language.

📄 **IDL**

```idl
/// An old record kept for files saved by earlier versions.
@deprecated("Use Catalog")
record Shelf {
    label: string;
}
```

It becomes `[[deprecated]]` in C++, `@available(*, deprecated)` in Swift, `@Deprecated` in Kotlin, Java and Dart, and a `@deprecated` tag in C, Objective-C and TypeScript.

## 📦 Files, modules and imports

A module's `module.yaml` lists its IDL files. Another module imports its types by name:

📄 **IDL**

```idl
import shop.Book;

interface Reader +cpp {
    static create(): Reader;
    read(book: Book): int32;
}
```

Each language refers to the imported types through the other module's own namespace, package or Swift module. See [Configuration](configuration.md) for the `dependencies` block.

## 👉 Next steps

- 🚀 [Getting started](getting-started.md) walks through a first module.
- 🔌 [Share services between layers](cross-layer-calls.md) covers service slots.
- ⚙️ [Configuration](configuration.md) lists every `module.yaml` setting.
- 📚 Language guides: [C](languages/c.md), [C++](languages/cpp.md), [Swift](languages/swift.md), [Objective-C](languages/objective-c.md), [Kotlin](languages/kotlin.md), [Java](languages/java.md), [Dart](languages/dart.md), [JavaScript](languages/javascript.md), [Python](languages/python.md) and [C#](languages/csharp.md).
