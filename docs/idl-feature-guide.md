# 📘 IDL Feature Guide

This page shows everything you can write in a PolyGlue IDL file and the code you write for it in every supported language. Every example belongs to one small shop app: products, a cart, an HTTP client and the services around them.

## 👋 How to Read This Page

Every code block has one label line above it. The label names the language and what the code does, such as 🍎 **Swift · Create a Cart**. These are the language marks:

| Mark | Language |
| --- | --- |
| 📄 | The PolyGlue IDL or the module YAML |
| ⚙️ | C11 |
| 🟦 | C++20 |
| 🍎 | Swift 6 |
| 🅾️ | Objective-C with ARC |
| 🤖 | Kotlin on Android or a desktop JVM |
| ☕ | Java on a desktop JVM |
| 🎯 | Dart and Flutter |
| 🟨 | JavaScript and TypeScript over WebAssembly |
| 🐍 | CPython |
| 🟪 | C# on .NET |

When a language does not generate a feature yet, a 🚫 line says so. A module that uses such a feature stops `polyglue generate` for that language with `NATIVE_UNSUPPORTED` and writes nothing.

## 📋 Which Language Has What

| Feature | C | C++ | Swift | Obj-C | Kotlin | Java | Dart | JS/TS | Python | C# |
| --- | --- | --- | --- | --- | --- | --- | --- | --- | --- | --- |
| [Create and shared](#-create-and-shared) | ✅ | ✅ | ✅ | ✅ | ✅ | ✅ | ✅ | ✅ | ✅ | ✅ |
| [Interfaces you implement](#-interfaces-you-implement) | ✅ | ✅ | ✅ | ✅ | ✅ | ✅ | ✅ | ✅ | ✅ | ✅ |
| [Records, enums, flags and optionals](#-records-enums-flags-and-optionals) | ✅ | ✅ | ✅ | ✅ | ✅ | ✅ | ✅ | ✅ | ✅ | ✅ |
| [Service slots](#-service-slots) | ✅ | ✅ | ✅ | ✅ | ✅ | ✅ | ✅ | ✅ | ✅ | ✅ |
| [Create a service on first use](#-create-a-service-on-first-use) | 🚫 | 🚫 | ✅ | ✅ | ✅ | ✅ | ✅ | ✅ | ✅ | ✅ |
| [Async calls](#-async-an-http-request) | ✅ | ✅ | ✅ | ✅ | ✅ | ✅ | ✅ | ✅ | ✅ | ✅ |
| [Async implementations](#-implement-an-async-operation) | ✅ | ✅ | ✅ | ✅ | ✅ | ✅ | ✅ | ✅ | ✅ | ✅ |
| [Lists and arrays](#-lists-and-arrays) | ✅ | ✅ | ✅ | ✅ | ✅ | ✅ | ✅ | ✅ | ✅ | ✅ |
| [Sets and maps](#-sets-and-maps) | ✅ | ✅ | ✅ | ✅ | ✅ | ✅ | ✅ | ✅ | ✅ | ✅ |
| [Variants](#-variants) | ✅ | ✅ | ✅ | ✅ | ✅ | ✅ | ✅ | ✅ | ✅ | ✅ |
| [Results](#-results) | ✅ | ✅ | ✅ | ✅ | ✅ | ✅ | ✅ | ✅ | ✅ | ✅ |
| [Date, time and uuid](#-date-time-and-uuid) | ✅ | ✅ | ✅ | ✅ | ✅ | ✅ | ✅ | ✅ | ✅ | ✅ |
| [Constants](#-constants) | ✅ | ✅ | ✅ | ✅ | ✅ | ✅ | ✅ | ✅ | ✅ | ✅ |
| [Callbacks](#-callbacks) | ✅ | ✅ | ✅ | ✅ | ✅ | ✅ | ✅ | ✅ | ✅ | ✅ |
| [Listeners and subscriptions](#-listeners-and-subscriptions) | ✅ | ✅ | ✅ | ✅ | ✅ | ✅ | ✅ | ✅ | ✅ | ✅ |
| [Inheritance](#-inheritance) | ✅ | ✅ | ✅ | ✅ | ✅ | ✅ | ✅ | ✅ | ✅ | ✅ |
| [Generic records](#-generic-records) | ✅ | ✅ | ✅ | ✅ | ✅ | ✅ | ✅ | ✅ | ✅ | ✅ |
| [Cancellation](#-cancellation) | ✅ | ✅ | ✅ | ✅ | ✅ | ✅ | ✅ | ✅ | ✅ | ✅ |
| [Streams](#-streams) | ✅ | ✅ | ✅ | ✅ | ✅ | ✅ | ✅ | ✅ | ✅ | ✅ |
| [Buffers](#-buffers) | ✅ | ✅ | ✅ | ✅ | ✅ | ✅ | ✅ | ✅ | ✅ | ✅ |
| [Weak references](#-weak-references) | ✅ | ✅ | ✅ | ✅ | ✅ | ✅ | ✅ | ✅ | ✅ | ✅ |
| [Custom names](#-custom-names) | ✅ | ✅ | ✅ | ✅ | ✅ | ✅ | ✅ | ✅ | ✅ | ✅ |
| [Overloads](#-overloads) | ✅ | ✅ | ✅ | ✅ | ✅ | ✅ | ✅ | ✅ | ✅ | ✅ |
| [Documentation and deprecation](#-documentation-and-deprecation) | ✅ | ✅ | ✅ | ✅ | ✅ | ✅ | ✅ | ✅ | ✅ | ✅ |

## 🧱 The Model in One Minute

PolyGlue follows the Djinni model. You describe values and interfaces once, and you say which languages implement each interface.

- 🏷️ **Markers** after an interface name say who implements it: `+cpp`, `+c`, `+swift`, `+objc`, `+kotlin`, `+java`, `+dart`, `+js`, `+python` and `+csharp`.
- 📞 **Call-only.** A language that the markers do not name only calls the interface. It never implements it.
- 🏭 **Static operations** live on interfaces implemented in C or C++. Every language calls them directly, such as `Cart.create("Ana")`.
- 🆕 **`create`** returns a new object on every call.
- 🌍 **`shared`** returns the one object the whole app shares. The C++ code makes it thread-safe.
- 🔌 **Service slots** share one object whichever language implements it. See [Service Slots](#-service-slots).
- 📦 **One app binary.** Every module of the app compiles into one native library, and PolyGlue opens it by itself on the first call. On the web, the app calls `await PolyGlue.load()` once at startup.

## 📁 The Example Module

Every example on this page belongs to the `shop` module. Its `module.yaml` declares every language. `model_source: kotlin` gives Kotlin its own data classes, so the Kotlin code on this page uses them. Without it, Kotlin uses the Java classes, as the [configuration guide](configuration.md) explains.

📄 **YAML · Declare the Shop Module**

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
    model_source: kotlin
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

📄 **IDL · Describe Products and the Cart**

```idl
/// The aisle a product belongs to.
enum Category {
    Grocery = 0,
    Electronics = 1,
}

/// Labels a product can carry at the same time.
flags Tags {
    OnSale = 1,
    Fragile = 2,
}

/// A product that every language copies.
record Product {
    name: string;
    priceCents: int32;
    category: Category;
    tags: Tags;
    note: optional<string>;
}

/// A listener that each calling language implements and C++ calls back.
interface CartListener +cpp +c +swift +objc +kotlin +java +dart +js +python +csharp {
    onAdded(product: Product): void;
}

/// A shopping cart implemented in C++.
interface Cart +cpp {
    /// Returns a new cart each time.
    static create(owner: string): Cart;

    /// Returns the one cart the whole app shares.
    static shared(): Cart;

    add(product: Product): int32;
    count(): int32;
    watch(listener: CartListener): void;
}
```

## ⚙️ C Basics: Status, Error Details and Tokens

C has no classes, no exceptions and no garbage collector, so C code works with three small types that the other languages hide. Every C example on this page uses them.

- 🚦 **`polyglue_status` says whether a call worked.** C cannot throw an exception, so every PolyGlue function returns a status instead. `POLYGLUE_OK` means success. Any other value names what failed, such as `POLYGLUE_MISSING_SERVICE` or `POLYGLUE_STALE_HANDLE`, and `polyglue_status_name(status)` turns it into readable text for a log.
- 📝 **`polyglue_error_details` says why a call failed.** The status is only a code. Every runtime function and every generated call that runs an operation takes a last `polyglue_error_details**` output that, after a failure, holds the failing operation, the phase and a message, such as the text of the exception a Kotlin implementation threw. Pass `NULL` when the status is enough. When you pass an address, it stays `NULL` unless the failing side published details, so check it before you read it, and release it with `polyglue_error_details_destroy`, which also accepts `NULL`.
- 🎫 **`polyglue_token` holds an object for you.** A cart lives in C++, and C cannot hold a C++ object. PolyGlue gives C a token instead, a small value that stands for the object, and every call takes the token. Start each token empty with `POLYGLUE_TOKEN_INIT`, let a call fill it in, and call `polyglue_provider_release` when you are done, because C has no collector to do it for you.

⚙️ **C · Use a Status, Error Details and a Token**

```c
#include <stdio.h>

#include "shop.h"

static void print_failure(polyglue_status status, const polyglue_error_details* details) {
    if (details == NULL) {
        printf("%s\n", polyglue_status_name(status));
        return;
    }

    const polyglue_bytes_view message = polyglue_error_details_message(details);
    printf("%s: %.*s\n", polyglue_status_name(status), (int)message.size, (const char*)message.data);
}

static void count_items(void) {
    polyglue_token cart = POLYGLUE_TOKEN_INIT;
    polyglue_error_details* details = NULL;

    polyglue_status status = shop_cart_shared(&cart, &details);

    if (status != POLYGLUE_OK) {
        print_failure(status, details);
        polyglue_error_details_destroy(details);
        return;
    }

    int32_t count = 0;
    status = shop_cart_count(cart, &count, &details);

    if (status != POLYGLUE_OK) {
        print_failure(status, details);
    } else {
        printf("%d items\n", (int)count);
    }

    polyglue_error_details_destroy(details);
    polyglue_provider_release(cart, NULL);
}
```

A failed call leaves the token empty, so the code releases the cart only after the call that filled it succeeded.

## 🏭 Create and Shared

`Cart` is implemented in C++. C++ defines both static operations: `create` builds a new cart, and `shared` returns the same cart every time.

🟦 **C++ · Implement the Cart**

```cpp
#include "shop.hpp"

#include <memory>
#include <mutex>
#include <string>
#include <utility>
#include <vector>

namespace app {

class CppCart final : public shop::Cart {
   public:
    explicit CppCart(std::string owner) : storedOwner(std::move(owner)) {}

    int32_t add(shop::Product product) override {
        std::vector<std::shared_ptr<shop::CartListener>> listeners;
        int32_t count = 0;

        {
            std::lock_guard lock(storedMutex);
            storedProducts.push_back(product);
            listeners = storedListeners;
            count = static_cast<int32_t>(storedProducts.size());
        }

        // Listeners run outside the lock, because code from another language never runs under an internal lock.
        for (const auto& listener : listeners) {
            listener->onAdded(product);
        }

        return count;
    }

    int32_t count() override {
        std::lock_guard lock(storedMutex);
        return static_cast<int32_t>(storedProducts.size());
    }

    void watch(std::shared_ptr<shop::CartListener> listener) override {
        std::lock_guard lock(storedMutex);
        storedListeners.push_back(std::move(listener));
    }

   private:
    std::string storedOwner;
    std::mutex storedMutex;
    std::vector<shop::Product> storedProducts;
    std::vector<std::shared_ptr<shop::CartListener>> storedListeners;
};

}  // namespace app

std::shared_ptr<shop::Cart> shop::Cart::create(std::string owner) {
    return std::make_shared<app::CppCart>(std::move(owner));
}

std::shared_ptr<shop::Cart> shop::Cart::shared() {
    // C++ initializes a function-local static once, even when several threads call at the same time.
    static const std::shared_ptr<shop::Cart> instance = std::make_shared<app::CppCart>("Everyone");
    return instance;
}
```

Compile the generated `shop.cpp` together with this file. It connects the static operations to every other language.

⚙️ **C · Create a Cart and Add a Product**

```c
#include <string.h>

#include "shop.h"

static int add_coffee(void) {
    const char* owner = "Ana";
    polyglue_token cart = POLYGLUE_TOKEN_INIT;
    polyglue_error_details* details = NULL;

    if (shop_cart_create((polyglue_bytes_view){(const uint8_t*)owner, strlen(owner)}, &cart, &details) != POLYGLUE_OK) {
        polyglue_error_details_destroy(details);
        return -1;
    }

    const shop_product coffee = {{(const uint8_t*)"Coffee", 6}, 1299, SHOP_CATEGORY_GROCERY, SHOP_TAGS_ON_SALE, {0, {NULL, 0}}};
    int32_t count = 0;
    const polyglue_status status = shop_cart_add(cart, coffee, &count, &details);
    polyglue_error_details_destroy(details);
    polyglue_provider_release(cart, NULL);
    return status == POLYGLUE_OK ? count : -1;
}
```

⚙️ **C · Get the Shared Cart**

```c
static polyglue_status get_shared_cart(polyglue_token* cart) {
    return shop_cart_shared(cart, NULL);
}
```

🟦 **C++ · Create and Share a Cart**

```cpp
auto cart = shop::Cart::create("Ana");
const auto count = cart->add({"Coffee", 1299, shop::Category::Grocery, shop::Tags::OnSale, std::nullopt});

auto sharedCart = shop::Cart::shared();
```

🍎 **Swift · Create and Share a Cart**

```swift
import Shop

let cart = try Cart.create(owner: "Ana")
let count = try cart.add(product: Product(name: "Coffee", priceCents: 1299, category: .grocery, tags: .onSale))

let sharedCart = try Cart.shared()
```

🅾️ **Objective-C · Create and Share a Cart**

```objc
NSError *error = nil;
ShopCart *cart = [ShopCart create:@"Ana" error:&error];
ShopProduct *coffee = [[ShopProduct alloc] initWithName:@"Coffee" priceCents:1299 category:ShopCategoryGrocery tags:ShopTagsOnSale note:nil];
int32_t count = 0;
[cart add:coffee result:&count error:&error];

ShopCart *sharedCart = [ShopCart sharedWithError:&error];
```

🤖 **Kotlin · Create and Share a Cart**

```kotlin
import com.example.shop.Cart
import com.example.shop.Category
import com.example.shop.Product
import com.example.shop.Tags

val cart = Cart.create("Ana")
val count = cart.add(Product("Coffee", 1299, Category.GROCERY, Tags.ON_SALE))

val sharedCart = Cart.shared()
```

☕ **Java · Create and Share a Cart**

```java
import com.example.shop.java.Cart;
import com.example.shop.java.Category;
import com.example.shop.java.Product;
import com.example.shop.java.Tags;

Cart cart = Cart.create("Ana");
int count = cart.add(new Product("Coffee", 1299, Category.GROCERY, Tags.ON_SALE, null));

Cart sharedCart = Cart.shared();
```

🎯 **Dart · Create and Share a Cart**

```dart
import 'package:shop/shop.dart';

final cart = Cart.create('Ana');
final count = cart.add(Product('Coffee', 1299, Category.grocery, Tags.onSale));

final sharedCart = Cart.shared();
```

🟨 **TypeScript · Create and Share a Cart**

```ts
import { Cart, Category, PolyGlue, Product, Tags } from "./shop/shop.mjs";

await PolyGlue.load();
const cart = Cart.create("Ana");
const count = cart.add(new Product("Coffee", 1299, Category.Grocery, Tags.OnSale));

const sharedCart = Cart.shared();
```

🐍 **Python · Create and Share a Cart**

```python
from shop.api import Cart, Category, Product, Tags

cart = Cart.create("Ana")
count = cart.add(Product("Coffee", 1299, Category.GROCERY, Tags.ON_SALE, None))

shared_cart = Cart.shared()
```

🟪 **C# · Create and Share a Cart**

```csharp
using Example.Shop;

var cart = Cart.Create("Ana");
var count = cart.Add(new Product("Coffee", 1299, Category.Grocery, Tags.OnSale, null));

var sharedCart = Cart.Shared();
```

You never release `cart` yourself. [Release a Reference Early](#-release-a-reference-early) explains why, and when `release()` helps.

## 🧹 Release a Reference Early

A `Cart` you get in Kotlin, Java, Dart, JavaScript, Python or C# is a small object that points to the real cart in C++. When your code stops using it, the garbage collector frees it and tells C++ to free the real cart. Swift, Objective-C and C++ do the same with their last reference. C has no collector, so C code calls `polyglue_provider_release`.

Most apps never call anything. Call `release()` only when an object holds something heavy, such as a camera, a file or a network connection, and you want it freed now instead of whenever the collector runs. After `release()`, a call through that object fails with a stale handle error, which C# reports as `ObjectDisposedException`, and a second `release()` does nothing. The `shared` object lives as long as the app.

🤖 **Kotlin · Release a Cart Now**

```kotlin
val cart = Cart.create("Ana")
cart.add(Product("Coffee", 1299, Category.GROCERY, Tags.ON_SALE))
cart.release()
```

☕ **Java · Release a Cart Now**

```java
Cart cart = Cart.create("Ana");
cart.add(new Product("Coffee", 1299, Category.GROCERY, Tags.ON_SALE, null));
cart.release();
```

🎯 **Dart · Release a Cart Now**

```dart
final cart = Cart.create('Ana');
cart.add(Product('Coffee', 1299, Category.grocery, Tags.onSale));
cart.release();
```

🟨 **TypeScript · Release a Cart Now**

```ts
const cart = Cart.create("Ana");
cart.add(new Product("Coffee", 1299, Category.Grocery, Tags.OnSale));
cart.release();
```

🐍 **Python · Release a Cart Now**

```python
cart = Cart.create("Ana")
cart.add(Product("Coffee", 1299, Category.GROCERY, Tags.ON_SALE, None))
cart.release()
```

🟪 **C# · Release a Cart Now**

```csharp
var cart = Cart.Create("Ana");
cart.Add(new Product("Coffee", 1299, Category.Grocery, Tags.OnSale, null));
cart.Dispose();
```

### 📦 Release a Cart When a Block Ends

Python and C# can also release an object for you. You open a block, use the object inside it, and the language releases the object as soon as the code leaves the block. That happens when the block ends normally, when the code returns from inside it, and when an error is thrown inside it. So the object is always freed right after its work, even when something goes wrong.

Use this form for an object you need only for a short task. After the block, a call through the object fails: Python raises `PolyGlueError` with `STALE_HANDLE`, and C# throws `ObjectDisposedException`.

In Python, the `with` block releases the cart when the indented code ends.

🐍 **Python · Release a Cart When the Block Ends**

```python
with Cart.create("Ana") as cart:
    cart.add(Product("Coffee", 1299, Category.GROCERY, Tags.ON_SALE, None))
```

The `with` block does the same work as this code, which calls `release()` in a `finally` block that runs even after an error.

🐍 **Python · Release a Cart in a Finally Block**

```python
cart = Cart.create("Ana")

try:
    cart.add(Product("Coffee", 1299, Category.GROCERY, Tags.ON_SALE, None))
finally:
    cart.release()
```

C# has two forms. A `using` declaration releases the cart when the method or block that contains it ends.

🟪 **C# · Release a Cart When the Method Ends**

```csharp
using var cart = Cart.Create("Ana");
cart.Add(new Product("Coffee", 1299, Category.Grocery, Tags.OnSale, null));
```

A `using` statement releases the cart at its closing brace, so the rest of the method runs after the cart is gone.

🟪 **C# · Release a Cart When the Braces End**

```csharp
using (var cart = Cart.Create("Ana"))
{
    cart.Add(new Product("Coffee", 1299, Category.Grocery, Tags.OnSale, null));
}
```

Kotlin, Java, Dart and JavaScript have no block form for PolyGlue objects. Call `release()` in a `finally` block when an error may happen before it.

## 🎧 Interfaces You Implement

`CartListener` is marked for every language, so each language can implement it. C++ calls it back every time `add` runs.

⚙️ **C · Implement and Attach a Listener**

```c
#include <stdio.h>

static polyglue_status POLYGLUE_CALL on_added(void* cookie, shop_product product, polyglue_error_details** details) {
    (void)cookie;
    (void)details;
    printf("Added %.*s\n", (int)product.name.size, (const char*)product.name.data);
    return POLYGLUE_OK;
}

static const shop_cart_listener_table listener_table = {{POLYGLUE_ABI_VERSION, sizeof(shop_cart_listener_table)}, on_added};

static void watch_cart(polyglue_token cart) {
    polyglue_token context = POLYGLUE_TOKEN_INIT;
    polyglue_token listener = POLYGLUE_TOKEN_INIT;
    polyglue_runtime_context(&context, NULL);
    shop_cart_listener_bind(context, &listener_table, NULL, NULL, &listener);
    shop_cart_watch(cart, listener, NULL);
    polyglue_provider_release(listener, NULL);
}
```

🟦 **C++ · Implement and Attach a Listener**

```cpp
class CppCartListener final : public shop::CartListener {
   public:
    void onAdded(shop::Product product) override { std::cout << "Added " << product.name << '\n'; }
};

cart->watch(std::make_shared<CppCartListener>());
```

🍎 **Swift · Implement and Attach a Listener**

```swift
final class SwiftCartListener: CartListener, Sendable {
    func onAdded(product: Product) throws {
        print("Added \(product.name)")
    }
}

try cart.watch(listener: SwiftCartListener())
```

🅾️ **Objective-C · Implement and Attach a Listener**

```objc
@interface ObjcCartListener : NSObject <ShopCartListener>
@end

@implementation ObjcCartListener
- (BOOL)onAdded:(ShopProduct *)product error:(NSError **)error {
    NSLog(@"Added %@", product.name);
    return YES;
}
@end

[cart watch:[[ObjcCartListener alloc] init] error:&error];
```

🤖 **Kotlin · Implement and Attach a Listener**

```kotlin
class KotlinCartListener : CartListener {
    override fun onAdded(product: Product) {
        println("Added ${product.name}")
    }
}

cart.watch(KotlinCartListener())
```

☕ **Java · Implement and Attach a Listener**

```java
final class JavaCartListener implements CartListener {
    @Override
    public void onAdded(Product product) {
        System.out.println("Added " + product.name());
    }
}

cart.watch(new JavaCartListener());
```

🎯 **Dart · Implement and Attach a Listener**

```dart
final class DartCartListener implements CartListener {
  @override
  void onAdded(Product product) => print('Added ${product.name}');
}

cart.watch(DartCartListener());
```

🟨 **TypeScript · Implement and Attach a Listener**

```ts
cart.watch({ onAdded: (product) => console.log(`Added ${product.name}`) });
```

🐍 **Python · Implement and Attach a Listener**

```python
from shop.api import CartListener, Product


class PythonCartListener(CartListener):
    def on_added(self, product: Product) -> None:
        print(f"Added {product.name}")


cart.watch(PythonCartListener())
```

🟪 **C# · Implement and Attach a Listener**

```csharp
sealed class CSharpCartListener : CartListener
{
    public void OnAdded(Product product) => Console.WriteLine($"Added {product.Name}");
}

cart.Watch(new CSharpCartListener());
```

> 💡 A language that an interface's markers do not name can only call that interface. Its generated type cannot be implemented there.

## 📦 Records, Enums, Flags and Optionals

A `record` is a plain value that every language copies. An `enum` is a closed set of named numbers, `flags` combine bits, and `optional<T>` may be absent.

| IDL | ⚙️ C | 🟦 C++ | 🍎 Swift | 🅾️ Objective-C | 🤖 Kotlin | ☕ Java | 🎯 Dart | 🟨 JS/TS | 🐍 Python | 🟪 C# |
| --- | --- | --- | --- | --- | --- | --- | --- | --- | --- | --- |
| `record Product` | `shop_product` | `shop::Product` | `struct Product` | `ShopProduct` | `data class Product` | `final class Product` | `final class Product` | `class Product` | frozen `@dataclass Product` | `sealed record Product` |
| `enum Category` | `shop_category` | `enum class Category` | `enum Category` (`.grocery`) | `ShopCategory` | `enum class Category` | `enum Category` | `enum Category` | `Category.Grocery` | `Category.GROCERY` | `enum Category` |
| `flags Tags` | `shop_tags` | `Tags::OnSale \| Tags::Fragile` | `[.onSale, .fragile]` | `ShopTagsOnSale \| …` | `Tags.ON_SALE or Tags.FRAGILE` | `Tags.ON_SALE.or(Tags.FRAGILE)` | `Tags.onSale \| Tags.fragile` | `Tags.combine(...)` | `Tags.ON_SALE \| Tags.FRAGILE` | `Tags.OnSale \| Tags.Fragile` |
| `optional<string>` | `shop_optional_string` | `std::optional<std::string>` | `String?` | `NSString * _Nullable` | `String?` | `String` or `null` | `String?` | `string \| null` | `str \| None` | `string?` |

⚙️ **C · Make a Product**

```c
const shop_product lamp = {{(const uint8_t*)"Lamp", 4}, 4500, SHOP_CATEGORY_ELECTRONICS, SHOP_TAGS_ON_SALE | SHOP_TAGS_FRAGILE, {1, {(const uint8_t*)"glass", 5}}};
```

🟦 **C++ · Make a Product**

```cpp
const shop::Product lamp{"Lamp", 4500, shop::Category::Electronics, shop::Tags::OnSale | shop::Tags::Fragile, "glass"};
```

🍎 **Swift · Make a Product**

```swift
let lamp = Product(name: "Lamp", priceCents: 4500, category: .electronics, tags: [.onSale, .fragile], note: "glass")
```

🅾️ **Objective-C · Make a Product**

```objc
ShopProduct *lamp = [[ShopProduct alloc] initWithName:@"Lamp" priceCents:4500 category:ShopCategoryElectronics tags:ShopTagsOnSale | ShopTagsFragile note:@"glass"];
```

🤖 **Kotlin · Make a Product**

```kotlin
val lamp = Product("Lamp", 4500, Category.ELECTRONICS, Tags.ON_SALE or Tags.FRAGILE, note = "glass")
```

☕ **Java · Make a Product**

```java
Product lamp = new Product("Lamp", 4500, Category.ELECTRONICS, Tags.ON_SALE.or(Tags.FRAGILE), "glass");
```

🎯 **Dart · Make a Product**

```dart
final lamp = Product('Lamp', 4500, Category.electronics, Tags.onSale | Tags.fragile, note: 'glass');
```

🟨 **TypeScript · Make a Product**

```ts
const lamp = new Product("Lamp", 4500, Category.Electronics, Tags.combine(Tags.OnSale, Tags.Fragile), { note: "glass" });
```

🐍 **Python · Make a Product**

```python
lamp = Product("Lamp", 4500, Category.ELECTRONICS, Tags.ON_SALE | Tags.FRAGILE, "glass")
```

🟪 **C# · Make a Product**

```csharp
var lamp = new Product("Lamp", 4500, Category.Electronics, Tags.OnSale | Tags.Fragile, "glass");
```

> 🛡️ Every language checks values at the boundary. An undeclared enum value or flag bit, an integer out of range or invalid UTF-8 fails the call with a typed error instead of crossing.

### 🎛️ Field Defaults and Equality

A field can declare a default value. Each language lets you leave such a field out, and every language except C compares two records by their content.

📄 **IDL · Describe Delivery Options With Defaults**

```idl
/// How a customer wants an order delivered.
record DeliveryOptions {
    address: string;
    giftWrap: bool = false;
    tipCents: int32 = 0;
    note: optional<string> = null;
}
```

⚙️ **C · Set Every Field**

```c
const shop_delivery_options home = {{(const uint8_t *)"Main Street 1", 13}, 0, 0, {0}};
```

C has no default values and no record equality, so you set every field and compare the fields you need.

🟦 **C++ · Leave Out the Defaults and Compare**

```cpp
const shop::DeliveryOptions home{"Main Street 1"};
const shop::DeliveryOptions gift{"Main Street 1", true, 500};
const bool same = home == gift;
```

🍎 **Swift · Leave Out the Defaults and Compare**

```swift
let home = DeliveryOptions(address: "Main Street 1")
let gift = DeliveryOptions(address: "Main Street 1", giftWrap: true, tipCents: 500)
let same = home == gift
```

🅾️ **Objective-C · Leave Out the Defaults and Compare**

```objc
ShopDeliveryOptions *home = [ShopDeliveryOptions makeWithAddress:@"Main Street 1" configure:nil];
ShopDeliveryOptions *gift = [ShopDeliveryOptions makeWithAddress:@"Main Street 1" configure:^(ShopDeliveryOptionsOptions *fields) {
    fields.giftWrap = YES;
    fields.tipCents = 500;
}];
BOOL same = [home isEqual:gift];
```

🤖 **Kotlin · Leave Out the Defaults and Compare**

```kotlin
val home = DeliveryOptions("Main Street 1")
val gift = home.copy(giftWrap = true, tipCents = 500)
val same = home == gift
```

☕ **Java · Leave Out the Defaults and Compare**

```java
DeliveryOptions home = new DeliveryOptions("Main Street 1");
DeliveryOptions gift = new DeliveryOptions("Main Street 1", true, 500, null);
boolean same = home.equals(gift);
```

🎯 **Dart · Leave Out the Defaults and Compare**

```dart
final home = DeliveryOptions('Main Street 1');
final gift = DeliveryOptions('Main Street 1', giftWrap: true, tipCents: 500);
final same = home == gift;
```

🟨 **TypeScript · Leave Out the Defaults and Compare**

```ts
const home = new DeliveryOptions("Main Street 1");
const gift = new DeliveryOptions("Main Street 1", { giftWrap: true, tipCents: 500 });
const same: boolean = home.equals(gift);
```

🐍 **Python · Leave Out the Defaults and Compare**

```python
home = DeliveryOptions(address="Main Street 1")
gift = DeliveryOptions(address="Main Street 1", gift_wrap=True, tip_cents=500)
same = home == gift
```

🟪 **C# · Leave Out the Defaults and Compare**

```csharp
var home = new DeliveryOptions("Main Street 1");
var gift = new DeliveryOptions("Main Street 1", true, 500, null);
var same = home == gift;
```

Java and C# have no default arguments, so a record with defaults gets a second constructor that takes only the fields without a default. A Python record with defaults takes its fields by keyword. C++, Swift, Objective-C, TypeScript and C# compare with the PolyGlue rule, where all NaN values are equal and `+0` differs from `-0`, and the other languages use their own record equality. In C++, Swift and TypeScript, a record that holds an interface, a callback, a `DataRef`, a weak reference, a stream or a cancellation token gets no generated equality, and in C# it keeps the equality of the compiler, which compares that object by identity.

### 📆 Defaults of Dates, Times and Bytes

A date, time, duration or `bytes` field can have a default too. Dates and times are written as text in the ISO 8601 format, and bytes as a list of numbers.

| Type | How to write it | Limits |
| --- | --- | --- |
| `date` | `"2026-12-24"` | A real calendar day from year 1 to 9999 |
| `timestamp` | `"2026-12-24T09:30:00Z"` or `"2026-12-24T09:30:00.250Z"` | Always UTC with a final `Z`, and at most six decimals |
| `duration` | `"PT1H30M"`, `"PT0.25S"` or `"-PT5S"` | Hours, minutes and seconds only, with at most nine decimals |
| `bytes` | `[1, 2, 3]` | Numbers from 0 to 255 |

The generator checks each value, so a day such as `"2027-02-29"` fails with `INVALID_TEMPORAL_LITERAL` before any code is written.

📄 **IDL · Describe a Campaign With Defaults**

```idl
/// A price campaign of the shop.
record Campaign {
    code: string;
    startsOn: date = "2026-12-24";
    opensAt: timestamp = "2026-12-24T09:30:00Z";
    lasts: duration = "PT1H30M";
    badge: bytes = [1, 2, 3];
}
```

⚙️ **C · Set Every Field**

```c
static const uint8_t badge[] = {1, 2, 3};
const shop_campaign campaign = {{(const uint8_t *)"SPRING", 6}, INT64_C(20811), INT64_C(1798104600000000), INT64_C(5400000000000), {badge, 3}};
```

C has no default values, so you write the days, the microseconds and the nanoseconds yourself.

🟦 **C++ · Create a Campaign With the Defaults**

```cpp
const shop::Campaign campaign{"SPRING"};
const std::chrono::nanoseconds length = campaign.lasts;
```

🍎 **Swift · Create a Campaign and Change One Default**

```swift
let campaign = Campaign(code: "SPRING")
let longer = Campaign(code: "SPRING", lasts: PolyGlueDuration(nanoseconds: 7_200_000_000_000))
```

🅾️ **Objective-C · Create a Campaign and Change One Default**

```objc
ShopCampaign *campaign = [ShopCampaign makeWithCode:@"SPRING" configure:nil];
ShopCampaign *longer = [ShopCampaign makeWithCode:@"SPRING" configure:^(ShopCampaignOptions *fields) {
    fields.lasts = [PolyGlueDuration durationWithNanoseconds:7200000000000];
}];
```

🤖 **Kotlin · Create a Campaign and Change One Default**

```kotlin
import com.example.shop.Campaign
import java.time.Duration

val campaign = Campaign("SPRING")
val longer = campaign.copy(lasts = Duration.ofHours(2))
```

☕ **Java · Create a Campaign With the Defaults**

```java
Campaign campaign = new Campaign("SPRING");
Duration length = campaign.lasts();
```

🎯 **Dart · Create a Campaign and Change One Default**

```dart
final campaign = Campaign('SPRING');
final longer = Campaign('SPRING', lasts: FieldValue(PolyGlueDuration.fromDuration(const Duration(hours: 2))));
```

Dart builds these defaults when the record is created, so a value you pass goes inside `FieldValue`.

🟨 **TypeScript · Create a Campaign and Change One Default**

```ts
const campaign = new Campaign("SPRING");
const longer = new Campaign("SPRING", { lasts: 7_200_000_000_000n });
```

🐍 **Python · Create a Campaign and Change One Default**

```python
from polyglue_support.duration import PolyGlueDuration
from shop.api import Campaign

campaign = Campaign(code="SPRING")
longer = Campaign(code="SPRING", lasts=PolyGlueDuration(7_200_000_000_000))
```

🟪 **C# · Create a Campaign With the Defaults**

```csharp
var campaign = new Campaign("SPRING");
var length = campaign.Lasts;
```

## 🔌 Service Slots

Each interface with instance operations has one app-wide service slot. One language puts an object in it with `set`, and every language gets the same object with `get`. Use a slot when the object comes from a language other than C++, or when tests need to swap it. [Share Services Between Layers](cross-layer-calls.md) covers slots in depth.

Only a language that may implement an interface can set its slot. `Cart` is marked `+cpp`, so only C++ sets the cart. `CartListener` is marked for every language, so every language can set the listener, and C++ calls whichever listener is in the slot.

### 📥 Set a Service

C binds the listener table from [Interfaces You Implement](#-interfaces-you-implement) and puts the result in the slot.

⚙️ **C · Set the Listener**

```c
polyglue_token context = POLYGLUE_TOKEN_INIT;
polyglue_token listener = POLYGLUE_TOKEN_INIT;
polyglue_runtime_context(&context, NULL);
shop_cart_listener_bind(context, &listener_table, NULL, NULL, &listener);
polyglue_service_set(shop_cart_listener_service_key(), listener, NULL);
polyglue_provider_release(listener, NULL);
```

🟦 **C++ · Set the Listener and the Cart**

```cpp
#include <polyglue/service-registry.hpp>

polyglue::ServiceRegistry::set<shop::CartListener>(std::make_shared<CppCartListener>());
polyglue::ServiceRegistry::set<shop::Cart>(shop::Cart::shared());
```

🍎 **Swift · Set the Listener**

```swift
try ServiceRegistry.set(CartListener.self, SwiftCartListener())
```

🅾️ **Objective-C · Set the Listener**

```objc
[ShopCartListenerService set:[[ObjcCartListener alloc] init] error:&error];
```

The service functions are generated as extension functions in your module's package, so import them from there.

🤖 **Kotlin · Set the Listener**

```kotlin
import com.example.shop.CartListener
import com.example.shop.set
import polyglue.support.kotlin.ServiceRegistry

ServiceRegistry.set(CartListener::class, KotlinCartListener())
```

☕ **Java · Set the Listener**

```java
import com.example.shop.java.CartListener;
import polyglue.support.ServiceRegistry;

ServiceRegistry.set(CartListener.class, new JavaCartListener());
```

🎯 **Dart · Set the Listener**

```dart
ServiceRegistry.set<CartListener>(DartCartListener());
```

Dart runs its implementations on its own isolate. When C++ calls a Dart listener from another thread, that thread waits while the isolate runs it.

🟨 **TypeScript · Set the Listener**

```ts
ServiceRegistry.set(CartListener, { onAdded: (product) => console.log(`Added ${product.name}`) });
```

🐍 **Python · Set the Listener**

```python
from polyglue_support.services import ServiceRegistry

ServiceRegistry.set(CartListener, PythonCartListener())
```

🟪 **C# · Set the Listener**

```csharp
using PolyGlue;

ServiceRegistry.Set<CartListener>(new CSharpCartListener());
```

The last `set` wins. Every object obtained earlier with `get` reaches the new implementation from its next call on.

### 📤 Get a Service

Any language gets the object in a slot and calls it, whoever set it. Here every language gets the cart that C++ set.

⚙️ **C · Get the Cart**

```c
polyglue_token cart = POLYGLUE_TOKEN_INIT;
int32_t count = 0;
polyglue_service_get(shop_cart_service_key(), &cart, NULL);
shop_cart_count(cart, &count, NULL);
polyglue_provider_release(cart, NULL);
```

🟦 **C++ · Get the Cart**

```cpp
auto cart = polyglue::ServiceRegistry::get<shop::Cart>();
```

🍎 **Swift · Get the Cart**

```swift
let cart = try ServiceRegistry.get(Cart.self)
```

🅾️ **Objective-C · Get the Cart**

```objc
ShopCart *cart = [ShopCartService getWithError:&error];
```

🤖 **Kotlin · Get the Cart**

```kotlin
import com.example.shop.Cart
import com.example.shop.get
import polyglue.support.kotlin.ServiceRegistry

val cart = ServiceRegistry.get(Cart::class)
```

☕ **Java · Get the Cart**

```java
import com.example.shop.java.Cart;
import polyglue.support.ServiceRegistry;

Cart cart = ServiceRegistry.get(Cart.class);
```

🎯 **Dart · Get the Cart**

```dart
final cart = ServiceRegistry.get<Cart>();
```

🟨 **TypeScript · Get the Cart**

```ts
const cart = ServiceRegistry.get(Cart);
```

🐍 **Python · Get the Cart**

```python
from polyglue_support.services import ServiceRegistry

cart = ServiceRegistry.get(Cart)
```

🟪 **C# · Get the Cart**

```csharp
using PolyGlue;

var cart = ServiceRegistry.Get<Cart>();
```

You can call `get` before any language sets the slot. A call through it fails with the missing service status until something is set.

### ❌ Check and Clear a Service

`contains` tells whether the slot holds an object right now. `clear` empties the slot, and it never brings back an earlier object.

⚙️ **C · Check and Clear the Listener**

```c
uint8_t present = 0;
polyglue_service_contains(shop_cart_listener_service_key(), &present, NULL);
polyglue_service_clear(shop_cart_listener_service_key(), NULL);
```

🟦 **C++ · Check and Clear the Listener**

```cpp
const bool present = polyglue::ServiceRegistry::contains<shop::CartListener>();
polyglue::ServiceRegistry::clear<shop::CartListener>();
```

🍎 **Swift · Check and Clear the Listener**

```swift
let present = try ServiceRegistry.contains(CartListener.self)
try ServiceRegistry.clear(CartListener.self)
```

🅾️ **Objective-C · Check and Clear the Listener**

```objc
BOOL present = [ShopCartListenerService containsWithError:&error];
[ShopCartListenerService clearWithError:&error];
```

🤖 **Kotlin · Check and Clear the Listener**

```kotlin
import com.example.shop.clear
import com.example.shop.contains

val present = ServiceRegistry.contains(CartListener::class)
ServiceRegistry.clear(CartListener::class)
```

☕ **Java · Check and Clear the Listener**

```java
boolean present = ServiceRegistry.contains(CartListener.class);
ServiceRegistry.clear(CartListener.class);
```

🎯 **Dart · Check and Clear the Listener**

```dart
final present = ServiceRegistry.contains<CartListener>();
ServiceRegistry.clear<CartListener>();
```

🟨 **TypeScript · Check and Clear the Listener**

```ts
const present = ServiceRegistry.contains(CartListener);
ServiceRegistry.clear(CartListener);
```

🐍 **Python · Check and Clear the Listener**

```python
present = ServiceRegistry.contains(CartListener)
ServiceRegistry.clear(CartListener)
```

🟪 **C# · Check and Clear the Listener**

```csharp
var present = ServiceRegistry.Contains<CartListener>();
ServiceRegistry.Clear<CartListener>();
```

## 🪄 Create a Service on First Use

This section explains `@<language>.implementation`. It lets PolyGlue create a platform class for you the first time something needs it, so your app never has to register that class at startup.

### 🤔 The Problem It Solves

Your shared C++ code sometimes needs something only the platform can do. Here the shop's order logic lives in C++, and when an order ships it wants to tell the shopper "Your order shipped". Showing a notification belongs to each platform: `NotificationManager` in Kotlin on Android, the UserNotifications framework in Swift on iOS and macOS, a toast in C# on Windows and the browser's `Notification` API in JavaScript.

So you describe that need as an interface, and each platform implements it in its own language:

📄 **IDL · Describe the Notifier**

```idl
/// Shows the shopper a notification, such as "Your order shipped".
interface Notifier +kotlin +swift +dart +js +python +csharp {
    allowed(): bool;
    show(title: string, message: string): void;
}
```

`allowed()` tells whether the shopper lets the app show notifications, and `show` shows one. C++ calls `Notifier` through its [service slot](#-service-slots), and the call reaches the Kotlin, Swift or other class that is in the slot.

### 🐢 Without the Annotation

Someone has to create the platform class and put it in the slot before C++ calls it. On Android that is code in your `Application` class:

🤖 **Kotlin · Register the Notifier by Hand**

```kotlin
class ShopApplication : Application() {
    override fun onCreate() {
        super.onCreate()
        ServiceRegistry.set(Notifier::class, AndroidNotifier())
    }
}
```

This works, but it has three weak points:

- 😬 **It is easy to forget.** Every app, test and sample that uses the module must repeat this code.
- ⏱️ **The order matters.** If C++ shows a notification before that line runs, for example from an order update that arrives while the app starts, the call fails with `MissingService`.
- 🔁 **Each platform repeats it.** iOS needs the same line in its app delegate, desktop in its `Main`, and so on.

### ✨ With the Annotation

Instead, you write the class name in the IDL, one line per platform:

📄 **IDL · Name the Class of Each Platform**

```idl
/// Shows the shopper a notification, such as "Your order shipped".
@kotlin.implementation("com.example.app.AndroidNotifier")
@swift.implementation("AppleNotifier")
@dart.implementation("DartNotifier")
@javascript.implementation("WebNotifier")
@python.implementation("shop_app.notices.PythonNotifier")
@csharp.implementation("Example.App.DesktopNotifier")
interface Notifier +kotlin +swift +dart +js +python +csharp {
    allowed(): bool;
    show(title: string, message: string): void;
}
```

Now you write the classes and nothing else. No `Application`, app delegate or `Main` registers anything. The first time any language calls the notifier, PolyGlue creates the class of the platform the app runs on, and the call goes to it.

### ⚙️ How It Works, Step by Step

1. 🏗️ **Generation.** PolyGlue reads the class names from the IDL and writes code that knows how to create each class in its own language.
2. 💤 **App start.** The slot is empty, and nothing is created yet. An app that never shows a notification never pays for it.
3. 📞 **First call.** C++, or any other language, calls `show(...)`. PolyGlue sees the empty slot, creates the named class once with its constructor without arguments, puts it in the slot and then runs `show(...)` on it.
4. ♻️ **Every later call.** The slot holds the object, so every call from every language reaches the same object. It is never created twice, even when several threads make the first call at the same moment.

A few rules make the behavior predictable:

- ✋ **A set comes first.** If code calls `set` before the first call, for example a test that wants a fake notifier that only records what it was asked to show, PolyGlue uses that object and never creates the named class.
- 👀 **Looking does not create.** `get`, `contains` and `observe` never create the class. Only a call through the slot does.
- 🧹 **Clear is final.** After `clear`, the class is not created again. Call `set` if you need a notifier back.
- 💥 **A failure is reported, not retried.** If the class is missing or its constructor throws, that call fails with an error whose details name the class and repeat the constructor's message. Later calls fail with `MissingService`.

### 🗺️ One Class per Platform

Each annotation names the class for one language. An app runs one platform, so one interface can name a class for each platform at the same time. Two languages that run in the same place cannot both name one, because PolyGlue would not know which to create:

| Platform | Name one of these |
| --- | --- |
| 🤖 Android and the JVM | `@kotlin.implementation` or `@java.implementation` |
| 🍎 iOS and macOS | `@swift.implementation` or `@objc.implementation` |
| 🎯 Flutter on mobile and desktop | `@dart.implementation` |
| 🌐 The web | `@javascript.implementation`, or `@dart.implementation` when the module has `targets.dart.web` |
| 🐍 Python | `@python.implementation` |
| 🟪 .NET | `@csharp.implementation` |

The interface must also carry the marker of each language it names, such as `+kotlin` for `@kotlin.implementation`. C and C++ do not use this annotation, because their objects come from [`static create()` and `static shared()`](#-create-and-shared).

### 📞 Show a Notification From C++

This is the same code with or without the annotation. With it, the first call creates the platform class.

🟦 **C++ · Tell the Shopper the Order Shipped**

```cpp
auto notifier = polyglue::ServiceRegistry::get<shop::Notifier>();

if (notifier->allowed()) {
    notifier->show("Order shipped", "Your coffee is on its way.");
}
```

### 🧑‍💻 Write the Class in Each Language

Every class needs a constructor without arguments, because PolyGlue creates it for you. The examples print the notification so they stay short. A real app calls the platform's notification API in `show` and checks the shopper's permission in `allowed`.

#### 🤖 Kotlin

📄 **IDL · Name the Kotlin Class**

```idl
@kotlin.implementation("com.example.app.AndroidNotifier")
```

Write the full package and class name. The class lives in your app's own code.

🤖 **Kotlin · Implement the Notifier**

```kotlin
package com.example.app

import com.example.shop.Notifier

class AndroidNotifier : Notifier {
    override fun allowed(): Boolean = true

    override fun show(title: String, message: String) {
        println("$title: $message")
    }
}
```

Nothing in Kotlin has to run first, so C++ can show a notification right at startup. An interface with async operations needs a class that is also a `CoroutineScope`, and its async operations run there.

#### ☕ Java

Use this line instead of the Kotlin one, with the `+java` marker.

📄 **IDL · Name the Java Class**

```idl
@java.implementation("com.example.app.JavaNotifier")
```

☕ **Java · Implement the Notifier**

```java
package com.example.app;

import com.example.shop.java.Notifier;

public final class JavaNotifier implements Notifier {
    public JavaNotifier() {}

    @Override
    public boolean allowed() {
        return true;
    }

    @Override
    public void show(String title, String message) {
        System.out.println(title + ": " + message);
    }
}
```

The class and its constructor are public. Nothing in Java has to run first.

#### 🍎 Swift

📄 **IDL · Name the Swift Class**

```idl
@swift.implementation("AppleNotifier")
```

🍎 **Swift · Implement the Notifier**

```swift
import Shop

final class AppleNotifier: Notifier, Sendable {
    func allowed() throws -> Bool {
        true
    }

    func show(title: String, message: String) throws {
        print("\(title): \(message)")
    }
}
```

The class has an `init()` without arguments and is `Sendable`, because C++ may call it from any thread. Generation also writes `implementations/shop-implementations.swift`. Add that file to your app target: it creates your class, so the compiler checks that the class exists and conforms. If you forget it, the app does not link and the linker names the missing piece. The [Swift guide](languages/swift.md#-create-a-service-on-first-use) explains the build.

#### 🅾️ Objective-C

Use this line instead of the Swift one, with the `+objc` marker.

📄 **IDL · Name the Objective-C Class**

```idl
@objc.implementation("ShopNotifierImpl")
```

🅾️ **Objective-C · Implement the Notifier**

```objc
@interface ShopNotifierImpl : NSObject <ShopNotifier>
@end

@implementation ShopNotifierImpl

- (BOOL)allowedWithResult:(BOOL *)result error:(NSError **)error {
    *result = YES;
    return YES;
}

- (BOOL)show:(NSString *)title message:(NSString *)message error:(NSError **)error {
    NSLog(@"%@: %@", title, message);
    return YES;
}

@end
```

PolyGlue finds the class by its name and creates it with `[[ShopNotifierImpl alloc] init]`. A missing class fails with `MissingService`, and a class that does not adopt the protocol fails with `IncompatibleContract`. Both messages name the class.

#### 🎯 Dart

📄 **IDL · Name the Dart Class**

```idl
@dart.implementation("DartNotifier")
```

Dart also needs to know which file of your app defines the class, so name it in the module YAML.

📄 **YAML · Name the Dart Library**

```yaml
targets:
  dart:
    package: shop
    implementations: lib/notifier.dart
```

🎯 **Dart · Implement the Notifier**

```dart
import 'package:shop/shop.dart';

final class DartNotifier implements Notifier {
  @override
  bool allowed() => true;

  @override
  void show(String title, String message) => print('$title: $message');
}
```

The file sits in the `lib` folder of your app package. A Flutter app would call a notification plugin in `show`. Dart code runs on its isolate, so the class is created there the first time native code calls it after your app first used the module. If C++ calls before any Dart code used the module, the call fails with `NotReady` and says so. The [Dart guide](languages/dart.md#-named-implementations) has the details.

#### 🟨 JavaScript and TypeScript

📄 **IDL · Name the JavaScript Class**

```idl
@javascript.implementation("WebNotifier")
```

JavaScript also needs to know which file exports the class, so name it in the module YAML. A relative path starts from the generated file.

📄 **YAML · Name the JavaScript Module**

```yaml
targets:
  wasm:
    implementations: ./notifier.mjs
```

🟨 **JavaScript · Implement the Notifier**

```js
export class WebNotifier {
    allowed() {
        return true;
    }

    show(title, message) {
        console.log(`${title}: ${message}`);
    }
}
```

A real web app checks `Notification.permission` in `allowed` and creates a `Notification` in `show`. The class is created the first time native code calls it after your app imported the generated module and called `await PolyGlue.load()`. A call before that fails with `NotReady`, and a module that does not export the class fails with `MissingService` and names it. The [JavaScript guide](languages/javascript.md#-named-implementations) has the details.

#### 🐍 Python

📄 **IDL · Name the Python Class**

```idl
@python.implementation("shop_app.notices.PythonNotifier")
```

Write the module path and the class name. The module must be importable, which means it is on `sys.path`.

🐍 **Python · Implement the Notifier**

```python
from shop.api import Notifier


class PythonNotifier(Notifier):
    def allowed(self) -> bool:
        return True

    def show(self, title: str, message: str) -> None:
        print(f"{title}: {message}")
```

PolyGlue imports `shop_app.notices`, creates `PythonNotifier()` and checks that it is a `Notifier`. An import error or an exception in `__init__` fails the call with `PROVIDER_FAILED` and the exception's text.

#### 🟪 C#

📄 **IDL · Name the C# Class**

```idl
@csharp.implementation("Example.App.DesktopNotifier")
```

Write the namespace and the class name.

🟪 **C# · Implement the Notifier**

```csharp
using Example.Shop;

namespace Example.App;

public sealed class DesktopNotifier : Notifier
{
    public bool Allowed() => true;

    public void Show(string title, string message) => Console.WriteLine($"{title}: {message}");
}
```

The class and its constructor are public. A Windows app would show a toast in `Show`. C# lets native code create it after your app's first PolyGlue call, which most apps make at startup. If C++ calls before that, the call fails with `NotReady` and says so.

### 📞 Use It From Any Language

Every language uses the notifier with the usual [`get`](#-get-a-service), whoever created the object. On Android, a Kotlin screen and the C++ order logic both reach the same `AndroidNotifier`. The first of them to call creates it.

C passes the two texts as byte views.

⚙️ **C · Show a Notification**

```c
static void show_shipped(void) {
    polyglue_token notifier = POLYGLUE_TOKEN_INIT;
    const polyglue_bytes_view title = {(const uint8_t*)"Order shipped", 13};
    const polyglue_bytes_view message = {(const uint8_t*)"Your coffee is on its way.", 26};

    if (polyglue_service_get(shop_notifier_service_key(), &notifier, NULL) != POLYGLUE_OK) {
        return;
    }

    shop_notifier_show(notifier, title, message, NULL);
    polyglue_provider_release(notifier, NULL);
}
```

🟦 **C++ · Show a Notification**

```cpp
polyglue::ServiceRegistry::get<shop::Notifier>()->show("Order shipped", "Your coffee is on its way.");
```

🍎 **Swift · Show a Notification**

```swift
try ServiceRegistry.get(Notifier.self).show(title: "Order shipped", message: "Your coffee is on its way.")
```

🅾️ **Objective-C · Show a Notification**

```objc
[[ShopNotifierService getWithError:&error] show:@"Order shipped" message:@"Your coffee is on its way." error:&error];
```

🤖 **Kotlin · Show a Notification**

```kotlin
import com.example.shop.Notifier
import com.example.shop.get
import polyglue.support.kotlin.ServiceRegistry

ServiceRegistry.get(Notifier::class).show("Order shipped", "Your coffee is on its way.")
```

☕ **Java · Show a Notification**

```java
ServiceRegistry.get(Notifier.class).show("Order shipped", "Your coffee is on its way.");
```

🎯 **Dart · Show a Notification**

```dart
ServiceRegistry.get<Notifier>().show('Order shipped', 'Your coffee is on its way.');
```

🟨 **TypeScript · Show a Notification**

```ts
ServiceRegistry.get(Notifier).show("Order shipped", "Your coffee is on its way.");
```

🐍 **Python · Show a Notification**

```python
ServiceRegistry.get(Notifier).show("Order shipped", "Your coffee is on its way.")
```

🟪 **C# · Show a Notification**

```csharp
ServiceRegistry.Get<Notifier>().Show("Order shipped", "Your coffee is on its way.");
```

[Create an Implementation on First Use](cross-layer-calls.md#-create-an-implementation-on-first-use) has every rule in one place.

## ⏳ Async: An HTTP Request

Mark an operation `async` and every language gets its own async form: a C++ `Future`, Swift `async`, a Kotlin `suspend` function, a Java `CompletableFuture`, a Dart `Future`, a JavaScript `Promise` and a C# `Task`.

📄 **IDL · Describe the HTTP Client**

```idl
/// The answer to an HTTP request.
record HttpResponse {
    status: int32;
    body: string;
}

/// An HTTP client implemented in C++.
interface HttpClient +cpp {
    static create(): HttpClient;
    static shared(): HttpClient;
    async fetch(url: string): HttpResponse;
}
```

> 🌍 `create()` and `shared()` return an interface with `async` operations in every language.

🟦 **C++ · Implement the HTTP Client**

```cpp
#include "shop.hpp"

#include <memory>
#include <string>

namespace app {

class CppHttpClient final : public shop::HttpClient::Provider {
   public:
    void fetch(std::string url, polyglue::Completion<shop::HttpResponse> completion) override {
        // Hand the request to your HTTP stack and complete when the response arrives, from any thread.
        (void)completion.complete(shop::HttpResponse{200, "Hello from " + url});
    }
};

}  // namespace app

std::shared_ptr<shop::HttpClient> shop::HttpClient::create() {
    return HttpClient::wrap(std::make_shared<app::CppHttpClient>());
}

std::shared_ptr<shop::HttpClient> shop::HttpClient::shared() {
    static const auto instance = HttpClient::wrap(std::make_shared<app::CppHttpClient>());
    return instance;
}
```

`shared()` keeps one client in a function-local static, which C++ creates once and safely from any thread. `wrap` binds the provider once, so every language reaches the same client.

> 🧵 Async is not a thread. PolyGlue never starts a thread per call. Your provider completes when its own I/O finishes, and it may complete on any thread.

⚙️ **C · Fetch a Page**

```c
static void POLYGLUE_CALL on_fetched(void* user, polyglue_status status, shop_http_response_owned* response, const polyglue_error_details* details) {
    (void)user;
    (void)details;

    if (status == POLYGLUE_OK) {
        printf("%d\n", response->status);
        shop_http_response_owned_clear(response);
    }
}

static void fetch_page(void) {
    const char* url = "https://example.com";
    polyglue_token context = POLYGLUE_TOKEN_INIT;
    polyglue_token client = POLYGLUE_TOKEN_INIT;
    shop_http_client_shared(&client, NULL);
    polyglue_runtime_context(&context, NULL);
    shop_http_client_fetch_start_completion(context, client, (polyglue_bytes_view){(const uint8_t*)url, strlen(url)}, on_fetched, NULL);
    polyglue_provider_release(client, NULL);
}
```

🟦 **C++ · Fetch a Page**

```cpp
auto client = shop::HttpClient::shared();
const auto response = client->fetch("https://example.com").get();
```

In a C++ coroutine, `co_await client->fetch(url)` waits without blocking the thread.

🍎 **Swift · Fetch a Page**

```swift
let client = try HttpClient.shared()
let response = try await client.fetch(url: "https://example.com")
```

🅾️ **Objective-C · Fetch a Page**

```objc
ShopHttpClient *client = [ShopHttpClient sharedWithError:&error];
[client fetch:@"https://example.com" completion:^(ShopHttpResponse *response, NSError *failure) {
    NSLog(@"%d %@", response.status, response.body);
}];
```

🤖 **Kotlin · Fetch a Page**

```kotlin
val client = HttpClient.shared()
val response = client.fetch("https://example.com")
```

`fetch` is a `suspend` function, so call it from a coroutine. Cancelling the coroutine cancels the request.

☕ **Java · Fetch a Page**

```java
HttpClient client = HttpClient.shared();
client.fetch("https://example.com").thenAccept(response -> System.out.println(response.status()));
```

🎯 **Dart · Fetch a Page**

```dart
final client = HttpClient.shared();
final response = await client.fetch('https://example.com');
```

🟨 **TypeScript · Fetch a Page**

```ts
const client = HttpClient.shared();
const response = await client.fetch("https://example.com");
```

🐍 **Python · Fetch a Page**

```python
client = HttpClient.shared()
response = await client.fetch("https://example.com")
```

`fetch` is an `async def` method, so await it in a coroutine on a running event loop. Cancelling the task ends the await at once and asks C++ to cancel the request.

🟪 **C# · Fetch a Page**

```csharp
using HttpClient = Example.Shop.HttpClient;

var client = HttpClient.Shared();
var response = await client.FetchAsync("https://example.com");
```

`FetchAsync` takes an optional `CancellationToken`. A new .NET project already imports `System.Net.Http`, which has an `HttpClient` of its own, so the `using` line says that the name means the one of the shop.

## 🔁 Implement an Async Operation

Any language can implement an async operation too. Here the shop asks the delivery company when an order will arrive. The answer takes a while, so the operation is async, and whichever language talks to the delivery company puts its `DeliveryEstimator` in the service slot.

📄 **IDL · Describe the Delivery Estimator**

```idl
/// Asks the delivery company when an order arrives.
interface DeliveryEstimator +cpp +c +swift +objc +kotlin +java +dart +js +python +csharp {
    async estimate(): string;
}
```

⚙️ **C · Implement the Delivery Estimator**

```c
static polyglue_status POLYGLUE_CALL estimate(void* cookie, polyglue_token completion, polyglue_token execution) {
    (void)cookie;
    shop_delivery_estimator_estimate_complete(completion, (polyglue_bytes_view){(const uint8_t*)"Tomorrow", 8});
    polyglue_async_execution_end(execution, NULL);
    polyglue_async_execution_release(execution, NULL);
    polyglue_async_completion_release(completion, NULL);
    return POLYGLUE_OK;
}
```

🟦 **C++ · Implement the Delivery Estimator**

```cpp
class CppDeliveryEstimator final : public shop::DeliveryEstimator::Provider {
   public:
    void estimate(polyglue::Completion<std::string> completion) override { (void)completion.complete(std::string("Tomorrow")); }
};

polyglue::ServiceRegistry::set<shop::DeliveryEstimator>(std::make_shared<CppDeliveryEstimator>());
```

🍎 **Swift · Implement the Delivery Estimator**

```swift
final class SwiftDeliveryEstimator: DeliveryEstimator {
    func estimate() async throws -> String { "Tomorrow" }
}

try ServiceRegistry.set(DeliveryEstimator.self, SwiftDeliveryEstimator())
```

🅾️ **Objective-C · Implement the Delivery Estimator**

```objc
@interface ObjcDeliveryEstimator : NSObject <ShopDeliveryEstimator>
@end

@implementation ObjcDeliveryEstimator
- (void)estimateWithCompletion:(void (^)(NSString *, NSError *))completion {
    completion(@"Tomorrow", nil);
}
@end

[ShopDeliveryEstimatorService set:[[ObjcDeliveryEstimator alloc] init] error:&error];
```

🤖 **Kotlin · Implement the Delivery Estimator**

```kotlin
class KotlinDeliveryEstimator : DeliveryEstimator {
    override suspend fun estimate(): String = "Tomorrow"
}

val scope = CoroutineScope(Dispatchers.Default + SupervisorJob())
ServiceRegistry.set(DeliveryEstimator::class, KotlinDeliveryEstimator(), scope)
```

Kotlin runs every call of an async service in the `CoroutineScope` you pass.

☕ **Java · Implement the Delivery Estimator**

```java
final class JavaDeliveryEstimator implements DeliveryEstimator {
    @Override
    public CompletableFuture<String> estimate() {
        return CompletableFuture.completedFuture("Tomorrow");
    }
}

ServiceRegistry.set(DeliveryEstimator.class, new JavaDeliveryEstimator());
```

🎯 **Dart · Implement the Delivery Estimator**

```dart
final class DartDeliveryEstimator implements DeliveryEstimator {
  @override
  Future<String> estimate() async => 'Tomorrow';
}

ServiceRegistry.set<DeliveryEstimator>(DartDeliveryEstimator());
```

🟨 **TypeScript · Implement the Delivery Estimator**

```ts
ServiceRegistry.set(DeliveryEstimator, { estimate: async () => "Tomorrow" });
```

🐍 **Python · Implement the Delivery Estimator**

```python
class PythonDeliveryEstimator(DeliveryEstimator):
    async def estimate(self) -> str:
        return "Tomorrow"


async def main() -> None:
    ServiceRegistry.set(DeliveryEstimator, PythonDeliveryEstimator())
```

Set it inside a running event loop. Its coroutines run on that loop, whichever thread starts them, so a caller in another language must not block that loop's thread while it waits.

🟪 **C# · Implement the Delivery Estimator**

```csharp
public sealed class CSharpDeliveryEstimator : DeliveryEstimator
{
    public async Task<string> EstimateAsync(CancellationToken cancellationToken)
    {
        await Task.Yield();
        return "Tomorrow";
    }
}

ServiceRegistry.Set<DeliveryEstimator>(new CSharpDeliveryEstimator());
```

The token is cancelled when the caller cancels the call.

### 🤝 Pass Your Own Implementation

You can also hand your implementation straight to C++ as an argument, without a service slot. C++ awaits its async operations, and when C++ returns the reference, your language gets its own implementation back.

📄 **IDL · Describe a Tracker That Takes an Estimator**

```idl
interface Tracker +cpp {
    static track(estimator: DeliveryEstimator): string;
    static hold(estimator: DeliveryEstimator): DeliveryEstimator;
}
```

🟦 **C++ · Await the Estimator It Receives**

```cpp
std::string shop::Tracker::track(std::shared_ptr<DeliveryEstimator> estimator) {
    return "Arrives " + estimator->estimate().get();
}

std::shared_ptr<shop::DeliveryEstimator> shop::Tracker::hold(std::shared_ptr<DeliveryEstimator> estimator) {
    return estimator;
}
```

⚙️ **C · Pass the Estimator**

```c
static const shop_delivery_estimator_table estimatorTable = {{POLYGLUE_ABI_VERSION, sizeof(shop_delivery_estimator_table)}, estimate};
polyglue_token context = POLYGLUE_TOKEN_INIT;
polyglue_token estimator = POLYGLUE_TOKEN_INIT;
polyglue_token tracked = POLYGLUE_TOKEN_INIT;
polyglue_runtime_context(&context, NULL);
shop_delivery_estimator_bind(context, &estimatorTable, NULL, NULL, &estimator);

shop_tracker_track(estimator, &tracked, NULL);

polyglue_value_clear(&tracked);
polyglue_provider_release(estimator, NULL);
```

C binds the `estimate` function it implements above into a provider and passes the handle. The C estimator completes at once, so `track` can wait for it.

🍎 **Swift · Pass the Estimator**

```swift
let tracked = try Tracker.track(estimator: SwiftDeliveryEstimator())
let held = try await Tracker.hold(estimator: SwiftDeliveryEstimator()).estimate()
```

🅾️ **Objective-C · Pass the Estimator**

```objc
NSString *tracked = [ShopTracker track:[[ObjcDeliveryEstimator alloc] init] error:&error];
id<ShopDeliveryEstimator> held = [ShopTracker hold:[[ObjcDeliveryEstimator alloc] init] error:&error];
```

🤖 **Kotlin · Pass the Estimator**

```kotlin
val tracked = Tracker.track(KotlinDeliveryEstimator())
val held = Tracker.hold(KotlinDeliveryEstimator()).estimate()
```

☕ **Java · Pass the Estimator**

```java
String tracked = Tracker.track(new JavaDeliveryEstimator());
String held = Tracker.hold(new JavaDeliveryEstimator()).estimate().get();
```

🎯 **Dart · Pass the Estimator**

```dart
final held = Tracker.hold(DartDeliveryEstimator());
final arrives = await held.estimate();
```

🟨 **TypeScript · Pass the Estimator**

```ts
const held = await Tracker.hold({ estimate: async () => "Tomorrow" }).estimate();
```

On the web, C++ cannot block while JavaScript runs, so it keeps the future of an operation it starts and reads it after JavaScript has run, as the [JS/TS guide](languages/javascript.md) shows.

🐍 **Python · Pass the Estimator**

```python
import asyncio

from shop.api import Tracker


async def main() -> None:
    held = Tracker.hold(PythonDeliveryEstimator())
    answer = await held.estimate()
    tracked = await asyncio.to_thread(Tracker.track, held)
```

Lend a Python implementation inside a running event loop, which then runs its coroutines. C++ waits for them, so call `track` from another thread and keep the loop free.

🟪 **C# · Pass the Estimator**

```csharp
var tracked = Tracker.Track(new CSharpDeliveryEstimator());
var held = await Tracker.Hold(new CSharpDeliveryEstimator()).EstimateAsync();
```

Dart runs its implementation on the isolate, so C++ must not block it there: `track` waits for the estimate on the isolate's own thread, so Dart calls only `hold`, which returns the same Dart object. The [Dart guide](languages/dart.md#-pass-a-dart-implementation-to-c) passes a Dart feeder to an async C++ operation instead.

## 🚨 Errors

A failure in another language arrives as your language's own error, with a typed status and a safe message.

| Language | Error |
| --- | --- |
| ⚙️ C | `polyglue_status` return value plus optional `polyglue_error_details` |
| 🟦 C++ | `polyglue::RuntimeError` with `status()` returning `polyglue::Status` |
| 🍎 Swift | `PolyGlueRuntimeError` with `status` and `details` |
| 🅾️ Objective-C | `NSError` in `PolyGlueObjcErrorDomain` with a `PolyGlueStatus` code |
| 🤖 Kotlin | `PolyGlueRuntimeError` with `status` and `details` |
| ☕ Java | `PolyGlueRuntimeError` with `getStatus()` and `getDetails()` |
| 🎯 Dart | `PolyGlueError` with `status` and `details` |
| 🟨 JS/TS | `PolyGlueError` with `status` and `details` |
| 🐍 Python | `PolyGlueError` with `status` and `message` |
| 🟪 C# | `PolyGlueException` with `Status` |

⚙️ **C · Handle a Failed Call**

```c
static void add_or_report(polyglue_token cart, shop_product product) {
    int32_t count = 0;
    polyglue_error_details* details = NULL;

    if (shop_cart_add(cart, product, &count, &details) == POLYGLUE_PROVIDER_FAILED) {
        printf("The cart failed\n");
    }

    polyglue_error_details_destroy(details);
}
```

🟦 **C++ · Handle a Failed Call**

```cpp
try {
    cart->add(product);
} catch (const polyglue::RuntimeError& error) {
    if (error.status() == polyglue::Status::ProviderFailed) {
        std::cerr << error.what() << '\n';
    }
}
```

🍎 **Swift · Handle a Failed Call**

```swift
do {
    _ = try cart.add(product: product)
} catch let error as PolyGlueRuntimeError where error.status == .providerFailed {
    print(error)
}
```

🅾️ **Objective-C · Handle a Failed Call**

```objc
int32_t count = 0;
NSError *error = nil;

if (![cart add:product result:&count error:&error] && error.code == PolyGlueStatusProviderFailed) {
    NSLog(@"%@", error.localizedDescription);
}
```

🤖 **Kotlin · Handle a Failed Call**

```kotlin
try {
    cart.add(product)
} catch (error: PolyGlueRuntimeError) {
    println(error.status)
}
```

☕ **Java · Handle a Failed Call**

```java
try {
    cart.add(product);
} catch (PolyGlueRuntimeError error) {
    System.out.println(error.getStatus());
}
```

🎯 **Dart · Handle a Failed Call**

```dart
try {
  cart.add(product);
} on PolyGlueError catch (error) {
  if (error.status == PolyGlueStatus.providerFailed) {
    print(error);
  }
}
```

🟨 **TypeScript · Handle a Failed Call**

```ts
try {
    cart.add(product);
} catch (error) {
    if (error instanceof PolyGlueError && error.status === PolyGlueStatus.ProviderFailed) {
        console.error(error.message);
    }
}
```

🐍 **Python · Handle a Failed Call**

```python
from polyglue_support.error import PolyGlueError
from polyglue_support.status import PolyGlueStatus

try:
    cart.add(product)
except PolyGlueError as error:
    if error.status == PolyGlueStatus.PROVIDER_FAILED:
        print(error.message)
```

🟪 **C# · Handle a Failed Call**

```csharp
using PolyGlue;

try
{
    cart.Add(product);
}
catch (PolyGlueException error) when (error.Status == PolyGlueStatus.ProviderFailed)
{
    Console.WriteLine(error.Message);
}
```

## 📚 Lists and Arrays

A `list<T>` holds any type, and an `array<T>` is a compact list of numbers.

📄 **IDL · Describe the Catalog**

```idl
interface Catalog +cpp {
    static create(): Catalog;
    products(): list<Product>;
    names(): list<string>;
    prices(): array<int32>;
}
```

| Language | `list<Product>` | `array<int32>` |
| --- | --- | --- |
| ⚙️ C | `shop_list_product` | `polyglue_array_view` |
| 🟦 C++ | `std::vector<Product>` | `std::vector<int32_t>` |
| 🍎 Swift | `[Product]` | `ContiguousArray<Int32>` |
| 🅾️ Objective-C | `NSArray<ShopProduct *> *` | `ShopInt32Array *` |
| 🤖 Kotlin | `List<Product>` | `IntArray` |
| ☕ Java | `List<Product>` | `int[]` |
| 🎯 Dart | `List<Product>` | `Int32List` |
| 🟨 JS/TS | `ReadonlyArray<Product>` | `Int32Array` |
| 🐍 Python | `Sequence[Product]`, read back as a `tuple` | `Sequence[int]`, read back as a `tuple` |
| 🟪 C# | `IReadOnlyList<Product>` | `int[]` |

🟦 **C++ · Implement the Catalog**

```cpp
class CppCatalog final : public shop::Catalog {
   public:
    std::vector<shop::Product> products() override { return {{"Coffee", 1299, shop::Category::Grocery, shop::Tags::OnSale, std::nullopt}}; }
    std::vector<std::string> names() override { return {"Coffee", "Lamp"}; }
    std::vector<int32_t> prices() override { return {1299, 4500}; }
};
```

⚙️ **C · Read the Product Names**

```c
static polyglue_status POLYGLUE_CALL print_names(void* cookie, const polyglue_list_access* list) {
    (void)cookie;

    for (uint64_t index = 0; index < polyglue_list_count(list); ++index) {
        polyglue_bytes_view name = {0};
        polyglue_list_get(list, index, &name, NULL);
        printf("%.*s\n", (int)name.size, (const char*)name.data);
    }

    return POLYGLUE_OK;
}

static void list_names(polyglue_token catalog) {
    polyglue_token names = POLYGLUE_TOKEN_INIT;

    if (shop_catalog_names(catalog, &names, NULL) == POLYGLUE_OK) {
        polyglue_list_read(names, POLYGLUE_LIST_UTF8, print_names, NULL, NULL);
    }

    polyglue_value_clear(&names);
}
```

🟦 **C++ · Read the Product Names**

```cpp
for (const auto& product : shop::Catalog::create()->products()) {
    std::cout << product.name << '\n';
}
```

🍎 **Swift · Read the Product Names**

```swift
let names = try Catalog.create().products().map(\.name)
```

🅾️ **Objective-C · Read the Product Names**

```objc
NSArray<NSString *> *names = [[ShopCatalog createWithError:&error] namesWithError:&error];
```

🤖 **Kotlin · Read the Product Names**

```kotlin
val names = Catalog.create().products().map { it.name }
```

☕ **Java · Read the Product Names**

```java
List<String> names = Catalog.create().products().stream().map(Product::name).toList();
```

🎯 **Dart · Read the Product Names**

```dart
final names = Catalog.create().products().map((product) => product.name).toList();
```

🟨 **TypeScript · Read the Product Names**

```ts
const names = Catalog.create().products().map((product) => product.name);
```

🐍 **Python · Read the Product Names**

```python
names = [product.name for product in Catalog.create().products()]
```

🟪 **C# · Read the Product Names**

```csharp
var names = Catalog.Create().Products().Select(product => product.Name).ToList();
```

## 🔑 Sets and Maps

A `set<T>` holds unique keys, and a `map<K, V>` pairs each key with a value. Keys can be `bool`, integers, `string` or enums.

📄 **IDL · Describe the Inventory**

```idl
interface Inventory +cpp {
    static create(): Inventory;
    skus(): set<string>;
    stock(): map<string, int32>;
}
```

🟦 **C++ · Implement the Inventory**

```cpp
class CppInventory final : public shop::Inventory {
   public:
    std::set<std::string> skus() override { return {"COF-1", "LMP-2"}; }
    std::map<std::string, int32_t> stock() override { return {{"COF-1", 12}, {"LMP-2", 3}}; }
};
```

⚙️ **C · Read the Stock**

```c
static void print_stock(polyglue_token inventory) {
    shop_map_6_string_int32_owned stock = {0};

    if (shop_inventory_stock(inventory, &stock, NULL) == POLYGLUE_OK) {
        for (uint64_t index = 0; index < stock.count; ++index) {
            printf("%d in stock\n", stock.items[index].value);
        }
    }

    shop_map_6_string_int32_owned_clear(&stock);
}
```

🟦 **C++ · Read the Stock**

```cpp
for (const auto& [sku, units] : shop::Inventory::create()->stock()) {
    std::cout << sku << ": " << units << '\n';
}
```

🍎 **Swift · Read the Stock**

```swift
let stock: [PolyGlueTextKey: Int32] = try Inventory.create().stock()
```

🅾️ **Objective-C · Read the Stock**

```objc
NSDictionary<NSString *, NSNumber *> *stock = [[ShopInventory createWithError:&error] stockWithError:&error];
```

🤖 **Kotlin · Read the Stock**

```kotlin
val stock: Map<String, Int> = Inventory.create().stock()
```

☕ **Java · Read the Stock**

```java
Map<String, Integer> stock = Inventory.create().stock();
```

🎯 **Dart · Read the Stock**

```dart
final Map<String, int> stock = Inventory.create().stock();
```

🟨 **TypeScript · Read the Stock**

```ts
const stock: ReadonlyMap<string, number> = Inventory.create().stock();
```

🐍 **Python · Read the Stock**

```python
stock = Inventory.create().stock()
```

🟪 **C# · Read the Stock**

```csharp
IReadOnlyDictionary<string, int> stock = Inventory.Create().Stock();
```

Swift keys text by its exact UTF-8 bytes with `PolyGlueTextKey`, so `é` and `e` plus a combining accent stay two keys. Python returns a set as a `frozenset` and a map as a read-only `types.MappingProxyType`, and takes any set or mapping. C# returns read-only `IReadOnlySet` and `IReadOnlyDictionary` values and takes any set or dictionary.

## 🎭 Variants

A `variant` holds exactly one of its cases, and each case may carry a value.

📄 **IDL · Describe a Discount**

```idl
variant Discount {
    Percent: float64;
    Coupon: string;
    Empty;
}

interface Checkout +cpp {
    static create(): Checkout;
    describe(discount: Discount): string;
}
```

🟦 **C++ · Implement the Checkout**

```cpp
class CppCheckout final : public shop::Checkout {
   public:
    std::string describe(shop::Discount discount) override {
        if (const auto* percent = std::get_if<shop::Discount::Percent>(&discount.value)) {
            return std::to_string(percent->value) + "% off";
        }

        return "no percent";
    }
};
```

⚙️ **C · Describe a Discount**

```c
static void describe_discount(polyglue_token checkout) {
    shop_discount discount = {0};
    discount.tag = SHOP_DISCOUNT_PERCENT;
    discount.payload.percent = 15.0;
    polyglue_token text = POLYGLUE_TOKEN_INIT;
    shop_checkout_describe(checkout, discount, &text, NULL);
    polyglue_value_clear(&text);
}
```

🟦 **C++ · Describe a Discount**

```cpp
const auto text = shop::Checkout::create()->describe(shop::Discount{shop::Discount::Percent{15.0}});
```

🍎 **Swift · Describe a Discount**

```swift
let text = try Checkout.create().describe(discount: .percent(15))
```

🅾️ **Objective-C · Describe a Discount**

```objc
NSString *text = [[ShopCheckout createWithError:&error] describe:[ShopDiscount percent:15] error:&error];
```

🤖 **Kotlin · Describe a Discount**

```kotlin
val text = Checkout.create().describe(Discount.Percent(15.0))
```

☕ **Java · Describe a Discount**

```java
String text = Checkout.create().describe(new Discount.Percent(15.0));
String none = Checkout.create().describe(Discount.Empty.INSTANCE);
```

🎯 **Dart · Describe a Discount**

```dart
final text = Checkout.create().describe(const DiscountPercent(15));
```

🟨 **TypeScript · Describe a Discount**

```ts
const text = Checkout.create().describe(Discount.Percent(15));
```

🐍 **Python · Describe a Discount**

```python
from shop.api import Checkout, DiscountPercent

text = Checkout.create().describe(DiscountPercent(15.0))
```

🟪 **C# · Describe a Discount**

```csharp
var text = Checkout.Create().Describe(new Discount.Percent(15.0));
```

🟪 **C# · Read a Discount**

```csharp
var label = discount switch
{
    Discount.Percent percent => $"{percent.Value}% off",
    Discount.Coupon coupon => $"Coupon {coupon.Value}",
    _ => "No discount",
};
```

A C# variant is an abstract record, and each case is a sealed record nested in it, so `switch` reads the case and cases compare by value.

## ✅ Results

A `Result<T, E>` returns a business failure as a value, separate from runtime errors. A `Result` cannot hold another `Result` directly. Put the inner one in a record field instead.

📄 **IDL · Describe a Payment**

```idl
enum PaymentError {
    Declined = 0,
    Expired = 1,
}

interface Payments +cpp {
    static create(): Payments;
    pay(card: string): Result<int32, PaymentError>;
}
```

🟦 **C++ · Implement the Payments**

```cpp
class CppPayments final : public shop::Payments {
   public:
    polyglue::Result<int32_t, shop::PaymentError> pay(std::string card) override {
        if (card.empty()) {
            return polyglue::Result<int32_t, shop::PaymentError>::failure(shop::PaymentError::Declined);
        }

        return polyglue::Result<int32_t, shop::PaymentError>::success(1001);
    }
};
```

⚙️ **C · Pay With a Card**

```c
static void pay_with_card(polyglue_token payments) {
    shop_result_5_int32_payment_error_owned result = {0};
    shop_payments_pay(payments, (polyglue_bytes_view){(const uint8_t*)"4111", 4}, &result, NULL);
    shop_result_5_int32_payment_error_owned_clear(&result);
}
```

🟦 **C++ · Pay With a Card**

```cpp
const auto result = shop::Payments::create()->pay("4111");
```

🍎 **Swift · Pay With a Card**

```swift
switch try Payments.create().pay(card: "4111") {
case .success(let receipt): print(receipt)
case .failure(let problem): print(problem)
}
```

🅾️ **Objective-C · Pay With a Card**

```objc
ShopInt32PaymentErrorResult *result = [[ShopPayments createWithError:&error] pay:@"4111" error:&error];
```

🤖 **Kotlin · Pay With a Card**

```kotlin
when (val result = Payments.create().pay("4111")) {
    is PolyGlueResult.Success -> println(result.value)
    is PolyGlueResult.Failure -> println(result.error)
}
```

☕ **Java · Pay With a Card**

```java
PolyGlueResult<Integer, PaymentError> result = Payments.create().pay("4111");

if (result instanceof PolyGlueResult.Success<Integer, PaymentError> success) {
    System.out.println(success.value());
} else if (result instanceof PolyGlueResult.Failure<Integer, PaymentError> failure) {
    System.out.println(failure.error());
}
```

🎯 **Dart · Pay With a Card**

```dart
final result = Payments.create().pay('4111');
print(result.isSuccess ? result.value : result.error);
```

🟨 **TypeScript · Pay With a Card**

```ts
const result = Payments.create().pay("4111");
console.log(result.ok ? result.value : result.error);
```

🐍 **Python · Pay With a Card**

```python
from polyglue_support.failure import Failure
from polyglue_support.success import Success
from shop.api import Payments

match Payments.create().pay("4111"):
    case Success(value):
        print(value)
    case Failure(error):
        print(error)
```

`Success` and `Failure` come from `polyglue_support.success` and `polyglue_support.failure`. A Python implementation returns `Success(...)` or `Failure(...)`.

🟪 **C# · Pay With a Card**

```csharp
var paid = Payments.Create().Pay("4111");
Console.WriteLine(paid.IsSuccess ? $"Paid {paid.Value}" : $"Refused: {paid.Error}");
```

A C# result is a `PolyGlueResult<T, E>` from the `PolyGlue` namespace, and a C# implementation returns `PolyGlueResult<T, E>.Success(...)` or `PolyGlueResult<T, E>.Failure(...)`. A `void` success is `PolyGlueUnit.Value`.

## 📅 Date, Time and Uuid

`date` is a calendar day, `timestamp` is a moment in microseconds, `duration` is a span in nanoseconds and `uuid` is a 128-bit identifier. No conversion uses the local time zone.

📄 **IDL · Describe the Delivery**

```idl
interface Delivery +cpp {
    static create(): Delivery;
    nextDay(day: date): date;
    eta(at: timestamp, after: duration): timestamp;
    trackingId(): uuid;
}
```

| Language | `date` | `timestamp` | `duration` | `uuid` |
| --- | --- | --- | --- | --- |
| ⚙️ C | `polyglue_date` | `polyglue_timestamp` | `polyglue_duration` | `polyglue_uuid` |
| 🟦 C++ | `std::chrono::year_month_day` | `polyglue::Timestamp` | `std::chrono::nanoseconds` | `polyglue::Uuid` |
| 🍎 Swift | `PolyGlueDate` | `PolyGlueTimestamp` | `PolyGlueDuration` | `UUID` |
| 🅾️ Objective-C | `PolyGlueDate` | `PolyGlueTimestamp` | `PolyGlueDuration` | `NSUUID` |
| 🤖 Kotlin | `LocalDate` | `Instant` | `Duration` | `UUID` |
| ☕ Java | `LocalDate` | `Instant` | `Duration` | `UUID` |
| 🎯 Dart | `PolyGlueDate` | `PolyGlueTimestamp` | `PolyGlueDuration` | `PolyGlueUuid` |
| 🟨 JS/TS | `PolyGlueDate` | `bigint` microseconds | `bigint` nanoseconds | canonical `string` |
| 🐍 Python | `datetime.date` | `PolyGlueTimestamp` | `PolyGlueDuration` | `uuid.UUID` |
| 🟪 C# | `DateOnly` | `PolyGlueTimestamp` | `PolyGlueDuration` | `Guid` |

🟦 **C++ · Implement the Delivery**

```cpp
class CppDelivery final : public shop::Delivery {
   public:
    std::chrono::year_month_day nextDay(std::chrono::year_month_day day) override { return std::chrono::sys_days{day} + std::chrono::days{1}; }
    polyglue::Timestamp eta(polyglue::Timestamp at, std::chrono::nanoseconds after) override { return at + std::chrono::duration_cast<std::chrono::microseconds>(after); }
    polyglue::Uuid trackingId() override { return polyglue::Uuid{}; }
};
```

⚙️ **C · Estimate the Arrival**

```c
static polyglue_timestamp estimate(polyglue_token delivery) {
    const polyglue_timestamp now = INT64_C(1704067200000000);
    const polyglue_duration thirtyMinutes = INT64_C(1800000000000);
    polyglue_timestamp arrival = 0;
    shop_delivery_eta(delivery, now, thirtyMinutes, &arrival, NULL);
    return arrival;
}
```

🟦 **C++ · Estimate the Arrival**

```cpp
const auto arrival = shop::Delivery::create()->eta(std::chrono::time_point_cast<std::chrono::microseconds>(std::chrono::system_clock::now()), std::chrono::minutes{30});
```

🍎 **Swift · Estimate the Arrival**

```swift
let arrival = try Delivery.create().eta(at: try PolyGlueTimestamp(Date()), after: PolyGlueDuration(nanoseconds: 1_800_000_000_000))
```

🅾️ **Objective-C · Get the Tracking Id**

```objc
NSUUID *trackingId = [[ShopDelivery createWithError:&error] trackingIdWithError:&error];
```

🤖 **Kotlin · Estimate the Arrival**

```kotlin
import com.example.shop.Delivery
import java.time.Duration
import java.time.Instant

val arrival = Delivery.create().eta(Instant.now(), Duration.ofMinutes(30))
```

☕ **Java · Estimate the Arrival**

```java
Instant arrival = Delivery.create().eta(Instant.now(), Duration.ofMinutes(30));
```

🎯 **Dart · Estimate the Arrival**

```dart
final arrival = Delivery.create().eta(PolyGlueTimestamp.fromDateTime(DateTime.now()), PolyGlueDuration.fromDuration(const Duration(minutes: 30)));
```

🟨 **TypeScript · Estimate the Arrival**

```ts
const arrival = Delivery.create().eta(BigInt(Date.now()) * 1000n, 1_800_000_000_000n);
```

🐍 **Python · Estimate the Arrival**

```python
import datetime

from polyglue_support.duration import PolyGlueDuration
from polyglue_support.timestamp import PolyGlueTimestamp
from shop.api import Delivery

now = PolyGlueTimestamp.from_datetime(datetime.datetime.now(datetime.UTC))
arrival = Delivery.create().eta(now, PolyGlueDuration.from_timedelta(datetime.timedelta(minutes=30)))
```

🟪 **C# · Estimate the Arrival**

```csharp
var now = PolyGlueTimestamp.Now();
var arrival = Delivery.Create().Eta(now, PolyGlueDuration.FromTimeSpan(TimeSpan.FromMinutes(30)));
```

Values never round silently. A time finer than a microsecond or out of range fails with a typed error.

## 🔢 Constants

A `const` becomes a constant in every language.

📄 **IDL · Describe the Shop Limits**

```idl
const MaxCartItems: int32 = 100;
const StoreName: string = "Corner Shop";
```

⚙️ **C · Read a Constant**

```c
const int32_t limit = SHOP_MAX_CART_ITEMS;
```

🟦 **C++ · Read a Constant**

```cpp
const int32_t limit = shop::MAX_CART_ITEMS;
```

🍎 **Swift · Read a Constant**

```swift
let limit = maxCartItems
```

🅾️ **Objective-C · Read a Constant**

```objc
int32_t limit = ShopMaxCartItems;
```

🤖 **Kotlin · Read a Constant**

```kotlin
val limit = MAX_CART_ITEMS
```

☕ **Java · Read a Constant**

```java
int limit = ShopConstants.MAX_CART_ITEMS;
```

🎯 **Dart · Read a Constant**

```dart
const limit = maxCartItems;
```

🟨 **TypeScript · Read a Constant**

```ts
const limit = MAX_CART_ITEMS;
```

🐍 **Python · Read a Constant**

```python
from shop.api import MAX_CART_ITEMS

limit = MAX_CART_ITEMS
```

🟪 **C# · Read a Constant**

```csharp
var limit = ShopConstants.MaxCartItems;
```

## 📣 Callbacks

A `callback` is a function type. C++ calls the function you pass while the operation runs.

📄 **IDL · Describe the Photo Uploader**

```idl
callback UploadProgress(done: int32, total: int32): bool;

interface PhotoUploader +cpp {
    static create(): PhotoUploader;
    upload(size: int32, progress: UploadProgress): int32;
}
```

🟦 **C++ · Implement the Photo Uploader**

```cpp
class CppPhotoUploader final : public shop::PhotoUploader {
   public:
    int32_t upload(int32_t size, shop::UploadProgress progress) override {
        for (int32_t done = 1; done <= size; ++done) {
            if (!progress(done, size)) {
                return done;
            }
        }

        return size;
    }
};
```

⚙️ **C · Upload and Report Progress**

```c
static polyglue_status POLYGLUE_CALL keep_going(void* cookie, int32_t done, int32_t total, uint8_t* result, polyglue_error_details** details) {
    (void)cookie;
    (void)total;
    (void)details;
    *result = done < 3;
    return POLYGLUE_OK;
}
```

C passes `keep_going` through a `shop_upload_progress_table` bound with `shop_upload_progress_bind`, the same way as the [listener](#-interfaces-you-implement).

🟦 **C++ · Upload and Report Progress**

```cpp
const auto sent = shop::PhotoUploader::create()->upload(5, [](int32_t done, int32_t total) { return done < 3; });
```

🍎 **Swift · Upload and Report Progress**

```swift
let sent = try PhotoUploader.create().upload(size: 5) { done, total in done < 3 }
```

🅾️ **Objective-C · Upload and Report Progress**

```objc
int32_t sent = 0;
[[ShopPhotoUploader createWithError:&error] upload:5 progress:^BOOL(int32_t done, int32_t total, BOOL *keepGoing, NSError **failure) {
    *keepGoing = done < 3;
    return YES;
} result:&sent error:&error];
```

🤖 **Kotlin · Upload and Report Progress**

```kotlin
val sent = PhotoUploader.create().upload(5) { done, _ -> done < 3 }
```

☕ **Java · Upload and Report Progress**

```java
int sent = PhotoUploader.create().upload(5, (done, total) -> done < 3);
```

🎯 **Dart · Upload and Report Progress**

```dart
final sent = PhotoUploader.create().upload(5, (done, total) => done < 3);
```

🟨 **TypeScript · Upload and Report Progress**

```ts
const sent = PhotoUploader.create().upload(5, (done, total) => done < 3);
```

🐍 **Python · Upload and Report Progress**

```python
sent = PhotoUploader.create().upload(5, lambda done, total: done < 3)
```

🟪 **C# · Upload and Report Progress**

```csharp
var sent = PhotoUploader.Create().Upload(5, (done, total) => done < 3);
```

Add `@ownership("retained")` above a callback parameter when C++ may keep the callback after the call returns.

An `async` operation takes callbacks too, in every language. It keeps a plain callback until the implementation finishes the operation, so the implementation may call it from another thread or after an await. Each language guide shows it under Callbacks in Async Operations.

A record, a list, an optional value or a `Result` can hold callbacks too, also in async operations in every language. Whoever reads the value owns its callbacks and may keep them. A variant case and a map value hold callbacks too. Each language guide shows it under Callbacks in Values.

### 🔔 Listeners and Subscriptions

A listener is an ordinary callback that an implementation keeps. Two patterns cover most apps. A single listener slot holds one callback, and setting another replaces it. A subscription is an interface the implementation returns for each listener, so many listeners stay independent and each one is cancelled on its own.

📄 **IDL · Describe the Battery Monitor**

```idl
callback BatteryListener(level: int32): void;

interface BatterySubscription +cpp {
    cancel(): void;
    active(): bool;
}

interface BatteryMonitor +cpp {
    static create(): BatteryMonitor;
    setListener(@ownership("retained") listener: optional<BatteryListener>): void;
    subscribe(@ownership("retained") listener: BatteryListener): BatterySubscription;
    report(level: int32): int32;
    close(): void;
}
```

🟦 **C++ · Implement the Battery Monitor**

```cpp
class CppBatteryMonitor final : public shop::BatteryMonitor {
   public:
    void setListener(std::optional<shop::BatteryListener> listener) override {
        std::optional<shop::BatteryListener> replaced;

        {
            const std::lock_guard lock(storedMutex);
            replaced = std::exchange(storedListener, std::move(listener));
        }
    }

    std::shared_ptr<shop::BatterySubscription> subscribe(shop::BatteryListener listener) override {
        auto subscription = std::make_shared<CppBatterySubscription>(std::move(listener));
        const std::lock_guard lock(storedMutex);
        storedSubscriptions.push_back(subscription);
        return subscription;
    }

    int32_t report(int32_t level) override {
        std::vector<shop::BatteryListener> recipients;

        {
            const std::lock_guard lock(storedMutex);

            if (storedListener) {
                recipients.push_back(*storedListener);
            }

            for (const auto& subscription : storedSubscriptions) {
                if (auto listener = subscription->listener()) {
                    recipients.push_back(std::move(*listener));
                }
            }
        }

        for (const auto& recipient : recipients) {
            recipient(level);
        }

        return static_cast<int32_t>(recipients.size());
    }

    void close() override {
        std::optional<shop::BatteryListener> cleared;
        std::vector<std::shared_ptr<CppBatterySubscription>> ended;

        {
            const std::lock_guard lock(storedMutex);
            cleared = std::exchange(storedListener, std::nullopt);
            ended = std::exchange(storedSubscriptions, {});
        }

        for (const auto& subscription : ended) {
            subscription->cancel();
        }
    }

   private:
    std::mutex storedMutex;
    std::optional<shop::BatteryListener> storedListener;
    std::vector<std::shared_ptr<CppBatterySubscription>> storedSubscriptions;
};
```

The monitor copies its listeners under the lock and calls them after it lets the lock go, so a listener can call the monitor back. [`CppBatterySubscription`](../examples/subscriptions/cpp/cpp-battery-subscription.hpp) keeps its listener behind its own mutex, and its `cancel()` drops it, so a second cancel does nothing.

⚙️ **C · Listen and Subscribe**

```c
static polyglue_status POLYGLUE_CALL record_level(void* cookie, int32_t level, polyglue_error_details** details) {
    (void)details;
    level_recorder* recorder = cookie;
    recorder->levels[recorder->count++] = level;
    return POLYGLUE_OK;
}

static const shop_battery_listener_table table = {{POLYGLUE_ABI_VERSION, sizeof(shop_battery_listener_table)}, record_level};
polyglue_token listener = POLYGLUE_TOKEN_INIT;
polyglue_token subscription = POLYGLUE_TOKEN_INIT;
int32_t delivered = 0;
shop_battery_listener_bind(context, &table, &recorder, destroy_recorder, &listener);
shop_battery_monitor_set_listener(monitor, shop_optional_battery_listener_some(listener), NULL);
shop_battery_monitor_set_listener(monitor, shop_optional_battery_listener_none(), NULL);
shop_battery_monitor_subscribe(monitor, listener, &subscription, NULL);
shop_battery_monitor_report(monitor, 40, &delivered, NULL);
shop_battery_subscription_cancel(subscription, NULL);
shop_battery_monitor_close(monitor, NULL);
polyglue_provider_release(subscription, NULL);
polyglue_provider_release(listener, NULL);
```

The monitor releases each C listener it kept, and `destroy_recorder` runs once when the last reference goes.

🟦 **C++ · Listen and Subscribe**

```cpp
auto monitor = shop::BatteryMonitor::create();
monitor->setListener([](int32_t level) { std::cout << "Battery " << level << "\n"; });
monitor->setListener(std::nullopt);
auto subscription = monitor->subscribe([](int32_t level) { std::cout << "Battery " << level << "\n"; });
monitor->report(40);
subscription->cancel();
monitor->close();
```

🍎 **Swift · Listen and Subscribe**

```swift
let monitor = try BatteryMonitor.create()
try monitor.setListener(listener: { level in print("Battery \(level)") })
try monitor.setListener(listener: nil)
let subscription = try monitor.subscribe(listener: { level in print("Battery \(level)") })
_ = try monitor.report(level: 40)
try subscription.cancel()
try monitor.close()
```

🅾️ **Objective-C · Listen and Subscribe**

```objc
ShopBatteryListener listener = ^BOOL(int32_t level, NSError **failure) {
    NSLog(@"Battery %d", level);
    return YES;
};
ShopBatteryMonitor *monitor = [ShopBatteryMonitor createWithError:&error];
[monitor setListener:listener error:&error];
[monitor setListener:nil error:&error];
ShopBatterySubscription *subscription = [monitor subscribe:listener error:&error];
int32_t delivered = 0;
[monitor report:40 result:&delivered error:&error];
[subscription cancelWithError:&error];
[monitor closeWithError:&error];
```

🤖 **Kotlin · Listen and Subscribe**

```kotlin
val monitor = BatteryMonitor.create()
monitor.setListener { level -> println("Battery $level") }
monitor.setListener(null)
val subscription = monitor.subscribe { level -> println("Battery $level") }
monitor.report(40)
subscription.cancel()
monitor.close()
```

☕ **Java · Listen and Subscribe**

```java
BatteryMonitor monitor = BatteryMonitor.create();
monitor.setListener(level -> System.out.println("Battery " + level));
monitor.setListener(null);
BatterySubscription subscription = monitor.subscribe(level -> System.out.println("Battery " + level));
monitor.report(40);
subscription.cancel();
monitor.close();
```

🎯 **Dart · Listen and Subscribe**

```dart
final monitor = BatteryMonitor.create();
monitor.setListener((level) => print('Battery $level'));
monitor.setListener(null);
final subscription = monitor.subscribe((level) => print('Battery $level'));
monitor.report(40);
subscription.cancel();
monitor.close();
```

🟨 **TypeScript · Listen and Subscribe**

```ts
const monitor = BatteryMonitor.create();
monitor.setListener((level: number) => console.log(`Battery ${level}`));
monitor.setListener(null);
const subscription = monitor.subscribe((level: number) => console.log(`Battery ${level}`));
monitor.report(40);
subscription.cancel();
monitor.close();
```

🐍 **Python · Listen and Subscribe**

```python
monitor = BatteryMonitor.create()
monitor.set_listener(lambda level: print(f"Battery {level}"))
monitor.set_listener(None)
subscription = monitor.subscribe(lambda level: print(f"Battery {level}"))
monitor.report(40)
subscription.cancel()
monitor.close()
```

🟪 **C# · Listen and Subscribe**

```csharp
var monitor = BatteryMonitor.Create();
monitor.SetListener(level => Console.WriteLine($"Battery {level}"));
monitor.SetListener(null);
var subscription = monitor.Subscribe(level => Console.WriteLine($"Battery {level}"));
monitor.Report(40);
subscription.Cancel();
monitor.Close();
```

Setting the slot again replaces its listener, and setting `null` clears it. Cancelling one subscription leaves the others, and closing the monitor ends every subscription. A listener that keeps its monitor alive forms a cycle, so cancel the subscription or close the monitor when you are done. In Kotlin, Java, Dart, TypeScript, Python and C# the collector releases the monitor and its subscriptions, and `release()` (`Dispose()` in C#) releases them at once.

## 🧬 Inheritance

An interface can extend one other interface. A derived object works wherever its base is expected.

📄 **IDL · Describe Payments by Card**

```idl
interface Payment +cpp {
    amount(): int32;
}

interface CardPayment : Payment +cpp {
    static create(): CardPayment;
    lastDigits(): string;
}
```

🟦 **C++ · Implement a Card Payment**

```cpp
class CppCardPayment final : public shop::CardPayment {
   public:
    int32_t amount() override { return 1299; }
    std::string lastDigits() override { return "4242"; }
};
```

⚙️ **C · Read the Amount**

```c
static int32_t read_amount(polyglue_token payment) {
    int32_t amount = 0;
    shop_payment_amount(payment, &amount, NULL);
    return amount;
}
```

🟦 **C++ · Use a Card Payment as a Payment**

```cpp
std::shared_ptr<shop::Payment> payment = shop::CardPayment::create();
const auto amount = payment->amount();
```

🍎 **Swift · Cast a Payment Back to a Card Payment**

```swift
let payment: Payment = try CardPayment.create()
let card = payment as? CardPayment
```

🅾️ **Objective-C · Cast a Payment Back to a Card Payment**

```objc
ShopCardPayment *card = [ShopCardPayment cast:payment error:&error];
```

🤖 **Kotlin · Cast a Payment Back to a Card Payment**

```kotlin
val payment: Payment = CardPayment.create()
val card: CardPayment? = CardPayment.cast(payment)
```

☕ **Java · Cast a Payment Back to a Card Payment**

```java
Payment payment = CardPayment.create();
CardPayment card = CardPayment.cast(payment);
```

🎯 **Dart · Cast a Payment Back to a Card Payment**

```dart
final Payment payment = CardPayment.create();
final card = payment is CardPayment ? payment : null;
```

🟨 **TypeScript · Cast a Payment Back to a Card Payment**

```ts
const card = CardPayment.cast(payment);
```

🐍 **Python · Cast a Payment Back to a Card Payment**

```python
if isinstance(payment, CardPayment):
    print(payment.last_digits())
```

🟪 **C# · Cast a Payment Back to a Card Payment**

```csharp
if (payment is CardPayment card)
{
    Console.WriteLine(card.LastDigits());
}
```

A cast returns the same object, or nothing when the object does not offer the derived interface. In 🍎 Swift, 🎯 Dart, 🐍 Python and 🟪 C# a received object already has its most derived type, so the language's own `as?`, `is` or `isinstance` casts it. A C# class that only calls an interface extends the class of its base, and a C# interface extends its base interface.

## 🧩 Generic Records

A generic record takes type parameters. `specialize` gives one instance a short name.

📄 **IDL · Describe a Page of Products**

```idl
record Page<T> {
    items: list<T>;
    total: int32;
}

specialize Page<Product> as ProductPage;

interface Listing +cpp {
    static create(): Listing;
    firstPage(): ProductPage;
}
```

Each instance becomes its own type named from its arguments: `Page<Product>` in 🟦 C++, `PageProduct` in 🍎 Swift, 🤖 Kotlin, 🎯 Dart and 🟨 JS/TS, and `ShopPageProduct` in 🅾️ Objective-C. `ProductPage` is an alias of that type. ☕ Java and 🟪 C# have no type aliases, so there the instance is the class `ProductPage` itself, and an instance without a `specialize` name is `PageProduct`.

🟦 **C++ · Implement the Listing**

```cpp
class CppListing final : public shop::Listing {
   public:
    shop::Page<shop::Product> firstPage() override { return {{{"Coffee", 1299, shop::Category::Grocery, shop::Tags::OnSale, std::nullopt}}, 1}; }
};
```

⚙️ **C · Read the First Page**

```c
polyglue_token listing = POLYGLUE_TOKEN_INIT;
shop_page_product_owned page = {0};
shop_listing_create(&listing, NULL);

if (shop_listing_first_page(listing, &page, NULL) == POLYGLUE_OK) {
    printf("%d products\n", page.total);
    shop_page_product_owned_clear(&page);
}

polyglue_provider_release(listing, NULL);
```

🟦 **C++ · Read the First Page**

```cpp
const auto page = shop::Listing::create()->firstPage();
```

🍎 **Swift · Read the First Page**

```swift
let page: ProductPage = try Listing.create().firstPage()
```

🅾️ **Objective-C · Read the First Page**

```objc
ShopPageProduct *page = [[ShopListing createWithError:&error] firstPageWithError:&error];
```

🤖 **Kotlin · Read the First Page**

```kotlin
val page: PageProduct = Listing.create().firstPage()
```

☕ **Java · Read the First Page**

```java
ProductPage page = Listing.create().firstPage();
```

🎯 **Dart · Read the First Page**

```dart
final PageProduct page = Listing.create().firstPage();
```

🟨 **TypeScript · Read the First Page**

```ts
const page = Listing.create().firstPage();
```

🐍 **Python · Read the First Page**

```python
page: ProductPage = Listing.create().first_page()
```

C reads the page as a generated `shop_page_product_owned` struct and clears it when done. Python generates the dataclass `PageProduct`, and `ProductPage` is the same class.

🟪 **C# · Read the First Page**

```csharp
ProductPage page = Listing.Create().FirstPage();
```

A module that imports a generic record uses the instances its dependency owns, such as `Page<Product>` when the dependency declares `specialize Page<Product> as ProductPage;` or uses it. The importing module gets no copy, so every module passes the same type. A module can also create its own instance of a generic record from another module, such as `Page<Order>` in the orders module. The orders module owns that instance and names it like its own types, such as `PageOrder`. In C++ it is a specialization of the other module's template, such as `catalog::Page<orders::Order>`.

An argument can also be a list, an optional, an interface or a shared buffer, such as `Page<list<Order>>`, `Page<optional<Order>>`, `Page<Courier>` or `Page<DataRef>`. Its name spells the argument, such as `PageListOrder`, `PageOptionalOrder`, `PageCourier` and `PageDataRef`, and C uses `shop_page_data_ref`. Swift puts the element first for lists, as in `PageOrderList`.

## 🛑 Cancellation

A `CancellationToken` parameter lets the caller ask a long operation to stop. A token only observes cancellation, and only its source can cancel.

📄 **IDL · Describe the Search**

```idl
interface Search +cpp {
    static create(): Search;
    count(query: string, token: CancellationToken): int32;
}
```

🟦 **C++ · Implement the Search**

```cpp
class CppSearch final : public shop::Search {
   public:
    int32_t count(std::string query, polyglue::CancellationToken token) override { return token.requested() ? 0 : static_cast<int32_t>(query.size()); }
};
```

⚙️ **C · Search With a Token**

```c
polyglue_token context = POLYGLUE_TOKEN_INIT;
polyglue_token source = POLYGLUE_TOKEN_INIT;
polyglue_token token = POLYGLUE_TOKEN_INIT;
polyglue_token search = POLYGLUE_TOKEN_INIT;
int32_t matches = 0;
polyglue_runtime_context(&context, NULL);
polyglue_cancel_source_create(context, &source, NULL);
polyglue_cancel_source_token(source, &token, NULL);

shop_search_create(&search, NULL);
shop_search_count(search, (polyglue_bytes_view){(const uint8_t *)"coffee", 6}, token, &matches, NULL);

polyglue_provider_release(search, NULL);
polyglue_cancel_token_release(token, NULL);
polyglue_cancel_source_release(source, NULL);
```

🟦 **C++ · Search With a Token**

```cpp
polyglue::CancellationSource source;
const auto matches = shop::Search::create()->count("coffee", source.token());
```

🍎 **Swift · Search With a Token**

```swift
let source = try PolyGlueCancellationSource()
let matches = try Search.create().count(query: "coffee", token: source.token)
```

🅾️ **Objective-C · Search With a Token**

```objc
PolyGlueObjcCancellationSource *source = [[PolyGlueObjcCancellationSource alloc] initWithError:&error];
int32_t matches = 0;
[[ShopSearch createWithError:&error] count:@"coffee" token:source.token result:&matches error:&error];
```

🤖 **Kotlin · Search With a Token**

```kotlin
val source = CancellationSource()
val matches = Search.create().count("coffee", source.token())
```

☕ **Java · Search With a Token**

```java
CancellationSource source = new CancellationSource();
int matches = Search.create().count("coffee", source.token());
```

🎯 **Dart · Search With a Token**

```dart
final source = CancellationSource();
final matches = Search.create().count('coffee', source.token());
```

🟨 **TypeScript · Search With a Token**

```ts
const controller = new AbortController();
const matches = Search.create().count("coffee", controller.signal);
```

🐍 **Python · Search With a Token**

```python
from polyglue_support.cancellation_source import CancellationSource
from shop.api import Search

source = CancellationSource()
matches = Search.create().count("coffee", source.token())
```

Python imports `CancellationSource` from `polyglue_support.cancellation_source`, and a Python implementation reads `token.is_cancelled`.

🟪 **C# · Search With a Token**

```csharp
var source = new CancellationTokenSource();
var matches = Search.Create().Count("coffee", source.Token);
```

C# uses the standard `System.Threading.CancellationToken`. A C# implementation receives one that is cancelled when the caller cancels. On an `async` operation the declared token also cancels the operation, so the method takes no second token.

## 🌊 Streams

A `Stream<T>` sends many values over time. Items arrive in order, the reader asks for more as it reads, and stopping early cancels the producer.

📄 **IDL · Describe the Order Feed**

```idl
interface OrderFeed +cpp {
    static create(): OrderFeed;
    updates(count: int32): Stream<int32>;
}
```

🟦 **C++ · Implement the Order Feed**

```cpp
class CppOrderFeed final : public shop::OrderFeed {
   public:
    using Updates = decltype(std::declval<shop::OrderFeed&>().updates(0));

    Updates updates(int32_t count) override {
        auto [producer, source] = Updates::create(2);
        storedWorkers.emplace_back([count, producer = std::move(producer)]() mutable {
            for (int32_t index = 0; index < count; ++index) {
                producer.send(index);
            }

            producer.end();
        });
        return std::move(source);
    }

   private:
    std::vector<std::jthread> storedWorkers;
};
```

Any language can implement a stream too. Here the warehouse reports the number of each order it packs, and whichever language runs the packing screen puts its `Warehouse` in the service slot.

📄 **IDL · Describe the Warehouse**

```idl
/// Reports each order the warehouse packs.
interface Warehouse +cpp +c +swift +objc +kotlin +java +dart +js +python +csharp {
    packed(count: int32): Stream<int32>;
}
```

Each language returns its own lazy sequence, and PolyGlue reads it only as the reader asks for items. When the reader stops early, the sequence stops too.

⚙️ **C · Implement the Warehouse**

```c
static polyglue_token packedProducer = POLYGLUE_TOKEN_INIT;
static int32_t packedRemaining = 0;

static polyglue_status POLYGLUE_CALL packed(void *cookie, int32_t count, shop_warehouse_packed_submit submit, void *resultCookie, polyglue_error_details **details) {
    const polyglue_token *context = cookie;
    polyglue_token source = POLYGLUE_TOKEN_INIT;
    (void)details;
    const polyglue_status status = polyglue_stream_create(*context, POLYGLUE_STREAM_DEFAULT_CAPACITY, &packedProducer, &source, NULL);

    if (status != POLYGLUE_OK) {
        return status;
    }

    packedRemaining = count;
    return submit(resultCookie, source);
}

static void send_next_order(void) {
    if (packedRemaining == 0) {
        polyglue_stream_end(packedProducer, POLYGLUE_OK, NULL);
        polyglue_stream_release(packedProducer, NULL);
        return;
    }

    if (shop_stream_int32_offer(packedProducer, packedRemaining) == POLYGLUE_OK) {
        packedRemaining -= 1;
    }
}
```

C keeps the producer and offers each order once the reader asks for more. `shop_stream_int32_offer` returns `POLYGLUE_NOT_READY` while the reader has not asked, and the producer keeps the item.

🤖 **Kotlin · Implement the Warehouse**

```kotlin
class KotlinWarehouse : Warehouse {
    override fun packed(count: Int): Flow<Int> = flow {
        for (index in 0 until count) {
            emit(index)
        }
    }
}
```

🍎 **Swift · Implement the Warehouse**

```swift
final class SwiftWarehouse: Warehouse, Sendable {
    func packed(count: Int32) throws -> PolyGlueStream<Int32> {
        PolyGlueStream(AsyncStream { continuation in
            for index in 0..<count { continuation.yield(index) }
            continuation.finish()
        })
    }
}
```

🟪 **C# · Implement the Warehouse**

```csharp
public sealed class CSharpWarehouse : Warehouse
{
    public async IAsyncEnumerable<int> Packed(int count)
    {
        for (var index = 0; index < count; index++)
        {
            await Task.Yield();
            yield return index;
        }
    }
}
```

🟨 **TypeScript · Implement the Warehouse**

```ts
const warehouse = {
  async *packed(count: number) {
    for (let index = 0; index < count; index += 1) {
      yield index;
    }
  },
};
```

🐍 **Python · Implement the Warehouse**

```python
from collections.abc import AsyncIterator

from shop.api import Warehouse


class PythonWarehouse(Warehouse):
    async def packed(self, count: int) -> AsyncIterator[int]:
        for index in range(count):
            yield index
```

☕ **Java · Implement the Warehouse**

```java
public final class JavaWarehouse implements Warehouse {
    @Override
    public Flow.Publisher<Integer> packed(int count) {
        return new CountingPublisher<>(count, index -> (int) index, null);
    }
}
```

Java returns any `Flow.Publisher`. `CountingPublisher` here is a small publisher from [examples/java](../examples/java) that publishes items as they are requested.

🅾️ **Objective-C · Implement the Warehouse**

```objc
- (nullable PolyGlueObjcStream<NSNumber *> *)packed:(int32_t)count error:(NSError **)error {
    __block int32_t next = 0;

    return [PolyGlueObjcStream streamWithProducer:^(void (^deliver)(NSNumber *, NSError *)) {
        deliver(next < count ? @(next++) : nil, nil);
    }];
}
```

Objective-C builds the stream from a producer block. PolyGlue runs the block once for each item it needs, and the block calls `deliver` with the item, with `nil` to end the stream, or with an error to fail it. This code comes from [examples/apple/objc/tasks](../examples/apple/objc/tasks).

🎯 **Dart · Implement the Warehouse**

```dart
final class DartWarehouse implements Warehouse {
  @override
  Stream<int> packed(int count) async* {
    for (var index = 0; index < count; ++index) {
      yield index;
    }
  }
}
```

🟦 **C++ · Read the Order Updates**

```cpp
auto feed = shop::OrderFeed::create();
auto subscription = feed->updates(3).subscribe();
subscription.request(3);

while (auto update = subscription.next()) {
    std::cout << *update << '\n';
}
```

⚙️ **C · Read the Order Updates**

```c
static polyglue_token updates = POLYGLUE_TOKEN_INIT;

static void POLYGLUE_CALL forget_updates(void *data) {
    (void)data;
}

static void POLYGLUE_CALL read_updates(void *data) {
    polyglue_token *subscription = data;
    shop_stream_int32_event event;

    while (shop_stream_int32_take(*subscription, &event) == POLYGLUE_OK) {
        if (event.kind == POLYGLUE_STREAM_END) {
            printf("Done: %s\n", polyglue_status_name(event.status));
            shop_stream_int32_event_clear(&event);
            polyglue_stream_clear(subscription);
            return;
        }

        printf("%d\n", event.value);
        shop_stream_int32_event_clear(&event);
    }

    polyglue_notification wake = {subscription, read_updates, forget_updates};
    polyglue_stream_watch(*subscription, &wake, NULL);
}

polyglue_token feed = POLYGLUE_TOKEN_INIT;
polyglue_token source = POLYGLUE_TOKEN_INIT;
shop_order_feed_create(&feed, NULL);
shop_order_feed_updates(feed, 3, &source, NULL);
polyglue_stream_subscribe(source, &updates, NULL);
polyglue_stream_clear(&source);
polyglue_stream_request(updates, 3, NULL);
read_updates(&updates);
```

The `_take` function returns each update that has arrived, and `POLYGLUE_NOT_READY` when none has. Then `polyglue_stream_watch` calls `read_updates` once more, on the thread that sends the next update or ends the stream. Clear each event to release its item, and call `polyglue_stream_cancel` to stop early, which also stops the producer. The [C guide](languages/c.md#-streams) shows how a C producer offers items.

🍎 **Swift · Read the Order Updates**

```swift
for try await update in try OrderFeed.create().updates(count: 3) {
    print(update)
}
```

🅾️ **Objective-C · Read the Order Updates**

```objc
static void readUpdates(PolyGlueObjcStream<NSNumber *> *updates) {
    [updates nextWithCompletion:^(NSNumber *update, NSError *error) {
        if (update != nil) {
            NSLog(@"%@", update);
            readUpdates(updates);
        }
    }];
}

ShopOrderFeed *feed = [ShopOrderFeed createWithError:&error];
readUpdates([feed updates:3 error:&error]);
```

An Objective-C stream asks for one item at a time. Each completion runs on a global queue with the next item, with `nil` at the end, or with an error. Call `cancel` to stop early, which also stops the producer.

🤖 **Kotlin · Read the Order Updates**

```kotlin
OrderFeed.create().updates(3).collect { update -> println(update) }
```

☕ **Java · Read the Order Updates**

```java
OrderFeed.create().updates(3).subscribe(new Flow.Subscriber<Integer>() {
    private Flow.Subscription subscription;

    @Override
    public void onSubscribe(Flow.Subscription subscription) {
        this.subscription = subscription;
        subscription.request(1);
    }

    @Override
    public void onNext(Integer update) {
        System.out.println(update);
        subscription.request(1);
    }

    @Override
    public void onError(Throwable failure) {
        failure.printStackTrace();
    }

    @Override
    public void onComplete() {
        System.out.println("Done");
    }
});
```

A Java stream is a `java.util.concurrent.Flow.Publisher` that accepts one subscriber. Request items as you read them, and call `cancel()` on the subscription to stop early.

🎯 **Dart · Read the Order Updates**

```dart
await for (final update in OrderFeed.create().updates(3)) {
  print(update);
}
```

🟨 **TypeScript · Read the Order Updates**

```ts
for await (const update of OrderFeed.create().updates(3)) {
    console.log(update);
}
```

🐍 **Python · Read the Order Updates**

```python
async for update in OrderFeed.create().updates(3):
    print(update)
```

A Python stream is an async iterator that asks for one item at a time. Call `await updates.aclose()` to stop early, which also stops the producer.

🟪 **C# · Read the Order Updates**

```csharp
await foreach (var update in OrderFeed.Create().Updates(3))
{
    Console.WriteLine(update);
}
```

A C# stream is an `IAsyncEnumerable<T>` that asks for one item at a time. Leaving the loop early, or cancelling the token you pass with `WithCancellation`, also stops the producer.

Keep the object that produces the stream alive while you read it, as `feed` does here.

## 🧱 Buffers

A `DataView` parameter lends a block of bytes for one call without copying it.

📄 **IDL · Describe the Photo Editor**

```idl
interface PhotoEditor +cpp {
    static create(): PhotoEditor;
    checksum(photo: DataView): uint32;
}
```

🟦 **C++ · Implement the Photo Editor**

```cpp
class CppPhotoEditor final : public shop::PhotoEditor {
   public:
    uint32_t checksum(std::span<const std::uint8_t> photo) override {
        uint32_t sum = 0;

        for (const auto byte : photo) {
            sum += byte;
        }

        return sum;
    }
};
```

⚙️ **C · Check a Photo**

```c
static uint32_t check_photo(polyglue_token editor, const uint8_t* bytes, size_t size) {
    uint32_t sum = 0;
    shop_photo_editor_checksum(editor, (polyglue_bytes_view){bytes, size}, &sum, NULL);
    return sum;
}
```

🍎 **Swift · Check a Photo**

```swift
let sum = try PhotoEditor.create().checksum(photo: Data([1, 2, 3]))
```

🅾️ **Objective-C · Check a Photo**

```objc
NSData *photoData = [NSData dataWithBytes:(const uint8_t[]){1, 2, 3} length:3];
uint32_t sum = 0;
[[ShopPhotoEditor createWithError:&error] checksum:photoData result:&sum error:&error];
```

🤖 **Kotlin · Check a Photo**

```kotlin
val sum = PhotoEditor.create().checksum(PolyGlueData.copyOf(byteArrayOf(1, 2, 3)))
```

☕ **Java · Check a Photo**

```java
long sum = PhotoEditor.create().checksum(PolyGlueData.copyOf(new byte[] {1, 2, 3}));
```

🎯 **Dart · Check a Photo**

```dart
final sum = PhotoEditor.create().checksum(PolyGlueData.copyOf(Uint8List.fromList([1, 2, 3])));
```

🟨 **TypeScript · Check a Photo**

```ts
const sum = PhotoEditor.create().checksum(PolyGlueData.copyOf(new Uint8Array([1, 2, 3])));
```

🐍 **Python · Check a Photo**

```python
from polyglue_support.data import PolyGlueData
from shop.api import PhotoEditor

total = PhotoEditor.create().checksum(PolyGlueData.copy(bytes([1, 2, 3])))
```

🟪 **C# · Check a Photo**

```csharp
var total = PhotoEditor.Create().Checksum(PolyGlueData.Copy([1, 2, 3]));
```

## 🪶 Weak References

A `WeakRef<T>` names an implementation without keeping it alive. Use it when one object must find another without owning it, such as a checkout that remembers the last cart. Locking it returns the implementation while some owner still holds it, and nothing after the last owner has gone. A weak reference crosses as a parameter, a result, a record field and an optional value of a synchronous operation, in both directions.

📄 **IDL · Remember the Last Cart**

```idl
/// Remembers the last cart without keeping it alive.
interface Checkout +cpp {
    static create(): Checkout;
    remember(cart: WeakRef<Cart>): void;
    recall(): WeakRef<Cart>;
}
```

🟦 **C++ · Implement the Checkout**

```cpp
class CppCheckout final : public shop::Checkout {
   public:
    void remember(polyglue::WeakRef<shop::Cart> cart) override {
        storedCart = std::move(cart);
    }

    polyglue::WeakRef<shop::Cart> recall() override {
        return storedCart;
    }

   private:
    polyglue::WeakRef<shop::Cart> storedCart;
};
```

🟦 **C++ · Count the Remembered Cart**

```cpp
if (auto cart = checkout->recall().lock()) {
    const auto items = cart->count();
}
```

⚙️ **C · Remember a Cart and Lock It Later**

```c
polyglue_token weak = POLYGLUE_TOKEN_INIT;
polyglue_token remembered = POLYGLUE_TOKEN_INIT;
polyglue_token owner = POLYGLUE_TOKEN_INIT;
uint32_t present = 0;

polyglue_provider_weaken(cart, &weak, NULL);
shop_checkout_remember(checkout, weak, &details);
shop_checkout_recall(checkout, &remembered, &details);
polyglue_weak_upgrade(remembered, &owner, &present, NULL);
```

🍎 **Swift · Remember a Cart**

```swift
let checkout = try Checkout.create()
try checkout.remember(cart: try PolyGlueWeakRef(cart))
let items = try checkout.recall().lock()?.count()
```

🅾️ **Objective-C · Remember a Cart**

```objc
ShopCheckout *checkout = [ShopCheckout createWithError:&error];
PolyGlueObjcWeakRef<ShopCart *> *weak = [[PolyGlueObjcWeakRef alloc] initWeakening:cart error:&error];
[checkout remember:weak error:&error];
ShopCart *remembered = [[checkout recallWithError:&error] lockWithError:&error];
```

🤖 **Kotlin · Remember a Cart**

```kotlin
val checkout = Checkout.create()
checkout.remember(cart.toWeakRef())
val items = checkout.recall().lock()?.count()
```

☕ **Java · Remember a Cart**

```java
Checkout checkout = Checkout.create();
checkout.remember(Cart.weaken(cart));
Cart remembered = checkout.recall().lock();
```

🎯 **Dart · Remember a Cart**

```dart
final checkout = Checkout.create();
checkout.remember(Cart.weaken(cart));
final items = checkout.recall().lock()?.count();
```

🟨 **TypeScript · Remember a Cart**

```ts
const checkout = Checkout.create();
checkout.remember(Cart.weaken(cart));
const items = checkout.recall().lock()?.count();
```

🐍 **Python · Remember a Cart**

```python
checkout = Checkout.create()
checkout.remember(Cart.weaken(cart))
remembered = checkout.recall().lock()
```

🟪 **C# · Remember a Cart**

```csharp
var checkout = Checkout.Create();
checkout.Remember(Cart.Weaken(cart));
var items = checkout.Recall().Lock()?.Count();
```

Only a reference that another language implements can be weakened, such as the cart C++ created. Weakening an object of the calling language fails with an invalid argument, because it has no native owner. The object a lock returns is a strong reference, so the cart stays alive until it is released. The weak reference has its own release, `release()` in most languages and `Dispose()` in C#, which frees the weak ticket at once and never affects the cart. Garbage-collected languages also release it when the collector frees it.

Dart locks a `WeakRef` to any interface. A weak reference to a Dart implementation locks to the same Dart object on Dart Native. Every language passes weak references directly and inside records, optional values, lists, map values and results, also when a record field holds the list, map or result, in synchronous and async operations and in streams.

## 🔤 Custom Names

Each language can give an operation its own name. Put each annotation on its own line above the declaration.

📄 **IDL · Name the Aisle Label in Each Language**

```idl
/// An aisle implemented in C++.
interface Aisle +cpp {
    static create(): Aisle;

    /// Returns the label at an index.
    @c.name("label_at")
    @swift.name("label(at:)")
    @kotlin.name("labelAt")
    @java.name("labelAt")
    @objc.selector("labelAtIndex:error:")
    @dart.name("labelAt")
    @javascript.name("labelAt")
    @typescript.name("labelAt")
    @python.name("label_at")
    @csharp.name("LabelAt")
    label(index: int32): string;
}
```

🟦 **C++ · Implement the Aisle**

```cpp
class CppAisle final : public shop::Aisle {
   public:
    std::string label(int32_t index) override { return "Aisle " + std::to_string(index); }
};
```

⚙️ **C · Read a Label**

```c
static polyglue_status POLYGLUE_CALL print_label(void *cookie, polyglue_bytes_view view) {
    (void)cookie;
    printf("%.*s\n", (int)view.size, (const char *)view.data);
    return POLYGLUE_OK;
}

polyglue_token aisle = POLYGLUE_TOKEN_INIT;
polyglue_token label = POLYGLUE_TOKEN_INIT;
shop_aisle_create(&aisle, NULL);

if (shop_aisle_label_at(aisle, 3, &label, NULL) == POLYGLUE_OK) {
    polyglue_value_read(label, POLYGLUE_VALUE_UTF8, print_label, NULL, NULL);
}

polyglue_value_clear(&label);
polyglue_provider_release(aisle, NULL);
```

🍎 **Swift · Read a Label**

```swift
let label = try Aisle.create().label(at: 0)
```

🅾️ **Objective-C · Read a Label**

```objc
NSString *label = [[ShopAisle createWithError:&error] labelAtIndex:0 error:&error];
```

🤖 **Kotlin · Read a Label**

```kotlin
val label = Aisle.create().labelAt(0)
```

☕ **Java · Read a Label**

```java
String label = Aisle.create().labelAt(0);
```

🎯 **Dart · Read a Label**

```dart
final label = Aisle.create().labelAt(0);
```

🟨 **TypeScript · Read a Label**

```ts
const label = Aisle.create().labelAt(0);
```

🐍 **Python · Read a Label**

```python
label = Aisle.create().label_at(0)
```

🟪 **C# · Read a Label**

```csharp
var label = Aisle.Create().LabelAt(0);
```

`@csharp.name` also renames C# records, fields, enums, enum members, variant cases, interfaces and parameters. C and C++ keep the IDL name, and `@c.name` and `@cpp.name` rename them.

## 🔁 Overloads

Two operations can share a name when their parameter types differ. C++, Swift, Kotlin, Java and C# keep both under the same name. C adds the parameter types to each name. Objective-C, Dart, JavaScript and Python have no overloads, so each overload needs its own name there, and generation fails when one is missing.

📄 **IDL · Find a Product by Id or by Name**

```idl
/// A store shelf implemented in C++.
interface Shelf +cpp {
    static create(): Shelf;

    /// Finds the name of a product by its id.
    @objc.name("findById")
    @dart.name("findById")
    @javascript.name("findById")
    @python.name("find_by_id")
    find(id: int32): string;

    /// Finds the price of a product by its name.
    @objc.name("findByName")
    @dart.name("findByName")
    @javascript.name("findByName")
    @python.name("find_by_name")
    find(name: string): int32;
}
```

🟦 **C++ · Implement Both Finds**

```cpp
class CppShelf final : public shop::Shelf {
   public:
    std::string find(int32_t id) override { return id == 7 ? "Rice" : "Unknown"; }

    int32_t find(std::string name) override { return name == "Rice" ? 499 : 0; }
};
```

⚙️ **C · Find by Id and by Name**

```c
const polyglue_bytes_view rice = {(const uint8_t *)"Rice", 4};
polyglue_token shelf = POLYGLUE_TOKEN_INIT;
polyglue_token name = POLYGLUE_TOKEN_INIT;
int32_t price = 0;
shop_shelf_create(&shelf, NULL);

if (shop_shelf_find_int32(shelf, 7, &name, NULL) == POLYGLUE_OK) {
    polyglue_value_read(name, POLYGLUE_VALUE_UTF8, print_label, NULL, NULL);
}

shop_shelf_find_string(shelf, rice, &price, NULL);
polyglue_value_clear(&name);
polyglue_provider_release(shelf, NULL);
```

The `print_label` reader is the one from [Custom Names](#-custom-names). A C implementation fills the table members `findInt32` and `findString`, and an overload without parameters ends in `_void`.

🟦 **C++ · Find by Id and by Name**

```cpp
auto shelf = shop::Shelf::create();
std::string name = shelf->find(7);
int32_t price = shelf->find(std::string("Rice"));
```

🍎 **Swift · Find by Id and by Name**

```swift
let shelf = try Shelf.create()
let name = try shelf.find(id: 7)
let price = try shelf.find(name: "Rice")
```

🅾️ **Objective-C · Find by Id and by Name**

```objc
ShopShelf *shelf = [ShopShelf createWithError:&error];
NSString *name = [shelf findById:7 error:&error];
int32_t price = 0;
[shelf findByName:@"Rice" result:&price error:&error];
```

🤖 **Kotlin · Find by Id and by Name**

```kotlin
val shelf = Shelf.create()
val name = shelf.find(7)
val price = shelf.find("Rice")
```

☕ **Java · Find by Id and by Name**

```java
Shelf shelf = Shelf.create();
String name = shelf.find(7);
int price = shelf.find("Rice");
```

🎯 **Dart · Find by Id and by Name**

```dart
final shelf = Shelf.create();
final name = shelf.findById(7);
final price = shelf.findByName('Rice');
```

🟨 **TypeScript · Find by Id and by Name**

```ts
const shelf = Shelf.create();
const name: string = shelf.findById(7);
const price: number = shelf.findByName("Rice");
```

🐍 **Python · Find by Id and by Name**

```python
shelf = Shelf.create()
name = shelf.find_by_id(7)
price = shelf.find_by_name("Rice")
```

🟪 **C# · Find by Id and by Name**

```csharp
var shelf = Shelf.Create();
var name = shelf.Find(7);
var price = shelf.Find("Rice");
```

Kotlin, Java and C# fail generation when two overloads would get the same parameter types in that language, such as `list<int32>` and `list<string>` on the JVM, or `string` and `optional<string>` in C#. A derived interface can overload an operation it inherits. The inherited operation keeps its name, and only the new one needs a name in the languages without overloads.

## 📝 Documentation and Deprecation

`///` comments become each language's documentation: Doxygen, DocC, KDoc, Javadoc, dartdoc, JSDoc, Python comments and C# XML comments. `@deprecated` marks a declaration in every language.

📄 **IDL · Deprecate an Old Product Record**

```idl
/// An old product kept for orders saved by earlier versions.
@deprecated("Use Product")
record LegacyProduct {
    title: string;
}
```

Each language marks the generated declaration with its own deprecation. Code that still uses it gets the language's usual deprecation warning, and the generated code itself never triggers one.

⚙️ **C · See the Deprecated Record**

```c
/// An old product kept for orders saved by earlier versions.
/// @deprecated Use Product
typedef struct shop_legacy_product {
    polyglue_bytes_view title;
} shop_legacy_product;
```

🟦 **C++ · See the Deprecated Record**

```cpp
/// An old product kept for orders saved by earlier versions.
struct [[deprecated("Use Product")]] LegacyProduct {
    ::std::string title;
};
```

🍎 **Swift · See the Deprecated Record**

```swift
/// An old product kept for orders saved by earlier versions.
@available(*, deprecated, message: "Use Product")
public struct LegacyProduct: Swift.Sendable {
    public let title: Swift.String
}
```

🅾️ **Objective-C · See the Deprecated Record**

```objc
/// An old product kept for orders saved by earlier versions.
/// @deprecated Use Product
NS_SWIFT_NAME(LegacyProduct)
@interface ShopLegacyProduct : NSObject
```

🤖 **Kotlin · See the Deprecated Record**

```kotlin
/**
 * An old product kept for orders saved by earlier versions.
 */
@Deprecated("Use Product")
public data class LegacyProduct(
    val `title`: kotlin.String,
)
```

☕ **Java · See the Deprecated Record**

```java
/**
 * An old product kept for orders saved by earlier versions.
 * @deprecated Use Product
 */
@java.lang.Deprecated
public final class LegacyProduct {
```

🎯 **Dart · See the Deprecated Record**

```dart
/// An old product kept for orders saved by earlier versions.
@Deprecated('Use Product')
final class LegacyProduct {
```

🟨 **TypeScript · See the Deprecated Record**

```ts
/**
 * An old product kept for orders saved by earlier versions.
 * @deprecated Use Product
 */
export class LegacyProduct {
    constructor(title: string);
```

🐍 **Python · See the Deprecated Record**

```python
# An old product kept for orders saved by earlier versions.
@polyglue_deprecation.deprecated("Use Product")
@dataclasses.dataclass(frozen=True, slots=True)
class LegacyProduct:
    title: str
```

Python records the message in `__deprecated__`, as PEP 702 does, and creating a `LegacyProduct` raises a `DeprecationWarning`.

🟪 **C# · See the Deprecated Record**

```csharp
/// <summary>
/// An old product kept for orders saved by earlier versions.
/// </summary>
[global::System.Obsolete("Use Product")]
public sealed record LegacyProduct
```

## 📦 Files, Modules and Imports

A module's `module.yaml` lists its IDL files. Another module imports its types by name and declares the module it depends on.

📄 **IDL · Import the Product in a Reviews Module**

```idl
import shop.Product;

/// Stars that shoppers give to products.
interface ProductReviews +cpp {
    static create(): ProductReviews;
    rate(product: Product): int32;
}
```

📄 **YAML · Declare the Reviews Module**

```yaml
module:
  name: reviews
sources: [reviews.idl]
dependencies:
  shop:
    path: ../shop/module.yaml
targets:
  c: {}
  cpp:
    namespace: reviews
  swift:
    module: Reviews
  objc: {}
  kotlin:
    package: com.example.reviews
    model_source: kotlin
  java:
    package: com.example.reviews.java
  dart:
    package: reviews
  wasm: {}
  python:
    package: reviews
  csharp:
    namespace: Example.Reviews
```

The imported module needs `include_prefix` on `c`, `cpp`, `objc`, `kotlin`, `java`, `dart` and `wasm`, so the importing module can include its headers, and generation fails with `NATIVE_IMPORT` without it. For JavaScript, `targets.wasm.module` in the `shop` module names the specifier `reviews` imports it by, such as `../shop/shop.mjs`. [Configuration](configuration.md) describes the `dependencies` block and these keys.

📄 **YAML · Let Other Modules Import the Shop**

```yaml
targets:
  c: {include_prefix: shop}
  cpp: {include_prefix: shop, namespace: shop}
  objc: {include_prefix: shop}
  kotlin: {include_prefix: shop, package: com.example.shop, model_source: kotlin}
  java: {include_prefix: shop, package: com.example.shop.java}
  dart: {include_prefix: shop, package: shop}
  wasm: {include_prefix: shop, module: ../shop/shop.mjs}
```

Each language refers to the imported types through the other module's own namespace, package or Swift module.

🟦 **C++ · Implement the Reviews**

```cpp
#include "reviews.hpp"

#include <memory>

namespace app {

class CppProductReviews final : public reviews::ProductReviews {
   public:
    int32_t rate(shop::Product product) override {
        return product.priceCents < 1000 ? 5 : 4;
    }
};

}  // namespace app

std::shared_ptr<reviews::ProductReviews> reviews::ProductReviews::create() {
    return std::make_shared<app::CppProductReviews>();
}
```

⚙️ **C · Rate a Product of the Shop**

```c
#include <shop/shop.h>

#include "reviews.h"

static int32_t rate_coffee(void) {
    polyglue_token reviews = POLYGLUE_TOKEN_INIT;
    polyglue_error_details* details = NULL;

    if (reviews_product_reviews_create(&reviews, &details) != POLYGLUE_OK) {
        polyglue_error_details_destroy(details);
        return -1;
    }

    const shop_product coffee = {{(const uint8_t*)"Coffee", 6}, 1299, SHOP_CATEGORY_GROCERY, SHOP_TAGS_ON_SALE, {0, {NULL, 0}}};
    int32_t stars = 0;
    const polyglue_status status = reviews_product_reviews_rate(reviews, coffee, &stars, &details);
    polyglue_error_details_destroy(details);
    polyglue_provider_release(reviews, NULL);
    return status == POLYGLUE_OK ? stars : -1;
}
```

🟦 **C++ · Rate a Product of the Shop**

```cpp
#include <shop/shop.hpp>

#include "reviews.hpp"

auto reviews = reviews::ProductReviews::create();
const auto stars = reviews->rate({"Coffee", 1299, shop::Category::Grocery, shop::Tags::OnSale, std::nullopt});
```

🍎 **Swift · Rate a Product of the Shop**

```swift
import Reviews
import Shop

let reviews = try ProductReviews.create()
let stars = try reviews.rate(product: Product(name: "Coffee", priceCents: 1299, category: .grocery, tags: .onSale))
```

🅾️ **Objective-C · Rate a Product of the Shop**

```objc
#import "reviews-objc.h"

NSError *error = nil;
ReviewsProductReviews *reviews = [ReviewsProductReviews createWithError:&error];
ShopProduct *coffee = [[ShopProduct alloc] initWithName:@"Coffee" priceCents:1299 category:ShopCategoryGrocery tags:ShopTagsOnSale note:nil];
int32_t stars = 0;
[reviews rate:coffee result:&stars error:&error];
```

🤖 **Kotlin · Rate a Product of the Shop**

```kotlin
import com.example.reviews.ProductReviews
import com.example.shop.Category
import com.example.shop.Product
import com.example.shop.Tags

val reviews = ProductReviews.create()
val stars = reviews.rate(Product("Coffee", 1299, Category.GROCERY, Tags.ON_SALE))
```

☕ **Java · Rate a Product of the Shop**

```java
import com.example.reviews.java.ProductReviews;
import com.example.shop.java.Category;
import com.example.shop.java.Product;
import com.example.shop.java.Tags;

ProductReviews reviews = ProductReviews.create();
int stars = reviews.rate(new Product("Coffee", 1299, Category.GROCERY, Tags.ON_SALE, null));
```

🎯 **Dart · Rate a Product of the Shop**

```dart
import 'package:reviews/reviews.dart';
import 'package:shop/shop.dart';

final reviews = ProductReviews.create();
final stars = reviews.rate(Product('Coffee', 1299, Category.grocery, Tags.onSale));
```

🟨 **TypeScript · Rate a Product of the Shop**

```ts
import { PolyGlue, ProductReviews } from "./reviews/reviews.mjs";
import { Category, Product, Tags } from "./shop/shop.mjs";

await PolyGlue.load();
const reviews = ProductReviews.create();
const stars = reviews.rate(new Product("Coffee", 1299, Category.Grocery, Tags.OnSale));
```

🐍 **Python · Rate a Product of the Shop**

```python
from reviews.api import ProductReviews
from shop.api import Category, Product, Tags

reviews = ProductReviews.create()
stars = reviews.rate(Product("Coffee", 1299, Category.GROCERY, Tags.ON_SALE, None))
```

🟪 **C# · Rate a Product of the Shop**

```csharp
using Example.Reviews;
using Example.Shop;

var reviews = ProductReviews.Create();
var stars = reviews.Rate(new Product("Coffee", 1299, Category.Grocery, Tags.OnSale, null));
```

### 🔒 Private Declarations

Mark a declaration `private` when only its own module uses it. Every language gets the same code as for a public declaration, so you call and implement it the same way. Another module cannot import it, and generation fails with `PRIVATE_SYMBOL` when it tries. A public declaration cannot use a private type either, which fails with `PRIVATE_SIGNATURE_TYPE`. A private constant is only used as a field default, so no language gets a constant for it.

📄 **IDL · Keep a Stock Checker Inside the Shop Module**

```idl
private const RESTOCK_LEVEL: int32 = 5;

private record StockLevel {
    count: int32;
    restockAt: int32 = RESTOCK_LEVEL;
}

private interface StockChecker +cpp {
    static create(): StockChecker;
    level(product: Product): StockLevel;
}
```

## 👉 Next Steps

- 🚀 [Getting Started](getting-started.md) walks through a first module.
- 🔌 [Share Services Between Layers](cross-layer-calls.md) covers service slots and implementations created on first use.
- ⚙️ [Configuration](configuration.md) lists every `module.yaml` setting.
- 📚 Language guides: [C](languages/c.md), [C++](languages/cpp.md), [Swift](languages/swift.md), [Objective-C](languages/objective-c.md), [Kotlin](languages/kotlin.md), [Java](languages/java.md), [Dart](languages/dart.md), [JavaScript](languages/javascript.md), [Python](languages/python.md) and [C#](languages/csharp.md).
