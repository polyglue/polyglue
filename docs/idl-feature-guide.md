# 📘 IDL Feature Guide

This page shows the types and keywords of a PolyGlue IDL file and the code you write for them in every supported language. [Annotations](annotations.md) lists every annotation, and [External Types](external-types.md) shows how to keep types your app already has. Every example belongs to one small shop app: products, a cart, an HTTP client and the services around them.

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
| ☕ | Java on Android or a desktop JVM |
| 🎯 | Dart and Flutter |
| 🟨 | JavaScript and TypeScript over WebAssembly |
| 🐍 | CPython |
| 🟪 | C# on .NET |

A 🚫 means the language does not have the feature, and the section says what to use instead. When a construct is not generated for a language yet, `polyglue generate` stops for that language with `NATIVE_UNSUPPORTED` and writes nothing.

## 📋 Which Language Has What

| Feature | C | C++ | Swift | Obj-C | Kotlin | Java | Dart | JS/TS | Python | C# |
| --- | --- | --- | --- | --- | --- | --- | --- | --- | --- | --- |
| [Create and shared](#-create-and-shared) | ✅ | ✅ | ✅ | ✅ | ✅ | ✅ | ✅ | ✅ | ✅ | ✅ |
| [Interfaces you implement](#-interfaces-you-implement) | ✅ | ✅ | ✅ | ✅ | ✅ | ✅ | ✅ | ✅ | ✅ | ✅ |
| [Numbers, text and bytes](#-numbers-text-and-bytes) | ✅ | ✅ | ✅ | ✅ | ✅ | ✅ | ✅ | ✅ | ✅ | ✅ |
| [Records, enums, flags and optionals](#-records-enums-flags-and-optionals) | ✅ | ✅ | ✅ | ✅ | ✅ | ✅ | ✅ | ✅ | ✅ | ✅ |
| [Service slots](#-service-slots) | ✅ | ✅ | ✅ | ✅ | ✅ | ✅ | ✅ | ✅ | ✅ | ✅ |
| [Create a service on first use](#-create-a-service-on-first-use) | 🚫 | 🚫 | ✅ | ✅ | ✅ | ✅ | ✅ | ✅ | ✅ | ✅ |
| [Async calls](#-async-an-http-request) | ✅ | ✅ | ✅ | ✅ | ✅ | ✅ | ✅ | ✅ | ✅ | ✅ |
| [Async implementations](#-implement-an-async-operation) | ✅ | ✅ | ✅ | ✅ | ✅ | ✅ | ✅ | ✅ | ✅ | ✅ |
| [Static async operations](#-static-async-operations) | ✅ | ✅ | ✅ | ✅ | ✅ | ✅ | ✅ | ✅ | ✅ | ✅ |
| [Lists and arrays](#-lists-and-arrays) | ✅ | ✅ | ✅ | ✅ | ✅ | ✅ | ✅ | ✅ | ✅ | ✅ |
| [Sets and maps](#-sets-and-maps) | ✅ | ✅ | ✅ | ✅ | ✅ | ✅ | ✅ | ✅ | ✅ | ✅ |
| [Variants](#-variants) | ✅ | ✅ | ✅ | ✅ | ✅ | ✅ | ✅ | ✅ | ✅ | ✅ |
| [Results](#-results) | ✅ | ✅ | ✅ | ✅ | ✅ | ✅ | ✅ | ✅ | ✅ | ✅ |
| [Date, time and uuid](#-date-time-and-uuid) | ✅ | ✅ | ✅ | ✅ | ✅ | ✅ | ✅ | ✅ | ✅ | ✅ |
| [Constants](#-constants) | ✅ | ✅ | ✅ | ✅ | ✅ | ✅ | ✅ | ✅ | ✅ | ✅ |
| [Constants of an interface](#-constants-of-an-interface) | ✅ | ✅ | ✅ | ✅ | ✅ | ✅ | ✅ | ✅ | ✅ | ✅ |
| [Callbacks](#-callbacks) | ✅ | ✅ | ✅ | ✅ | ✅ | ✅ | ✅ | ✅ | ✅ | ✅ |
| [Async callbacks](#-async-callbacks) | ✅ | ✅ | ✅ | ✅ | ✅ | ✅ | ✅ | ✅ | ✅ | ✅ |
| [Listeners and subscriptions](#-listeners-and-subscriptions) | ✅ | ✅ | ✅ | ✅ | ✅ | ✅ | ✅ | ✅ | ✅ | ✅ |
| [Inheritance](#-inheritance) | ✅ | ✅ | ✅ | ✅ | ✅ | ✅ | ✅ | ✅ | ✅ | ✅ |
| [Generic records](#-generic-records) | ✅ | ✅ | ✅ | ✅ | ✅ | ✅ | ✅ | ✅ | ✅ | ✅ |
| [Cancellation](#-cancellation) | ✅ | ✅ | ✅ | ✅ | ✅ | ✅ | 🚫 | ✅ | ✅ | ✅ |
| [Streams](#-streams) | ✅ | ✅ | ✅ | ✅ | ✅ | ✅ | ✅ | ✅ | ✅ | ✅ |
| [Buffers](#-buffers) | ✅ | ✅ | ✅ | ✅ | ✅ | ✅ | ✅ | ✅ | ✅ | ✅ |
| [Weak references](#-weak-references) | ✅ | ✅ | ✅ | ✅ | ✅ | ✅ | ✅ | ✅ | ✅ | ✅ |
| [Custom names](#-custom-names) | ✅ | ✅ | ✅ | ✅ | ✅ | ✅ | ✅ | ✅ | ✅ | ✅ |
| [Overloads](#-overloads) | ✅ | ✅ | ✅ | ✅ | ✅ | ✅ | ✅ | ✅ | ✅ | ✅ |
| [Documentation and deprecation](#-documentation-and-deprecation) | ✅ | ✅ | ✅ | ✅ | ✅ | ✅ | ✅ | ✅ | ✅ | ✅ |

## 🧱 The Model in One Minute

PolyGlue follows the Djinni model. You describe values and interfaces once, and you say which languages implement each interface.

- 🏷️ **Markers** after an interface name say who implements it: `+cpp`, `+c`, `+swift`, `+objc`, `+kotlin`, `+java`, `+dart`, `+js`, `+python` and `+csharp`. An interface without markers can be implemented in every language.
- 📞 **Call-only.** A language that the markers do not name only calls the interface. It never implements it.
- 🏭 **Static operations** live on interfaces implemented in C or C++. Every language calls them directly, such as `Cart.create("Ana")`. Objective-C calls them only on an interface without the `+objc` marker.
- 🆕 **`create`** returns a new object on every call.
- 🌍 **`shared`** returns the one object the whole app shares. The C++ code makes it thread-safe.
- 🔌 **Service slots** share one object whichever language implements it. See [Service Slots](#-service-slots).
- 📦 **One app binary.** Every module of the app compiles into one native library. A Kotlin or Java app [loads it](languages/kotlin.md#-load-the-library) with `System.loadLibrary`, and a web app calls `await PolyGlue.load()`, once at startup. In Dart, Python and C#, the first call opens it. In the other languages it is part of the app.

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
- 📝 **`polyglue_error_details` says why a call failed.** The status is only a code. Every function that can fail takes a last `polyglue_error_details **` output that, after a failure, holds the failing operation, the phase and a message, such as the text of the exception a Kotlin implementation threw. Pass `NULL` when the status is enough. When you pass an address, release the details with `polyglue_error_details_destroy` after a failure. A call that works leaves the output `NULL`.
- 🎫 **`polyglue_token` holds an object for you.** A cart lives in C++, and C cannot hold a C++ object. PolyGlue gives C a token instead, a small value that stands for the object, and every call takes the token. Each interface has its own name for it, such as `shop_cart_ref`. Start each token empty with `POLYGLUE_TOKEN_INIT`, let a call fill it in, and call `polyglue_provider_release` when you are done, because C has no collector to do it for you.

A result with memory of its own, such as a text or a list, also gives you a token, its `owner`. The result stays valid until you call `polyglue_value_clear(&owner)`.

⚙️ **C · Use a Status, Error Details and a Token**

```c
#include <polyglue/error-details.h>
#include <shop/cart.h>
#include <stdio.h>

static void print_failure(polyglue_status status, polyglue_error_details *details) {
    const polyglue_bytes_view message = polyglue_error_details_message(details);
    printf("%s: %.*s\n", polyglue_status_name(status), (int)message.size, (const char *)message.data);
    polyglue_error_details_destroy(details);
}

static void count_items(void) {
    shop_cart_ref cart = POLYGLUE_TOKEN_INIT;
    polyglue_error_details *details = NULL;
    polyglue_status status = shop_cart_shared(&cart, &details);

    if (status != POLYGLUE_OK) {
        print_failure(status, details);
        return;
    }

    int32_t count = 0;
    status = shop_cart_count(cart, &count, &details);

    if (status == POLYGLUE_OK) {
        printf("%d items\n", (int)count);
    } else {
        print_failure(status, details);
    }

    polyglue_provider_release(cart, NULL);
}
```

A failed call leaves the token empty, so the code releases the cart only after the call that filled it succeeded.

## 🏭 Create and Shared

`Cart` is implemented in C++. C++ defines both static operations: `create` builds a new cart, and `shared` returns the same cart every time.

🟦 **C++ · Implement the Cart**

```cpp
#include <memory>
#include <mutex>
#include <shop/CartListener.hpp>
#include <shop/Cart.hpp>
#include <shop/Product.hpp>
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

Compile this file into the app binary together with the generated code, as [Build the Generated Code](build-integration.md) shows. Every other language then calls `create` and `shared` directly.

An interface implemented in C has static operations too. For a `+c` interface, your C code defines one function for each of them, such as `shop_cart_create_implementation`, as [Static Operations Implemented in C](languages/c.md#-static-operations-implemented-in-c) shows.

⚙️ **C · Create a Cart and Add a Product**

```c
#include <shop/cart.h>
#include <shop/category.h>
#include <shop/product.h>
#include <shop/tags.h>

static int add_coffee(void) {
    shop_cart_ref cart = POLYGLUE_TOKEN_INIT;

    if (shop_cart_create(polyglue_text("Ana"), &cart, NULL) != POLYGLUE_OK) {
        return -1;
    }

    const shop_product coffee = {polyglue_text("Coffee"), 1299, SHOP_CATEGORY_GROCERY, SHOP_TAGS_ON_SALE, NULL};
    int32_t count = 0;
    const polyglue_status status = shop_cart_add(cart, coffee, &count, NULL);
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
import { PolyGlue } from "./shop/generated/support/wasm/polyglue.mjs";
import { Cart, Category, Product, Tags } from "./shop/generated/js/shop.mjs";

await PolyGlue.load();
const cart = Cart.create("Ana");
const count = cart.add(new Product("Coffee", 1299, Category.Grocery, Tags.OnSale));

const sharedCart = Cart.shared();
```

🐍 **Python · Create and Share a Cart**

```python
from shop.cart import Cart
from shop.category import Category
from shop.product import Product
from shop.tags import Tags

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

Most apps never call anything. Call `release()`, which is `PolyGlue.release(cart)` in Kotlin, Java and TypeScript, only when an object holds something heavy, such as a camera, a file or a network connection, and you want it freed now instead of whenever the collector runs. After `release()`, a call through that object fails with a stale handle error, which C# reports as `ObjectDisposedException`, and a second `release()` does nothing. The `shared` object lives as long as the app.

🤖 **Kotlin · Release a Cart Now**

```kotlin
val cart = Cart.create("Ana")
cart.add(Product("Coffee", 1299, Category.GROCERY, Tags.ON_SALE))
PolyGlue.release(cart)
```

☕ **Java · Release a Cart Now**

```java
Cart cart = Cart.create("Ana");
cart.add(new Product("Coffee", 1299, Category.GROCERY, Tags.ON_SALE, null));
PolyGlue.release(cart);
```

🎯 **Dart · Release a Cart Now**

```dart
final cart = Cart.create('Ana');
cart.add(Product('Coffee', 1299, Category.grocery, Tags.onSale));
PolyGlue.release(cart);
```

🟨 **TypeScript · Release a Cart Now**

```ts
const cart = Cart.create("Ana");
cart.add(new Product("Coffee", 1299, Category.Grocery, Tags.OnSale));
PolyGlue.release(cart);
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

Kotlin, Java, Dart and JavaScript have no block form for PolyGlue objects. Release the object in a `finally` block when an error may happen before that.

## 🎧 Interfaces You Implement

`CartListener` is marked for every language, so each language can implement it. C++ calls it back every time `add` runs.

⚙️ **C · Implement and Attach a Listener**

```c
#include <stdio.h>

static polyglue_status on_added(void *cookie, shop_product product, polyglue_error_details **details) {
    printf("Added %.*s\n", (int)product.name.size, (const char *)product.name.data);
    return POLYGLUE_OK;
}

static const shop_cart_listener_table listener_table = {on_added};

static void watch_cart(shop_cart_ref cart) {
    shop_cart_listener_ref listener = POLYGLUE_TOKEN_INIT;
    shop_cart_listener_implement(&listener_table, NULL, NULL, NULL, &listener, NULL);
    shop_cart_watch(cart, listener, NULL);
    polyglue_provider_release(listener, NULL);
}
```

The third argument of `_implement` is a function that runs once, when nobody holds the listener any more. This listener owns no memory, so it is `NULL`. The [C guide](languages/c.md#-implement-and-call-an-interface) explains every argument.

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
from shop.cart_listener import CartListener
from shop.product import Product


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

## 🔤 Numbers, Text and Bytes

These are the plain types. An integer names its size, and one that starts with `u` has no negative values.

| IDL | ⚙️ C | 🟦 C++ | 🍎 Swift | 🅾️ Objective-C | 🤖 Kotlin | ☕ Java | 🎯 Dart | 🟨 JS/TS | 🐍 Python | 🟪 C# |
| --- | --- | --- | --- | --- | --- | --- | --- | --- | --- | --- |
| `bool` | `uint8_t` | `bool` | `Bool` | `BOOL` | `Boolean` | `boolean` | `bool` | `boolean` | `bool` | `bool` |
| `int8` | `int8_t` | `int8_t` | `Int8` | `int8_t` | `Byte` | `byte` | `int` | `number` | `int` | `sbyte` |
| `int16` | `int16_t` | `int16_t` | `Int16` | `int16_t` | `Short` | `short` | `int` | `number` | `int` | `short` |
| `int32` | `int32_t` | `int32_t` | `Int32` | `int32_t` | `Int` | `int` | `int` | `number` | `int` | `int` |
| `int64` | `int64_t` | `int64_t` | `Int64` | `int64_t` | `Long` | `long` | `BigInt` | `bigint` | `int` | `long` |
| `uint8` | `uint8_t` | `uint8_t` | `UInt8` | `uint8_t` | `UByte` | `short` | `int` | `number` | `int` | `byte` |
| `uint16` | `uint16_t` | `uint16_t` | `UInt16` | `uint16_t` | `UShort` | `int` | `int` | `number` | `int` | `ushort` |
| `uint32` | `uint32_t` | `uint32_t` | `UInt32` | `uint32_t` | `UInt` | `long` | `int` | `number` | `int` | `uint` |
| `uint64` | `uint64_t` | `uint64_t` | `UInt64` | `uint64_t` | `ULong` | `BigInteger` | `BigInt` | `bigint` | `int` | `ulong` |
| `float32` | `float` | `float` | `Float` | `float` | `Float` | `float` | `double` | `number` | `float` | `float` |
| `float64` | `double` | `double` | `Double` | `double` | `Double` | `double` | `double` | `number` | `float` | `double` |
| `string` | `polyglue_bytes_view` | `std::string` | `String` | `NSString *` | `String` | `String` | `String` | `string` | `str` | `string` |
| `bytes` | `polyglue_bytes_view` | `std::vector<std::uint8_t>` | `Data` | `NSData *` | `ByteArray` | `byte[]` | `Uint8List` | `Uint8Array` | `bytes` | `byte[]` |

A C call that returns `string` or `bytes` gives you a `polyglue_bytes_view`, which you read until you free its owner with `polyglue_value_clear`.

## 📦 Records, Enums, Flags and Optionals

A `record` is a plain value that every language copies. An `enum` is a closed set of named numbers, `flags` combine bits, and `optional<T>` may be absent.

| IDL | ⚙️ C | 🟦 C++ | 🍎 Swift | 🅾️ Objective-C | 🤖 Kotlin | ☕ Java | 🎯 Dart | 🟨 JS/TS | 🐍 Python | 🟪 C# |
| --- | --- | --- | --- | --- | --- | --- | --- | --- | --- | --- |
| `record Product` | `shop_product` | `shop::Product` | `struct Product` | `ShopProduct` | `data class Product` | `record Product` | `final class Product` | `class Product` | frozen `@dataclass Product` | `sealed record Product` |
| `enum Category` | `shop_category` | `enum class Category` | `enum Category` (`.grocery`) | `ShopCategory` | `enum class Category` | `enum Category` | `enum Category` | `Category.Grocery` | `Category.GROCERY` | `enum Category` |
| `flags Tags` | `shop_tags` | `Tags::OnSale \| Tags::Fragile` | `[.onSale, .fragile]` | `ShopTagsOnSale \| …` | `Tags.ON_SALE or Tags.FRAGILE` | `Tags.ON_SALE.or(Tags.FRAGILE)` | `Tags.onSale \| Tags.fragile` | `Tags.OnSale \| Tags.Fragile` | `Tags.ON_SALE \| Tags.FRAGILE` | `Tags.OnSale \| Tags.Fragile` |
| `optional<string>` | `const polyglue_bytes_view *` or `NULL` | `std::optional<std::string>` | `String?` | `NSString * _Nullable` | `String?` | `String` or `null` | `String?` | `string \| null` | `str \| None` | `string?` |

⚙️ **C · Make a Product**

```c
const polyglue_bytes_view note = polyglue_text("glass");
const shop_product lamp = {polyglue_text("Lamp"), 4500, SHOP_CATEGORY_ELECTRONICS, SHOP_TAGS_ON_SALE | SHOP_TAGS_FRAGILE, &note};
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
const lamp = new Product("Lamp", 4500, Category.Electronics, Tags.OnSale | Tags.Fragile, { note: "glass" });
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

A field can declare a default value. Every language except C lets you leave such a field out and compares two records by their content.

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
const shop_delivery_options home = {polyglue_text("Main Street 1"), 0, 0, NULL};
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
ShopDeliveryOptions *home = [[ShopDeliveryOptions alloc] initWithAddress:@"Main Street 1"];
ShopDeliveryOptions *gift = [[ShopDeliveryOptions alloc] initWithAddress:@"Main Street 1" giftWrap:YES tipCents:500 note:nil];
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

Java and Objective-C have no default arguments, so a record with defaults gets a second constructor or initializer that takes only the fields without a default. C# uses default arguments when the fields with a constant default come last, and gets that second constructor otherwise. A Python record with defaults takes its fields by keyword. C++, Swift, Objective-C, TypeScript and C# compare with the PolyGlue rule, where all NaN values are equal and `+0` differs from `-0`, and the other languages use their own record equality. In C++, Swift and TypeScript, a record that holds an interface, a callback, a `DataRef` or a weak reference gets no generated equality, and in C# it keeps the equality of the compiler, which compares that object by identity.

### 📆 Defaults of Dates, Times and Bytes

A date, time, timestamp, duration or `bytes` field can have a default too. Dates and times are written as text in the ISO 8601 format, and bytes as a list of numbers.

| Type | How to write it | Limits |
| --- | --- | --- |
| `date` | `"2026-12-24"` | A real calendar day from year 1 to 9999 |
| `time` | `"09:30"`, `"09:30:15"` or `"09:30:15.25"` | From 00:00 to 23:59:59.999999, with at most six decimals |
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
const shop_campaign campaign = {polyglue_text("SPRING"), INT64_C(20811), INT64_C(1798104600000000), INT64_C(5400000000000), {badge, 3}};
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
let longer = Campaign(code: "SPRING", lasts: 7200)
```

🅾️ **Objective-C · Create a Campaign and Change One Default**

```objc
ShopCampaign *campaign = [[ShopCampaign alloc] initWithCode:@"SPRING"];
ShopCampaign *longer = [[ShopCampaign alloc] initWithCode:@"SPRING" startsOn:campaign.startsOn opensAt:campaign.opensAt lasts:2 * 60 * 60 badge:campaign.badge];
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
final longer = Campaign('SPRING', lasts: const Duration(hours: 2));
```

In Dart, an `optional` date, timestamp or bytes field with a default takes a `FieldValue`, so `FieldValue(null)` can say that the value is absent.

🟨 **TypeScript · Create a Campaign and Change One Default**

```ts
const campaign = new Campaign("SPRING");
const longer = new Campaign("SPRING", { lasts: 7_200_000 });
```

🐍 **Python · Create a Campaign and Change One Default**

```python
import datetime

from shop.campaign import Campaign

campaign = Campaign(code="SPRING")
longer = Campaign(code="SPRING", lasts=datetime.timedelta(hours=2))
```

🟪 **C# · Create a Campaign With the Defaults**

```csharp
var campaign = new Campaign("SPRING");
var length = campaign.Lasts;
```

## 🔌 Service Slots

Each interface with instance operations has one app-wide service slot. One language puts an object in it with `set`, and every language gets the same object with `get`. Use a slot when the object comes from a language other than C++, or when tests need to swap it. [Call Code Across Languages](cross-layer-calls.md) covers slots in depth.

Only a language that may implement an interface can set its slot. `Cart` is marked `+cpp`, so only C++ sets the cart. `CartListener` is marked for every language, so every language can set the listener, and C++ calls whichever listener is in the slot.

### 📥 Set a Service

C binds the listener table from [Interfaces You Implement](#-interfaces-you-implement) and puts the result in the slot.

⚙️ **C · Set the Listener**

```c
#include <polyglue/service.h>

shop_cart_listener_ref listener = POLYGLUE_TOKEN_INIT;
shop_cart_listener_implement(&listener_table, NULL, NULL, NULL, &listener, NULL);
polyglue_service_set(polyglue_service("shop.CartListener"), listener, NULL);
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
[PolyGlueServiceRegistry set:@protocol(ShopCartListener) object:[[ObjcCartListener alloc] init] error:&error];
```

🤖 **Kotlin · Set the Listener**

```kotlin
import com.example.shop.CartListener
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
ServiceRegistry.set(cartListenerService, DartCartListener());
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
shop_cart_ref cart = POLYGLUE_TOKEN_INIT;
int32_t count = 0;
polyglue_service_get(polyglue_service("shop.Cart"), &cart, NULL);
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
ShopCart *cart = [PolyGlueServiceRegistry get:[ShopCart class] error:&error];
```

🤖 **Kotlin · Get the Cart**

```kotlin
import com.example.shop.Cart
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
final cart = ServiceRegistry.get(cartService);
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
polyglue_service_contains(polyglue_service("shop.CartListener"), &present, NULL);
polyglue_service_clear(polyglue_service("shop.CartListener"), NULL);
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
BOOL present = [PolyGlueServiceRegistry contains:@protocol(ShopCartListener) error:&error];
[PolyGlueServiceRegistry clear:@protocol(ShopCartListener) error:&error];
```

🤖 **Kotlin · Check and Clear the Listener**

```kotlin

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
final present = ServiceRegistry.contains(cartListenerService);
ServiceRegistry.clear(cartListenerService);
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
- 👀 **Looking does not create.** `get` and `contains` never create the class. Only a call through the slot does.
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

Nothing in Kotlin has to run first, so C++ can show a notification right at startup. When the class is also a `CoroutineScope`, its async operations run there, and otherwise they run on `Dispatchers.Default`.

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

JavaScript also needs to know which file exports the class, so name it in the module YAML. A relative path starts from the generated script, so this one names a file in the folder of the module YAML.

📄 **YAML · Name the JavaScript Module**

```yaml
targets:
  wasm:
    implementations: ../../notifier.mjs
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
from shop.notifier import Notifier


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
    shop_notifier_ref notifier = POLYGLUE_TOKEN_INIT;

    if (polyglue_service_get(polyglue_service("shop.Notifier"), &notifier, NULL) != POLYGLUE_OK) {
        return;
    }

    shop_notifier_show(notifier, polyglue_text("Order shipped"), polyglue_text("Your coffee is on its way."), NULL);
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

The notifier is a class in Objective-C when only another language implements it. With the `+objc` marker it is a protocol, so pass `@protocol(ShopNotifier)`.

🅾️ **Objective-C · Show a Notification**

```objc
[[PolyGlueServiceRegistry get:[ShopNotifier class] error:&error] show:@"Order shipped" message:@"Your coffee is on its way." error:&error];
```

🤖 **Kotlin · Show a Notification**

```kotlin
import com.example.shop.Notifier
import polyglue.support.kotlin.ServiceRegistry

ServiceRegistry.get(Notifier::class).show("Order shipped", "Your coffee is on its way.")
```

☕ **Java · Show a Notification**

```java
ServiceRegistry.get(Notifier.class).show("Order shipped", "Your coffee is on its way.");
```

🎯 **Dart · Show a Notification**

```dart
ServiceRegistry.get(notifierService).show('Order shipped', 'Your coffee is on its way.');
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

Mark an operation `async` and every language gets its own async form: an operation that you watch in C, a C++ `Future`, Swift `async`, an Objective-C completion block, a Kotlin `suspend` function, a Java `CompletableFuture`, a Dart `Future`, a JavaScript `Promise`, a Python coroutine and a C# `Task`.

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
#include <memory>
#include <shop/HttpClient.hpp>
#include <shop/HttpResponse.hpp>
#include <string>

namespace app {

class CppHttpClient final : public shop::HttpClient {
   public:
    void fetch(std::string url, polyglue::Completion<shop::HttpResponse> completion) override {
        // Hand the request to your HTTP stack and complete when the response arrives, from any thread.
        completion.complete(shop::HttpResponse{200, "Hello from " + url});
    }
};

}  // namespace app

std::shared_ptr<shop::HttpClient> shop::HttpClient::create() {
    return std::make_shared<app::CppHttpClient>();
}

std::shared_ptr<shop::HttpClient> shop::HttpClient::shared() {
    static const auto instance = std::make_shared<app::CppHttpClient>();
    return instance;
}
```

`shared()` keeps one client in a function-local static, which C++ creates once and safely from any thread. Every language reaches the same client.

> 🧵 Async is not a thread. PolyGlue never starts a thread per call. Your implementation completes the call when its own I/O finishes, and it may complete on any thread.

⚙️ **C · Fetch a Page**

```c
static void on_fetched(void *data) {
    const polyglue_token operation = *(const polyglue_token *)data;
    shop_http_response response;
    polyglue_token owner = POLYGLUE_TOKEN_INIT;

    if (polyglue_async_take(operation, &response, sizeof(response), &owner, NULL) == POLYGLUE_OK) {
        printf("%d\n", response.status);
        polyglue_value_clear(&owner);
    }

    polyglue_async_operation_release(operation, NULL);
}

static void fetch_page(void) {
    shop_http_client_ref client = POLYGLUE_TOKEN_INIT;
    polyglue_token *request = calloc(1, sizeof(*request));
    polyglue_notification wake = {request, on_fetched, free};
    shop_http_client_shared(&client, NULL);
    shop_http_client_fetch(client, polyglue_text("https://example.com"), request, NULL);
    polyglue_async_watch(*request, &wake, NULL);
    polyglue_provider_release(client, NULL);
}
```

🟦 **C++ · Fetch a Page**

```cpp
auto client = shop::HttpClient::shared();
const auto response = client->fetch("https://example.com").get();
```

In a C++ coroutine, `co_await client->fetch(url)` waits without blocking the thread. [Tasks](languages/cpp.md#-tasks) shows how to write one.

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

### 🏭 Static Async Operations

A `static` operation can be `async` too. Use it for a task that needs no object, such as one request.

📄 **IDL · Describe a Price Lookup**

```idl
/// Asks the shop's web service for a price in cents, implemented in C++.
interface PriceLookup +cpp {
    static async today(sku: string): int32;
}
```

🟦 **C++ · Implement the Price Lookup**

```cpp
void shop::PriceLookup::today(std::string sku, polyglue::Completion<int32_t> completion) {
    // Ask your web service here and complete when the answer arrives, from any thread.
    completion.complete(sku == "COF-1" ? 1299 : 0);
}
```

⚙️ **C · Look Up a Price**

```c
static void on_price(void *data) {
    const polyglue_token operation = *(const polyglue_token *)data;
    int32_t price = 0;

    if (polyglue_async_take(operation, &price, sizeof(price), NULL, NULL) == POLYGLUE_OK) {
        printf("%d cents\n", (int)price);
    }

    polyglue_async_operation_release(operation, NULL);
}

static void look_up_price(void) {
    polyglue_token *lookup = calloc(1, sizeof(*lookup));
    polyglue_notification wake = {lookup, on_price, free};
    shop_price_lookup_today(polyglue_text("COF-1"), lookup, NULL);
    polyglue_async_watch(*lookup, &wake, NULL);
}
```

🟦 **C++ · Look Up a Price**

```cpp
const auto price = shop::PriceLookup::today("COF-1").get();
```

🍎 **Swift · Look Up a Price**

```swift
let price = try await PriceLookup.today(sku: "COF-1")
```

🅾️ **Objective-C · Look Up a Price**

```objc
[ShopPriceLookup today:@"COF-1" completion:^(int32_t price, NSError *failure) {
    NSLog(@"%d cents", price);
}];
```

🤖 **Kotlin · Look Up a Price**

```kotlin
val price = PriceLookup.today("COF-1")
```

☕ **Java · Look Up a Price**

```java
PriceLookup.today("COF-1").thenAccept(price -> System.out.println(price + " cents"));
```

🎯 **Dart · Look Up a Price**

```dart
final price = await PriceLookup.today('COF-1');
```

🟨 **TypeScript · Look Up a Price**

```ts
const price = await PriceLookup.today("COF-1");
```

🐍 **Python · Look Up a Price**

```python
price = await PriceLookup.today("COF-1")
```

🟪 **C# · Look Up a Price**

```csharp
var price = await PriceLookup.TodayAsync("COF-1");
```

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
static polyglue_status estimate(void *cookie, polyglue_completion completion, polyglue_error_details **details) {
    const polyglue_bytes_view answer = polyglue_text("Tomorrow");
    polyglue_async_complete(completion, &answer, sizeof(answer), NULL);
    return polyglue_async_end(completion, NULL);
}
```

🟦 **C++ · Implement the Delivery Estimator**

```cpp
class CppDeliveryEstimator final : public shop::DeliveryEstimator {
   public:
    void estimate(polyglue::Completion<std::string> completion) override { completion.complete(std::string("Tomorrow")); }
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

[PolyGlueServiceRegistry set:@protocol(ShopDeliveryEstimator) object:[[ObjcDeliveryEstimator alloc] init] error:&error];
```

🤖 **Kotlin · Implement the Delivery Estimator**

```kotlin
class KotlinDeliveryEstimator : DeliveryEstimator {
    override suspend fun estimate(): String = "Tomorrow"
}

val scope = CoroutineScope(Dispatchers.Default + SupervisorJob())
ServiceRegistry.set(DeliveryEstimator::class, KotlinDeliveryEstimator(), scope)
```

Kotlin runs every call of an async service in the `CoroutineScope` you pass, or on `Dispatchers.Default` without one.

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

ServiceRegistry.set(deliveryEstimatorService, DartDeliveryEstimator());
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
static const shop_delivery_estimator_table estimatorTable = {estimate};
shop_delivery_estimator_ref estimator = POLYGLUE_TOKEN_INIT;
polyglue_bytes_view tracked;
polyglue_token owner = POLYGLUE_TOKEN_INIT;
shop_delivery_estimator_implement(&estimatorTable, NULL, NULL, NULL, &estimator, NULL);

shop_tracker_track(estimator, &tracked, &owner, NULL);

polyglue_value_clear(&owner);
polyglue_provider_release(estimator, NULL);
```

C makes an estimator from the `estimate` function it implements above and passes the reference. The C estimator completes at once, so `track` can wait for it.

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

from shop.tracker import Tracker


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
| 🅾️ Objective-C | `NSError` in `PolyGlueErrorDomain` with a `PolyGlueStatus` code |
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
#import <polyglue/objc/error.h>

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

A `list<T>` holds any type, and an `array<T>` is a compact list of numbers or `bool` values.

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
| ⚙️ C | `polyglue_list` of `shop_product` | `polyglue_list` of `int32_t` |
| 🟦 C++ | `std::vector<Product>` | `std::vector<int32_t>` |
| 🍎 Swift | `[Product]` | `[Int32]` |
| 🅾️ Objective-C | `NSArray<ShopProduct *> *` | `NSArray<NSNumber *> *` |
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
static void list_names(shop_catalog_ref catalog) {
    polyglue_list names;
    polyglue_token owner = POLYGLUE_TOKEN_INIT;

    if (shop_catalog_names(catalog, &names, &owner, NULL) == POLYGLUE_OK) {
        const polyglue_bytes_view *items = names.items;

        for (uint64_t index = 0; index < names.count; ++index) {
            printf("%.*s\n", (int)items[index].size, (const char *)items[index].data);
        }
    }

    polyglue_value_clear(&owner);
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

A `set<T>` holds unique keys, and a `map<K, V>` pairs each key with a value. Keys can be `bool`, integers, `string`, `uuid` or enums.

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
static void print_stock(shop_inventory_ref inventory) {
    polyglue_map stock;
    polyglue_token owner = POLYGLUE_TOKEN_INIT;

    if (shop_inventory_stock(inventory, &stock, &owner, NULL) == POLYGLUE_OK) {
        const polyglue_bytes_view *names = stock.keys;
        const int32_t *amounts = stock.values;

        for (uint64_t index = 0; index < stock.count; ++index) {
            printf("%.*s: %d in stock\n", (int)names[index].size, (const char *)names[index].data, amounts[index]);
        }
    }

    polyglue_value_clear(&owner);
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
let stock: [String: Int32] = try Inventory.create().stock()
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

Swift finds `é` and `e` plus a combining accent equal, so a set or map that holds both as keys fails the call instead of losing one. Python returns a set as a `frozenset` and a map as a read-only `types.MappingProxyType`, and takes any set or mapping. C# returns read-only `IReadOnlySet` and `IReadOnlyDictionary` values and takes any set or dictionary.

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
static void describe_discount(shop_checkout_ref checkout) {
    const double percent = 15.0;
    const shop_discount discount = {SHOP_DISCOUNT_PERCENT, &percent};
    polyglue_bytes_view text;
    polyglue_token owner = POLYGLUE_TOKEN_INIT;

    if (shop_checkout_describe(checkout, discount, &text, &owner, NULL) == POLYGLUE_OK) {
        printf("%.*s\n", (int)text.size, (const char *)text.data);
    }

    polyglue_value_clear(&owner);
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
String none = Checkout.create().describe(new Discount.Empty());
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
from shop.checkout import Checkout
from shop.discount import DiscountPercent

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
static void pay_with_card(shop_payments_ref payments) {
    polyglue_result payment;
    polyglue_token owner = POLYGLUE_TOKEN_INIT;

    if (shop_payments_pay(payments, polyglue_text("4111"), &payment, &owner, NULL) == POLYGLUE_OK) {
        puts(payment.failed ? "The payment was refused" : "The payment was accepted");
    }

    polyglue_value_clear(&owner);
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
PolyGlueResult<NSNumber *, NSNumber *> *result = [[ShopPayments createWithError:&error] pay:@"4111" error:&error];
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
from shop.payments import Payments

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

A C# result is a `PolyGlueResult<T, E>` from the `PolyGlue` namespace, and a C# implementation returns `PolyGlueResult<T, E>.Success(...)` or `PolyGlueResult<T, E>.Failure(...)`. A `void` success holds the empty `ValueTuple` of .NET, so you write `PolyGlueResult<ValueTuple, E>.Success(default)`.

## 📅 Date, Time and Uuid

`date` is a calendar day, `time` is a time of day in microseconds, `timestamp` is a date and time together as one exact moment in UTC, `duration` is a span in nanoseconds and `uuid` is a 128-bit identifier. No conversion uses the local time zone.

📄 **IDL · Describe the Delivery**

```idl
interface Delivery +cpp {
    static create(): Delivery;
    nextDay(day: date): date;
    pickup(ready: time): time;
    eta(at: timestamp, after: duration): timestamp;
    trackingId(): uuid;
}
```

| Language | `date` | `time` | `timestamp` | `duration` | `uuid` |
| --- | --- | --- | --- | --- | --- |
| ⚙️ C | `polyglue_date` | `polyglue_time` | `polyglue_timestamp` | `polyglue_duration` | `polyglue_uuid` |
| 🟦 C++ | `std::chrono::year_month_day` | `std::chrono::microseconds` since midnight | `std::chrono::sys_time<std::chrono::microseconds>` | `std::chrono::nanoseconds` | `polyglue::Uuid` |
| 🍎 Swift | `DateComponents` | `DateComponents` | `Date` | `TimeInterval` | `UUID` |
| 🅾️ Objective-C | `NSDateComponents` | `NSDateComponents` | `NSDate` | `NSTimeInterval` | `NSUUID` |
| 🤖 Kotlin | `LocalDate` | `LocalTime` | `Instant` | `Duration` | `UUID` |
| ☕ Java | `LocalDate` | `LocalTime` | `Instant` | `Duration` | `UUID` |
| 🎯 Dart | `DateTime` at UTC midnight | `Duration` since midnight | `DateTime` in UTC | `Duration` | canonical `String` |
| 🟨 JS/TS | `string` such as `"2026-12-24"` | `string` such as `"09:30:00"` | `Date` | `number` of milliseconds | canonical `string` |
| 🐍 Python | `datetime.date` | `datetime.time` | `datetime.datetime` in UTC | `datetime.timedelta` | `uuid.UUID` |
| 🟪 C# | `DateOnly` | `TimeOnly` | `DateTimeOffset` | `TimeSpan` | `Guid` |

🟦 **C++ · Implement the Delivery**

```cpp
class CppDelivery final : public shop::Delivery {
   public:
    std::chrono::year_month_day nextDay(std::chrono::year_month_day day) override { return std::chrono::sys_days{day} + std::chrono::days{1}; }
    std::chrono::microseconds pickup(std::chrono::microseconds ready) override { return ready + std::chrono::minutes{45}; }
    std::chrono::sys_time<std::chrono::microseconds> eta(std::chrono::sys_time<std::chrono::microseconds> at, std::chrono::nanoseconds after) override { return at + std::chrono::duration_cast<std::chrono::microseconds>(after); }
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
let arrival = try Delivery.create().eta(at: Date(), after: 1800)
```

🅾️ **Objective-C · Estimate the Arrival**

```objc
NSDate *arrival = [[ShopDelivery createWithError:&error] eta:[NSDate date] after:30 * 60 error:&error];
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
final arrival = Delivery.create().eta(DateTime.now(), const Duration(minutes: 30));
```

🟨 **TypeScript · Estimate the Arrival**

```ts
const arrival = Delivery.create().eta(new Date(), 30 * 60_000);
```

🐍 **Python · Estimate the Arrival**

```python
import datetime

from shop.delivery import Delivery

arrival = Delivery.create().eta(datetime.datetime.now(datetime.UTC), datetime.timedelta(minutes=30))
```

🟪 **C# · Estimate the Arrival**

```csharp
var arrival = Delivery.Create().Eta(DateTimeOffset.UtcNow, TimeSpan.FromMinutes(30));
```

⚙️ **C · Get the Pickup Time**

```c
static polyglue_time pickup(polyglue_token delivery) {
    const polyglue_time ready = INT64_C(34200000000);
    polyglue_time pickupTime = 0;
    shop_delivery_pickup(delivery, ready, &pickupTime, NULL);
    return pickupTime;
}
```

🟦 **C++ · Get the Pickup Time**

```cpp
const auto pickup = shop::Delivery::create()->pickup(std::chrono::hours{9} + std::chrono::minutes{30});
```

🍎 **Swift · Get the Pickup Time**

```swift
let pickup = try Delivery.create().pickup(ready: DateComponents(hour: 9, minute: 30))
```

🅾️ **Objective-C · Get the Pickup Time**

```objc
NSDateComponents *ready = [[NSDateComponents alloc] init];
ready.hour = 9;
ready.minute = 30;
NSDateComponents *pickup = [[ShopDelivery createWithError:&error] pickup:ready error:&error];
```

🤖 **Kotlin · Get the Pickup Time**

```kotlin
import com.example.shop.Delivery
import java.time.LocalTime

val pickup = Delivery.create().pickup(LocalTime.of(9, 30))
```

☕ **Java · Get the Pickup Time**

```java
LocalTime pickup = Delivery.create().pickup(LocalTime.of(9, 30));
```

🎯 **Dart · Get the Pickup Time**

```dart
final pickup = Delivery.create().pickup(const Duration(hours: 9, minutes: 30));
```

🟨 **TypeScript · Get the Pickup Time**

```ts
const pickup = Delivery.create().pickup("09:30");
```

🐍 **Python · Get the Pickup Time**

```python
import datetime

from shop.delivery import Delivery

pickup = Delivery.create().pickup(datetime.time(9, 30))
```

🟪 **C# · Get the Pickup Time**

```csharp
var pickup = Delivery.Create().Pickup(new TimeOnly(9, 30));
```

A `time` goes from 00:00 to 23:59:59.999999 and has no date and no time zone. For a day and an hour without a time zone, such as an alarm, put a `date` and a `time` in a record. The name of a built-in type is also a normal member name, so a field can be `duration: int32;`. This holds for fields, parameters, operations, variant cases and enum members. A record or another type cannot take such a name, and a field, parameter or operation cannot be `bool` or `void`, which are words of C++.

A `time` and a `timestamp` count microseconds, and a `duration` counts nanoseconds. A clock can be finer than that, so a value your code sends is reduced to that unit, and the current time always converts. A value out of range fails with a typed error. A value you receive that is finer than the type of your language, such as single nanoseconds in a `TimeSpan`, a `timedelta` or the `Duration` of Dart, or single microseconds in the `Date` of JavaScript, is rounded down to the unit of that type. `Date` in Swift and `NSDate` hold a floating-point number and take the nearest value, which is exact to the microsecond from 1865 to 2137.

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
from shop.constants import MAX_CART_ITEMS

limit = MAX_CART_ITEMS
```

🟪 **C# · Read a Constant**

```csharp
var limit = ShopConstants.MaxCartItems;
```

### 📇 Constants of an Interface

Put constants inside an `interface` to group them under one name. Use it for text or numbers that come from a server or an analytics tool, where a closed `enum` would reject a value the app does not know yet. The value stays a plain string or number, and two groups may use the same member name.

📄 **IDL · Group the Banner Kinds**

```idl
/// The kinds of a banner. The server may send a kind this app does not know yet.
interface BannerKind {
    const Large: string = "large";
    const ShowMore: string = "show-more";
}

/// Lists with an ID of their own.
interface ListId {
    const Favorites: int32 = -1;
    const Archive: int64 = -9000000000;
}

record Banner {
    kind: string = BannerKind.Large;
    list: int32 = ListId.Favorites;
}
```

A field default names a constant through its interface, as `kind` does. Another module imports the interface by its name, such as `import shop.BannerKind;`, and reads `BannerKind.Large` the same way.

⚙️ **C · Read a Grouped Constant**

```c
const polyglue_bytes_view kind = SHOP_BANNER_KIND_SHOW_MORE;
const int32_t favorites = SHOP_LIST_ID_FAVORITES;
```

🟦 **C++ · Read a Grouped Constant**

```cpp
constexpr std::string_view kind = shop::BannerKind::SHOW_MORE;
constexpr int32_t favorites = shop::ListId::FAVORITES;
```

🍎 **Swift · Read a Grouped Constant**

```swift
let kind = BannerKind.showMore
let favorites = ListId.favorites
```

🅾️ **Objective-C · Read a Grouped Constant**

```objc
NSString *kind = ShopBannerKindShowMore;
int32_t favorites = ShopListIdFavorites;
```

🤖 **Kotlin · Read a Grouped Constant**

```kotlin
val kind = BannerKind.SHOW_MORE
val favorites = ListId.FAVORITES
```

☕ **Java · Read a Grouped Constant**

```java
String kind = BannerKind.SHOW_MORE;
int favorites = ListId.FAVORITES;
```

🎯 **Dart · Read a Grouped Constant**

```dart
const kind = BannerKind.showMore;
const favorites = ListId.favorites;
```

🟨 **TypeScript · Read a Grouped Constant**

```ts
const kind = BannerKind.SHOW_MORE;
const favorites = ListId.FAVORITES;
```

🐍 **Python · Read a Grouped Constant**

```python
kind = BannerKind.SHOW_MORE
favorites = ListId.FAVORITES
```

🟪 **C# · Read a Grouped Constant**

```csharp
var kind = BannerKind.ShowMore;
var favorites = ListId.Favorites;
```

- 🧱 **An interface with only constants has no instances.** It has no service slot, needs no marker such as `+cpp`, and cannot be a parameter or a result.
- 🤝 **Constants and operations can share an interface.** When Swift can implement the interface, it is a protocol, and its constants are in an enum with the suffix `Statics`, such as `ClockStatics.zone`.
- 🔤 **A constant of an interface holds a number, a bool or text.** Declare a constant of another type, such as a list or a date, outside the interface.
- 🤖 **Kotlin writes a `const val`,** so an annotation or another `const val` can use it.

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
static polyglue_status keep_going(void *cookie, int32_t done, int32_t total, polyglue_reply *reply, polyglue_error_details **details) {
    const uint8_t goesOn = done < 3;
    return polyglue_submit(reply, &goesOn, sizeof(goesOn), details);
}
```

C makes a reference from `keep_going` with `shop_upload_progress_implement` and passes it, the same way as the [listener](#-interfaces-you-implement).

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

An `async` operation takes callbacks too, in every language. It keeps a plain callback until the implementation finishes the operation, so the implementation may call it from another thread or after an await. Each language guide shows it under Callbacks in Async Operations, and the C and C++ guides under Callbacks.

A record, a list, an optional value or a `Result` can hold callbacks too, also in async operations in every language. Whoever reads the value owns its callbacks and may keep them. A variant case and a map value hold callbacks too. Each language guide shows it under Callbacks in Values, and the C and C++ guides under Callbacks.

### ⏳ Async Callbacks

Mark a callback `async` when the answer takes time, such as a dialog the customer has to read or a request to a server. Whoever calls it waits without holding a thread, and the function you pass uses the async form of your language.

📄 **IDL · Describe the Payment Desk**

```idl
/// Asks the customer and answers later whether to pay.
async callback ConfirmPayment(total: int32): bool;

interface PaymentDesk +cpp {
    static create(): PaymentDesk;
    async pay(total: int32, confirm: ConfirmPayment): string;
}
```

🟦 **C++ · Implement the Payment Desk**

```cpp
#include <memory>
#include <polyglue/task.hpp>
#include <shop/ConfirmPayment.hpp>
#include <shop/PaymentDesk.hpp>
#include <string>
#include <utility>

namespace app {

class CppPaymentDesk final : public shop::PaymentDesk {
   public:
    void pay(int32_t total, shop::ConfirmPayment confirm, polyglue::Completion<std::string> completion) override { settle(total, std::move(confirm)).start(std::move(completion)); }

   private:
    static polyglue::Task<std::string> settle(int32_t total, shop::ConfirmPayment confirm) {
        const auto paid = co_await confirm(total);
        co_return paid ? "Paid" : "Declined";
    }
};

}  // namespace app

std::shared_ptr<shop::PaymentDesk> shop::PaymentDesk::create() {
    return std::make_shared<app::CppPaymentDesk>();
}
```

Calling `confirm(total)` returns a `polyglue::Future<bool>`, which the [task](languages/cpp.md#-tasks) awaits. Never call `get()` on it from the thread that has to run the answer, because that thread would wait for itself.

⚙️ **C · Confirm a Payment**

```c
static polyglue_status confirm_payment(void *cookie, int32_t total, polyglue_completion completion, polyglue_error_details **details) {
    const uint8_t confirmed = total < 100;
    polyglue_async_complete(completion, &confirmed, sizeof(confirmed), NULL);
    return polyglue_async_end(completion, NULL);
}
```

C makes a reference from `confirm_payment` with `shop_confirm_payment_implement` and passes it. It may also keep the completion and answer later, from any thread.

🟦 **C++ · Confirm a Payment**

```cpp
const auto confirm = [](int32_t total, polyglue::Completion<bool> completion) { completion.complete(total < 100); };
const auto receipt = shop::PaymentDesk::create()->pay(25, confirm).get();
```

🍎 **Swift · Confirm a Payment**

```swift
let receipt = try await PaymentDesk.create().pay(total: 25) { total in
    try await Task.sleep(nanoseconds: 10_000_000)
    return total < 100
}
```

🅾️ **Objective-C · Confirm a Payment**

```objc
[[ShopPaymentDesk createWithError:&error] pay:25 confirm:^(int32_t total, void (^completion)(BOOL confirmed, NSError *failure)) {
    completion(total < 100, nil);
} completion:^(NSString *receipt, NSError *failure) {
    NSLog(@"%@", receipt);
}];
```

🤖 **Kotlin · Confirm a Payment**

```kotlin
val receipt = PaymentDesk.create().pay(25) { total ->
    delay(10)
    total < 100
}
```

☕ **Java · Confirm a Payment**

```java
PaymentDesk.create().pay(25, total -> CompletableFuture.supplyAsync(() -> total < 100)).thenAccept(receipt -> System.out.println(receipt));
```

🎯 **Dart · Confirm a Payment**

```dart
final receipt = await PaymentDesk.create().pay(25, (total) async {
  await Future<void>.delayed(const Duration(milliseconds: 10));
  return total < 100;
});
```

🟨 **TypeScript · Confirm a Payment**

```ts
const receipt = await PaymentDesk.create().pay(25, async (total) => {
    await new Promise((resolve) => setTimeout(resolve, 10));
    return total < 100;
});
```

🐍 **Python · Confirm a Payment**

```python
async def confirm(total: int) -> bool:
    await asyncio.sleep(0.01)
    return total < 100


receipt = await PaymentDesk.create().pay(25, confirm)
```

🟪 **C# · Confirm a Payment**

```csharp
var receipt = await PaymentDesk.Create().PayAsync(25, async (total, cancellationToken) =>
{
    await Task.Delay(10, cancellationToken);
    return total < 100;
});
```

- 🚨 **A failure reaches the caller.** When your function throws, the caller gets the message in its error.
- 🔁 **An async callback goes where a callback goes:** parameters, results, records, lists and optional values, also in synchronous operations. A synchronous operation may start it, and the answer may arrive after that operation returned.
- ⏱️ **Start it before the operation returns.** Code that runs after a synchronous operation returned, such as a `Task` in Swift, a launched coroutine in Kotlin or a task in Python, can only start a callback marked `@ownership("retained")`.
- 🐍 **Python needs a running event loop** on the thread that passes or returns the function, and that loop runs it.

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
static polyglue_status record_level(void *cookie, int32_t level, polyglue_error_details **details) {
    level_recorder *recorder = cookie;
    recorder->levels[recorder->count++] = level;
    return POLYGLUE_OK;
}

shop_battery_listener_ref listener = POLYGLUE_TOKEN_INIT;
shop_battery_subscription_ref subscription = POLYGLUE_TOKEN_INIT;
int32_t delivered = 0;
shop_battery_listener_implement(record_level, &recorder, NULL, NULL, &listener, NULL);
shop_battery_monitor_set_listener(monitor, &listener, NULL);
shop_battery_monitor_set_listener(monitor, NULL, NULL);
shop_battery_monitor_subscribe(monitor, listener, &subscription, NULL);
shop_battery_monitor_report(monitor, 40, &delivered, NULL);
shop_battery_subscription_cancel(subscription, NULL);
shop_battery_monitor_close(monitor, NULL);
polyglue_provider_release(subscription, NULL);
polyglue_provider_release(listener, NULL);
```

The monitor releases each C listener it kept.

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

Setting the slot again replaces its listener, and setting `null` clears it. Cancelling one subscription leaves the others, and closing the monitor ends every subscription. A listener that keeps its monitor alive forms a cycle, so cancel the subscription or close the monitor when you are done. In Kotlin, Java, Dart, TypeScript, Python and C# the collector releases the monitor and its subscriptions, and `release()` (`PolyGlue.release(monitor)` in Dart and TypeScript, `Dispose()` in C#) releases them at once.

### 📬 Listeners That Never Lose an Event

`report` above calls every listener and goes on. When a listener needs time, for example to save the level on disk, make the listener an interface with an async operation. The feed below waits for every answer before it sends the next level, so each listener receives every level, in order and one at a time.

📄 **IDL · Describe the Level Feed**

```idl
interface LevelListener +c +cpp +swift +objc +kotlin +java +dart +js +python +csharp {
    async receive(level: int32): void;
}

interface LevelSubscription +cpp {
    async cancel(): void;
    active(): bool;
}

interface LevelFeed +cpp {
    static create(capacity: int32): LevelFeed;
    async setListener(listener: optional<LevelListener>): void;
    async subscribe(listener: LevelListener): LevelSubscription;
    async publish(level: int32): int32;
    async close(): void;
}
```

- 📮 `publish` completes when every listener has answered, with how many received the level.
- 🚧 `capacity` limits how many levels wait. One more fails with `RESOURCE_EXHAUSTED`, so the publisher knows about it and no level disappears.
- ⚠️ When a listener fails, the others still receive the level, and then `publish` fails.
- 🔁 `setListener` completes when the slot has changed. A replaced listener finishes the level it already has and receives no other.

🟦 **C++ · Deliver One Level at a Time**

```cpp
// Returns why the listener failed, or an empty text.
polyglue::Task<std::string> CppLevelFeed::offer(std::shared_ptr<shop::LevelListener> listener, int32_t level) {
    try {
        co_await listener->receive(level);
    } catch (const polyglue::RuntimeError& error) {
        co_return error.what();
    }

    co_return "";
}

// Runs until no level waits. The feed stays alive while a listener answers, because the coroutine holds it.
polyglue::Task<> CppLevelFeed::deliver(std::shared_ptr<CppLevelFeed> feed) {
    while (auto pending = feed->next()) {
        const auto subscriptions = feed->subscriptions();
        int32_t delivered = 0;
        std::string failure;

        for (std::size_t position = 0; position <= subscriptions.size(); ++position) {
            // The slot comes first. Each listener is read right before its delivery, so one that was replaced or cancelled meanwhile no longer receives the level.
            const auto listener = position == 0 ? feed->slotListener() : subscriptions[position - 1]->listener();

            if (!listener) {
                continue;
            }

            auto refusal = co_await offer(listener, pending->level);

            if (refusal.empty()) {
                ++delivered;
            } else {
                failure = std::move(refusal);
            }
        }

        if (failure.empty()) {
            (void)pending->completion.complete(delivered);
        } else {
            (void)pending->completion.fail(polyglue::Status::ProviderFailed, "A listener failed: " + failure);
        }
    }
}
```

The feed starts the delivery with `deliver(shared_from_this()).detach()` when a level arrives and no delivery runs. The coroutine is the heart of [`CppLevelFeed`](../examples/subscriptions/cpp/cpp-level-feed.hpp), which has the rest of the class. It holds no thread while a listener works, and it calls no listener under its lock.

⚙️ **C · Receive Every Level**

```c
static polyglue_status receive(void *cookie, int32_t level, polyglue_completion completion, polyglue_error_details **details) {
    printf("Battery %d\n", level);
    polyglue_async_complete(completion, NULL, 0, NULL);
    return polyglue_async_end(completion, NULL);
}

static const shop_level_listener_table levelTable = {receive};
shop_level_feed_ref feed = POLYGLUE_TOKEN_INIT;
shop_level_listener_ref levelListener = POLYGLUE_TOKEN_INIT;
polyglue_token listening = POLYGLUE_TOKEN_INIT;
polyglue_token publishing = POLYGLUE_TOKEN_INIT;
int32_t received = 0;
shop_level_feed_create(8, &feed, NULL);
shop_level_listener_implement(&levelTable, NULL, NULL, NULL, &levelListener, NULL);
shop_level_feed_set_listener(feed, &levelListener, &listening, NULL);
polyglue_async_take(listening, NULL, 0, NULL, NULL);
shop_level_feed_publish(feed, 40, &publishing, NULL);
polyglue_async_take(publishing, &received, sizeof(received), NULL, NULL);
polyglue_async_operation_release(listening, NULL);
polyglue_async_operation_release(publishing, NULL);
polyglue_provider_release(levelListener, NULL);
polyglue_provider_release(feed, NULL);
```

This listener answers at once, so each result is ready to take. When a listener answers later, wait with `polyglue_async_watch` before you take the result.

🟦 **C++ · Receive Every Level**

```cpp
class CppLevelListener final : public shop::LevelListener {
   public:
    void receive(int32_t level, polyglue::Completion<void> completion) override {
        std::cout << "Battery " << level << "\n";
        completion.complete();
    }
};

auto feed = shop::LevelFeed::create(8);
feed->setListener(std::make_shared<CppLevelListener>()).get();
const auto received = feed->publish(40).get();
feed->setListener(std::nullopt).get();
feed->close().get();
```

🍎 **Swift · Receive Every Level**

```swift
final class SwiftLevelListener: LevelListener {
    func receive(level: Int32) async throws { print("Battery \(level)") }
}

let feed = try LevelFeed.create(capacity: 8)
try await feed.setListener(listener: SwiftLevelListener())
let received = try await feed.publish(level: 40)
try await feed.setListener(listener: nil)
try await feed.close()
```

🅾️ **Objective-C · Receive Every Level**

```objc
@interface ObjcLevelListener : NSObject <ShopLevelListener>
@end

@implementation ObjcLevelListener
- (void)receive:(int32_t)level completion:(void (^)(NSError *))completion {
    NSLog(@"Battery %d", level);
    completion(nil);
}
@end

ShopLevelFeed *feed = [ShopLevelFeed create:8 error:&error];
[feed setListener:[[ObjcLevelListener alloc] init] completion:^(NSError *failure) {
    NSLog(@"The feed has its listener");
}];
[feed publish:40 completion:^(int32_t received, NSError *failure) {
    NSLog(@"%d listeners received it", received);
}];
[feed setListener:nil completion:^(NSError *failure) {
    NSLog(@"The slot is empty");
}];
```

🤖 **Kotlin · Receive Every Level**

```kotlin
class KotlinLevelListener : LevelListener {
    override suspend fun receive(level: Int) = println("Battery $level")
}

val feed = LevelFeed.create(8)
feed.setListener(KotlinLevelListener())
val received = feed.publish(40)
feed.setListener(null)
feed.close()
```

☕ **Java · Receive Every Level**

```java
final class JavaLevelListener implements LevelListener {
    @Override
    public CompletableFuture<Void> receive(int level) {
        System.out.println("Battery " + level);
        return CompletableFuture.completedFuture(null);
    }
}

LevelFeed feed = LevelFeed.create(8);
feed.setListener(new JavaLevelListener()).get();
int received = feed.publish(40).get();
feed.setListener(null).get();
feed.close().get();
```

🎯 **Dart · Receive Every Level**

```dart
final class DartLevelListener implements LevelListener {
  @override
  Future<void> receive(int level) async => print('Battery $level');
}

final feed = LevelFeed.create(8);
await feed.setListener(DartLevelListener());
final received = await feed.publish(40);
await feed.setListener(null);
await feed.close();
```

🟨 **TypeScript · Receive Every Level**

```ts
const feed = LevelFeed.create(8);
await feed.setListener({ receive: async (level: number) => console.log(`Battery ${level}`) });
const received = await feed.publish(40);
await feed.setListener(null);
await feed.close();
```

🐍 **Python · Receive Every Level**

```python
class PythonLevelListener(LevelListener):
    async def receive(self, level: int) -> None:
        print(f"Battery {level}")


async def main() -> None:
    feed = LevelFeed.create(8)
    await feed.set_listener(PythonLevelListener())
    received = await feed.publish(40)
    await feed.set_listener(None)
    await feed.close()
```

🟪 **C# · Receive Every Level**

```csharp
public sealed class CSharpLevelListener : LevelListener
{
    public async Task ReceiveAsync(int level, CancellationToken cancellationToken)
    {
        await Task.Yield();
        Console.WriteLine($"Battery {level}");
    }
}

var feed = LevelFeed.Create(8);
await feed.SetListenerAsync(new CSharpLevelListener());
var received = await feed.PublishAsync(40);
await feed.SetListenerAsync(null);
await feed.CloseAsync();
```

A listener must not wait for a `publish` it starts on the same feed, because that level has its turn only after the listener answers. Start it and return. The code that runs after a `publish` can also run on the thread that delivers the levels, so there `await` the next `publish` and never block the thread on it.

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
ShopCardPayment *card = [payment isKindOfClass:[ShopCardPayment class]] ? (ShopCardPayment *)payment : nil;
```

🤖 **Kotlin · Cast a Payment Back to a Card Payment**

```kotlin
val payment: Payment = CardPayment.create()
val card: CardPayment? = payment as? CardPayment
```

☕ **Java · Cast a Payment Back to a Card Payment**

```java
Payment payment = CardPayment.create();
String digits = payment instanceof CardPayment card ? card.lastDigits() : "";
```

🎯 **Dart · Cast a Payment Back to a Card Payment**

```dart
final Payment payment = CardPayment.create();
final card = payment is CardPayment ? payment : null;
```

🟨 **TypeScript · Cast a Payment Back to a Card Payment**

```ts
if (payment instanceof CardPayment) {
    console.log(payment.lastDigits());
}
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

A cast returns the same object, or nothing when the object does not offer the derived interface. In 🍎 Swift, 🎯 Dart, 🐍 Python and 🟪 C# a received object already has its most derived type, so the language's own `as?`, `is` or `isinstance` casts it. A C# interface extends its base interface.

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

🟦 C++, 🤖 Kotlin, ☕ Java and 🐍 Python have generic types, so there the type is `Page<Product>`, or `Page[Product]` in Python, and `ProductPage` is another name of it. ☕ Java has no type aliases, so it always uses `Page<Product>`. In 🍎 Swift, 🅾️ Objective-C, 🎯 Dart, 🟨 JS/TS and 🟪 C#, each instance is a type of its own with the `specialize` name, such as `ProductPage`, or `ShopProductPage` in Objective-C. An instance without a `specialize` name is called `PageProduct`.

🟦 **C++ · Implement the Listing**

```cpp
class CppListing final : public shop::Listing {
   public:
    shop::Page<shop::Product> firstPage() override { return {{{"Coffee", 1299, shop::Category::Grocery, shop::Tags::OnSale, std::nullopt}}, 1}; }
};
```

⚙️ **C · Read the First Page**

```c
shop_listing_ref listing = POLYGLUE_TOKEN_INIT;
shop_page_product page;
polyglue_token owner = POLYGLUE_TOKEN_INIT;
shop_listing_create(&listing, NULL);

if (shop_listing_first_page(listing, &page, &owner, NULL) == POLYGLUE_OK) {
    printf("%d products\n", page.total);
}

polyglue_value_clear(&owner);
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
ShopProductPage *page = [[ShopListing createWithError:&error] firstPageWithError:&error];
```

🤖 **Kotlin · Read the First Page**

```kotlin
val page: Page<Product> = Listing.create().firstPage()
```

☕ **Java · Read the First Page**

```java
Page<Product> page = Listing.create().firstPage();
```

🎯 **Dart · Read the First Page**

```dart
final ProductPage page = Listing.create().firstPage();
```

🟨 **TypeScript · Read the First Page**

```ts
const page = Listing.create().firstPage();
```

🐍 **Python · Read the First Page**

```python
page: ProductPage = Listing.create().first_page()
```

C reads the page as the generated struct `shop_page_product`. Python generates the generic dataclass `Page`, and `ProductPage` is `Page[Product]`.

🟪 **C# · Read the First Page**

```csharp
ProductPage page = Listing.Create().FirstPage();
```

A module that imports a generic record uses the instances its dependency owns, such as `Page<Product>` when the dependency declares `specialize Page<Product> as ProductPage;` or uses it. The importing module gets no copy, so every module passes the same type. A module can also create its own instance of a generic record from another module, such as `Page<Order>` in the orders module. The orders module owns that instance and names it like its own types, such as `PageOrder`. In C++ it is a specialization of the other module's template, such as `catalog::Page<orders::Order>`.

An argument can also be a list, an optional, an interface or a shared buffer, such as `Page<list<Order>>`, `Page<optional<Order>>`, `Page<Courier>` or `Page<DataRef>`. Its name spells the argument, such as `PageListOrder`, `PageOptionalOrder`, `PageCourier` and `PageDataRef`, and C uses `shop_page_data_ref`.

## 🛑 Cancellation

An async call is cancelled with the tool the language already has, so the IDL declares nothing for it. Dart has no such tool, and Objective-C gets one with a setting. The caller stops waiting at once and gets a cancelled error, which in JavaScript is the reason of the signal. The implementation is asked to stop, and an answer that comes later is ignored. These examples cancel the request of [the HTTP client](#-async-an-http-request).

📄 **IDL · Describe the HTTP Client**

```idl
interface HttpClient +cpp {
    static shared(): HttpClient;
    async fetch(url: string): HttpResponse;
}
```

🟦 **C++ · Stop the Request When the Caller Cancels**

```cpp
class CppHttpClient final : public shop::HttpClient {
   public:
    void fetch(std::string url, polyglue::Completion<shop::HttpResponse> completion) override {
        const auto stopped = std::make_shared<std::atomic<bool>>(false);
        completion.onCancel([stopped] { *stopped = true; });

        // Your HTTP stack reads stopped while it works and ends the request early.
        completion.complete(shop::HttpResponse{200, "Hello from " + url});
    }
};
```

⚙️ **C · Cancel the Request**

```c
shop_http_client_ref client = POLYGLUE_TOKEN_INIT;
polyglue_token request = POLYGLUE_TOKEN_INIT;
shop_http_client_shared(&client, NULL);
shop_http_client_fetch(client, polyglue_text("https://example.com"), &request, NULL);

polyglue_async_cancel(request, NULL);

polyglue_async_operation_release(request, NULL);
polyglue_provider_release(client, NULL);
```

🟦 **C++ · Cancel the Request**

```cpp
auto request = shop::HttpClient::shared()->fetch("https://example.com");
request.cancel();
```

🍎 **Swift · Cancel the Request**

```swift
let request = Task { try await HttpClient.shared().fetch(url: "https://example.com") }
request.cancel()
```

🅾️ **Objective-C · Cancel the Request**

```objc
PolyGlueAsyncCall *request = [[ShopHttpClient sharedWithError:&error] startFetch:@"https://example.com" completion:^(ShopHttpResponse *response, NSError *failure) {
    NSLog(@"%@", failure);
}];
[request cancel];
```

Set `targets.objc.cancellable: true` to get `startFetch`. Without it the class has only `fetch`, which cannot be cancelled. An interface that Objective-C can also implement has no `start` methods.

🤖 **Kotlin · Cancel the Request**

```kotlin
val request = scope.launch { println(HttpClient.shared().fetch("https://example.com").status) }
request.cancel()
```

☕ **Java · Cancel the Request**

```java
CompletableFuture<HttpResponse> request = HttpClient.shared().fetch("https://example.com");
request.cancel(true);
```

🟨 **TypeScript · Cancel the Request**

```ts
const controller = new AbortController();
const request = HttpClient.shared().fetch("https://example.com", { signal: controller.signal });
controller.abort();
```

Every async method takes this optional `signal`, as the `fetch` of the browser does. Leave it out when nothing cancels the call.

🐍 **Python · Cancel the Request**

```python
request = asyncio.create_task(HttpClient.shared().fetch("https://example.com"))
request.cancel()
```

🟪 **C# · Cancel the Request**

```csharp
using HttpClient = Example.Shop.HttpClient;

var cancellation = new CancellationTokenSource();
var request = HttpClient.Shared().FetchAsync("https://example.com", cancellation.Token);
cancellation.Cancel();
```

> 🎯 A Dart `Future` has no cancel, so an async call from Dart runs to its end.

[Cancel Work](threading.md#-cancel-work) shows how an implementation in each language hears that its caller cancelled.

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

`send` waits until the reader wants the next item, so it runs on a worker thread. WebAssembly has no such thread, so a producer there offers its items instead, as the [C++ guide](languages/cpp.md#-streams) shows.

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
#include <polyglue/service.h>

static polyglue_token packedProducer = POLYGLUE_TOKEN_INIT;
static int32_t packedRemaining = 0;

static polyglue_status packed(void *cookie, int32_t count, polyglue_reply *reply, polyglue_error_details **details) {
    polyglue_token context = POLYGLUE_TOKEN_INIT;
    polyglue_token source = POLYGLUE_TOKEN_INIT;
    polyglue_runtime_context(&context, NULL);
    const polyglue_status status = polyglue_stream_create(context, POLYGLUE_STREAM_DEFAULT_CAPACITY, &packedProducer, &source, details);

    if (status != POLYGLUE_OK) {
        return status;
    }

    packedRemaining = count;
    return polyglue_submit(reply, &source, sizeof(source), details);
}

static void send_next_order(void) {
    if (packedRemaining == 0) {
        polyglue_stream_end(packedProducer, POLYGLUE_OK, NULL);
        polyglue_stream_clear(&packedProducer);
        return;
    }

    if (polyglue_stream_offer(packedProducer, &packedRemaining, sizeof(packedRemaining), NULL) == POLYGLUE_OK) {
        packedRemaining -= 1;
    }
}
```

C keeps the producer and offers each order once the reader asks for more. `polyglue_stream_offer` returns `POLYGLUE_NOT_READY` while the reader has not asked, and the producer keeps the item.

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
    func packed(count: Int32) throws -> AsyncThrowingStream<Int32, any Error> {
        AsyncThrowingStream { continuation in
            for index in 0..<count { continuation.yield(index) }
            continuation.finish()
        }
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

from shop.warehouse import Warehouse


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
- (nullable PolyGlueStream<NSNumber *> *)packed:(int32_t)count error:(NSError **)error {
    __block int32_t next = 0;

    return [PolyGlueStream streamWithProducer:^(void (^deliver)(NSNumber *, NSError *)) {
        deliver(next < count ? @(next++) : nil, nil);
    }];
}
```

Objective-C builds the stream from a producer block. PolyGlue runs the block once for each item it needs, and the block calls `deliver` with the item, with `nil` to end the stream, or with an error to fail it. [examples/apple/objc/tasks](../examples/apple/objc/tasks) runs the same pattern.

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

static void read_updates(void *data) {
    polyglue_token *subscription = data;
    uint8_t present = 0;
    int32_t update = 0;
    polyglue_status status = polyglue_stream_take(*subscription, &present, &update, sizeof(update), NULL, NULL);

    while (status == POLYGLUE_OK && present) {
        printf("%d\n", update);
        status = polyglue_stream_take(*subscription, &present, &update, sizeof(update), NULL, NULL);
    }

    if (status == POLYGLUE_NOT_READY) {
        polyglue_notification wake = {subscription, read_updates, NULL};
        polyglue_stream_watch(*subscription, &wake, NULL);
        return;
    }

    printf("Done: %s\n", polyglue_status_name(status));
    polyglue_stream_clear(subscription);
}

shop_order_feed_ref feed = POLYGLUE_TOKEN_INIT;
polyglue_token source = POLYGLUE_TOKEN_INIT;
shop_order_feed_create(&feed, NULL);
shop_order_feed_updates(feed, 3, &source, NULL);
polyglue_stream_subscribe(source, &updates, NULL);
polyglue_stream_clear(&source);
polyglue_stream_request(updates, 3, NULL);
read_updates(&updates);
```

`polyglue_stream_take` writes each update that has arrived, and returns `POLYGLUE_NOT_READY` when none has. Then `polyglue_stream_watch` calls `read_updates` once more, on the thread that sends the next update or ends the stream. Call `polyglue_stream_cancel` to stop early, which also stops the producer. The [C guide](languages/c.md#-streams) shows how a C producer offers items.

🍎 **Swift · Read the Order Updates**

```swift
let feed = try OrderFeed.create()

for try await update in try feed.updates(count: 3) {
    print(update)
}
```

🅾️ **Objective-C · Read the Order Updates**

```objc
static void readUpdates(PolyGlueStream<NSNumber *> *updates) {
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
val feed = OrderFeed.create()
feed.updates(3).collect { update -> println(update) }
```

☕ **Java · Read the Order Updates**

```java
OrderFeed feed = OrderFeed.create();
feed.updates(3).subscribe(new Flow.Subscriber<Integer>() {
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
final feed = OrderFeed.create();

await for (final update in feed.updates(3)) {
  print(update);
}
```

🟨 **TypeScript · Read the Order Updates**

```ts
const feed = OrderFeed.create();

for await (const update of feed.updates(3)) {
    console.log(update);
}
```

🐍 **Python · Read the Order Updates**

```python
feed = OrderFeed.create()

async for update in feed.updates(3):
    print(update)
```

A Python stream is an async iterator that asks for one item at a time. Leave the loop to stop early. The producer stops once nothing refers to the stream.

🟪 **C# · Read the Order Updates**

```csharp
var feed = OrderFeed.Create();

await foreach (var update in feed.Updates(3))
{
    Console.WriteLine(update);
}
```

A C# stream is an `IAsyncEnumerable<T>` that asks for one item at a time. Leaving the loop early, or cancelling the token you pass with `WithCancellation`, also stops the producer.

Keep the object that produces the stream alive while you read it, as `feed` does here. In an app, hold it in a property of the screen or service that reads. A feed that is released first is destroyed while its worker still waits for a reader, so the program can hang.

## 🧱 Buffers

A buffer passes a large block of bytes, such as a photo, without copying it. There are three kinds.

- 👀 `DataView` lends bytes to read during one call.
- ✍️ `MutableDataView` lends bytes to read and change during one call.
- 🤝 `DataRef` shares bytes. Every side that holds one keeps the bytes alive, so it can store or return them.

Views are parameters of synchronous operations only. A `DataRef` goes wherever a value goes, also in async operations and streams.

📄 **IDL · Describe the Photo Editor**

```idl
interface PhotoEditor +cpp {
    static create(): PhotoEditor;
    checksum(photo: DataView): uint32;
    invert(photo: MutableDataView): void;
    thumbnail(photo: DataRef, size: int32): DataRef;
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

    void invert(std::span<std::uint8_t> photo) override {
        for (auto& byte : photo) {
            byte = static_cast<std::uint8_t>(255 - byte);
        }
    }

    // A slice shares the bytes of the photo, so nothing is copied.
    polyglue::DataRef thumbnail(polyglue::DataRef photo, int32_t size) override { return photo.slice(0, static_cast<std::uint64_t>(size)); }
};
```

⚙️ **C · Edit a Photo**

```c
static uint32_t edit_photo(polyglue_token editor) {
    uint8_t bytes[] = {1, 2, 3, 250};
    uint32_t sum = 0;
    shop_photo_editor_checksum(editor, (polyglue_bytes_view){bytes, sizeof(bytes)}, &sum, NULL);
    shop_photo_editor_invert(editor, (polyglue_mutable_bytes_view){bytes, sizeof(bytes)}, NULL);

    polyglue_token context = POLYGLUE_TOKEN_INIT;
    polyglue_token photo = POLYGLUE_TOKEN_INIT;
    polyglue_token thumbnail = POLYGLUE_TOKEN_INIT;
    polyglue_runtime_context(&context, NULL);
    polyglue_data_copy(context, (polyglue_bytes_view){bytes, sizeof(bytes)}, &photo, NULL);
    shop_photo_editor_thumbnail(editor, photo, 2, &thumbnail, NULL);
    polyglue_data_clear(&thumbnail);
    polyglue_data_clear(&photo);
    return sum;
}
```

🟦 **C++ · Edit a Photo**

```cpp
const auto editor = shop::PhotoEditor::create();
std::vector<std::uint8_t> photo{1, 2, 3, 250};
const auto sum = editor->checksum(photo);
editor->invert(photo);
const auto thumbnail = editor->thumbnail(polyglue::DataRef::copy(photo), 2);
```

🍎 **Swift · Edit a Photo**

```swift
let editor = try PhotoEditor.create()
var photo = Data([1, 2, 3, 250])
let sum = try editor.checksum(photo: photo)
try editor.invert(photo: &photo)
let thumbnail = try editor.thumbnail(photo: try PolyGlueData.copy(photo), size: 2)
```

🅾️ **Objective-C · Edit a Photo**

```objc
ShopPhotoEditor *editor = [ShopPhotoEditor createWithError:&error];
NSMutableData *photo = [NSMutableData dataWithBytes:(const uint8_t[]){1, 2, 3, 250} length:4];
uint32_t sum = 0;
[editor checksum:photo result:&sum error:&error];
[editor invert:photo error:&error];
PolyGlueData *thumbnail = [editor thumbnail:[PolyGlueData dataWithBytesOfData:photo error:&error] size:2 error:&error];
```

🤖 **Kotlin · Edit a Photo**

```kotlin
val editor = PhotoEditor.create()
val photo = PolyGlueData.copyOf(byteArrayOf(1, 2, 3, 4))
val sum = editor.checksum(photo)
editor.invert(photo)
val thumbnail = editor.thumbnail(photo, 2).toByteArray()
```

☕ **Java · Edit a Photo**

```java
PhotoEditor editor = PhotoEditor.create();
PolyGlueData photo = PolyGlueData.copyOf(new byte[] {1, 2, 3, 4});
long sum = editor.checksum(photo);
editor.invert(photo);
byte[] thumbnail = editor.thumbnail(photo, 2).toByteArray();
```

🎯 **Dart · Edit a Photo**

```dart
final editor = PhotoEditor.create();
final photo = PolyGlueData.copyOf(Uint8List.fromList([1, 2, 3, 250]));
final sum = editor.checksum(photo);
editor.invert(photo);
final thumbnail = editor.thumbnail(photo, 2).toBytes();
```

🟨 **TypeScript · Edit a Photo**

```ts
const editor = PhotoEditor.create();
const photo = PolyGlueData.copyOf(new Uint8Array([1, 2, 3, 250]));
const sum = editor.checksum(photo);
editor.invert(photo);
const thumbnail = editor.thumbnail(photo, 2).toBytes();
```

🐍 **Python · Edit a Photo**

```python
from polyglue_support.data import PolyGlueData
from shop.photo_editor import PhotoEditor

editor = PhotoEditor.create()
photo = PolyGlueData.copy(bytes([1, 2, 3, 250]))
total = editor.checksum(photo)
editor.invert(photo)
thumbnail = editor.thumbnail(photo, 2).to_bytes()
```

🟪 **C# · Edit a Photo**

```csharp
var editor = PhotoEditor.Create();
var photo = PolyGlueData.Copy([1, 2, 3, 250]);
var sum = editor.Checksum(photo);
editor.Invert(photo);
var thumbnail = editor.Thumbnail(photo, 2).ToArray();
```

C, C++, Swift and Objective-C lend their own bytes to a view. The other languages keep the bytes in a `PolyGlueData`, which the call lends without a copy. Creating a `PolyGlueData` from your bytes and reading them back are the only copies.

> ✍️ Changing bytes needs the only reference to them. After `thumbnail`, the photo and its thumbnail share bytes, so `invert` fails with `InvalidState` until the thumbnail is released.

### 🖌️ Receive Buffers in Your Implementation

Any language can implement an interface that takes buffers. Here each language brightens the photo it is lent and returns the first half of a shared one.

📄 **IDL · Describe a Photo Filter**

```idl
/// Changes photos. Any language can implement it.
interface PhotoFilter {
    brighten(photo: MutableDataView): void;
    crop(photo: DataRef): DataRef;
}
```

⚙️ **C · Implement the Photo Filter**

```c
static polyglue_status brighten(void *cookie, polyglue_mutable_bytes_view photo, polyglue_error_details **details) {
    for (uint64_t index = 0; index < photo.size; ++index) {
        photo.data[index] += 10;
    }

    return POLYGLUE_OK;
}

static polyglue_status crop(void *cookie, polyglue_token photo, polyglue_reply *reply, polyglue_error_details **details) {
    uint64_t size = 0;
    polyglue_token half = POLYGLUE_TOKEN_INIT;
    polyglue_status status = polyglue_data_size(photo, &size, details);

    if (status == POLYGLUE_OK) {
        status = polyglue_data_slice(photo, 0, size / 2, &half, details);
    }

    if (status == POLYGLUE_OK) {
        status = polyglue_submit(reply, &half, sizeof(half), details);
    }

    polyglue_data_clear(&half);
    return status;
}

static const shop_photo_filter_table filter_table = {brighten, crop};
```

🟦 **C++ · Implement the Photo Filter**

```cpp
class CppPhotoFilter final : public shop::PhotoFilter {
   public:
    void brighten(std::span<std::uint8_t> photo) override {
        for (auto& byte : photo) {
            byte = static_cast<std::uint8_t>(byte + 10);
        }
    }

    polyglue::DataRef crop(polyglue::DataRef photo) override { return photo.slice(0, photo.size() / 2); }
};
```

🍎 **Swift · Implement the Photo Filter**

```swift
final class SwiftPhotoFilter: PhotoFilter, Sendable {
    func brighten(photo: inout Data) throws {
        photo = Data(photo.map { $0 &+ 10 })
    }

    func crop(photo: PolyGlueData) throws -> PolyGlueData {
        try photo.slice(offset: 0, count: try photo.count() / 2)
    }
}
```

🅾️ **Objective-C · Implement the Photo Filter**

```objc
@interface ObjcPhotoFilter : NSObject <ShopPhotoFilter>
@end

@implementation ObjcPhotoFilter
- (BOOL)brighten:(NSMutableData *)photo error:(NSError **)error {
    uint8_t *bytes = photo.mutableBytes;

    for (NSUInteger index = 0; index < photo.length; index++) {
        bytes[index] += 10;
    }

    return YES;
}

- (PolyGlueData *)crop:(PolyGlueData *)photo error:(NSError **)error {
    return [photo sliceWithOffset:0 length:photo.length / 2 error:error];
}
@end
```

🤖 **Kotlin · Implement the Photo Filter**

```kotlin
class KotlinPhotoFilter : PhotoFilter {
    override fun brighten(photo: PolyGlueData) {
        photo.write(photo.toByteArray().map { (it + 10).toByte() }.toByteArray())
    }

    override fun crop(photo: PolyGlueData): PolyGlueData = photo.slice(0, photo.size / 2)
}
```

☕ **Java · Implement the Photo Filter**

```java
final class JavaPhotoFilter implements PhotoFilter {
    @Override
    public void brighten(PolyGlueData photo) {
        byte[] bytes = photo.toByteArray();

        for (int index = 0; index < bytes.length; index++) {
            bytes[index] += 10;
        }

        photo.write(bytes);
    }

    @Override
    public PolyGlueData crop(PolyGlueData photo) {
        return photo.slice(0, photo.getSize() / 2);
    }
}
```

🎯 **Dart · Implement the Photo Filter**

```dart
final class DartPhotoFilter implements PhotoFilter {
  @override
  void brighten(PolyGlueData photo) => photo.write(Uint8List.fromList([for (final byte in photo.toBytes()) byte + 10]));

  @override
  PolyGlueData crop(PolyGlueData photo) => photo.slice(0, photo.size ~/ 2);
}
```

🟨 **TypeScript · Implement the Photo Filter**

```ts
class WebPhotoFilter implements PhotoFilter {
    brighten(photo: PolyGlueData): void {
        photo.write(photo.toBytes().map((byte) => byte + 10));
    }

    crop(photo: PolyGlueData): PolyGlueData {
        return photo.slice(0, Math.floor(photo.size / 2));
    }
}
```

🐍 **Python · Implement the Photo Filter**

```python
from polyglue_support.data import PolyGlueData
from shop.photo_filter import PhotoFilter


class PythonPhotoFilter(PhotoFilter):
    def brighten(self, photo: PolyGlueData) -> None:
        photo.write(bytes((byte + 10) % 256 for byte in photo.to_bytes()))

    def crop(self, photo: PolyGlueData) -> PolyGlueData:
        return photo.slice(0, photo.size // 2)
```

🟪 **C# · Implement the Photo Filter**

```csharp
public sealed class CSharpPhotoFilter : PhotoFilter
{
    public void Brighten(PolyGlueData photo) => photo.Write(photo.ToArray().Select(value => (byte)(value + 10)).ToArray());

    public PolyGlueData Crop(PolyGlueData photo) => photo.Slice(0, photo.Size / 2);
}
```

A view lives only during its call. A `PolyGlueData` you keep from a view fails with `StaleHandle` afterwards, and one from a `DataRef` is yours to keep. In C, keep it with `polyglue_data_retain`.

## 🪶 Weak References

A `WeakRef<T>` names an implementation without keeping it alive. Use it when one object must find another without owning it, such as a checkout that remembers the last cart. Locking it returns the implementation while some owner still holds it, and nothing after the last owner has gone. A weak reference crosses in both directions, also inside values, async operations and streams.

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
shop_checkout_remember(checkout, weak, NULL);
shop_checkout_recall(checkout, &remembered, NULL);
polyglue_weak_upgrade(remembered, &owner, &present, NULL);

if (present) {
    polyglue_provider_release(owner, NULL);
}

polyglue_weak_release(remembered, NULL);
polyglue_weak_release(weak, NULL);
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
PolyGlueWeakRef<ShopCart *> *weak = [[PolyGlueWeakRef alloc] initWithObject:cart error:&error];
[checkout remember:weak error:&error];
ShopCart *remembered = [[checkout recallWithError:&error] lockWithError:&error];
```

🤖 **Kotlin · Remember a Cart**

```kotlin
val checkout = Checkout.create()
checkout.remember(PolyGlueWeakRef(cart))
val items = checkout.recall().lock()?.count()
```

☕ **Java · Remember a Cart**

```java
Checkout checkout = Checkout.create();
checkout.remember(new PolyGlueWeakRef<>(cart));
Cart remembered = checkout.recall().lock();
```

🎯 **Dart · Remember a Cart**

```dart
final checkout = Checkout.create();
checkout.remember(PolyGlueWeakRef(cart));
final items = checkout.recall().lock()?.count();
```

🟨 **TypeScript · Remember a Cart**

```ts
const checkout = Checkout.create();
checkout.remember(new PolyGlueWeakRef(cart));
const items = checkout.recall().lock()?.count();
```

🐍 **Python · Remember a Cart**

```python
checkout = Checkout.create()
checkout.remember(PolyGlueWeakRef(cart))
remembered = checkout.recall().lock()
```

🟪 **C# · Remember a Cart**

```csharp
var checkout = Checkout.Create();
checkout.Remember(new PolyGlueWeakRef<Cart>(cart));
var items = checkout.Recall().Lock()?.Count();
```

Only a reference that another language implements can be weakened, such as the cart C++ created. Weakening an object of the calling language fails with an invalid argument, or with a `TypeError` in JavaScript, because it has no native owner. The object a lock returns is a strong reference, so the cart stays alive until it is released. The weak reference has its own release, `polyglue_weak_release` in C, `Dispose()` in C# and `release()` in the other garbage-collected languages, which frees the weak ticket at once and never affects the cart. Garbage-collected languages also release it when the collector frees it.

Dart locks a `WeakRef` to any interface. A weak reference to a Dart implementation locks to the same Dart object. Every language passes weak references directly and inside records, optional values, lists, map values and results, also when a record field holds the list, map or result, in synchronous and async operations and in streams.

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
shop_aisle_ref aisle = POLYGLUE_TOKEN_INIT;
polyglue_bytes_view label;
polyglue_token owner = POLYGLUE_TOKEN_INIT;
shop_aisle_create(&aisle, NULL);

if (shop_aisle_label_at(aisle, 3, &label, &owner, NULL) == POLYGLUE_OK) {
    printf("%.*s\n", (int)label.size, (const char *)label.data);
}

polyglue_value_clear(&owner);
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
shop_shelf_ref shelf = POLYGLUE_TOKEN_INIT;
polyglue_bytes_view name;
polyglue_token owner = POLYGLUE_TOKEN_INIT;
int32_t price = 0;
shop_shelf_create(&shelf, NULL);

if (shop_shelf_find_int32(shelf, 7, &name, &owner, NULL) == POLYGLUE_OK) {
    printf("%.*s\n", (int)name.size, (const char *)name.data);
}

shop_shelf_find_string(shelf, polyglue_text("Rice"), &price, NULL);
polyglue_value_clear(&owner);
polyglue_provider_release(shelf, NULL);
```

A C implementation fills the table members `findInt32` and `findString`, and an overload without parameters ends in `_void`.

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

Kotlin, Java and C# fail generation when two overloads would get the same parameter types in that language, such as `list<int32>` and `list<string>` on the JVM, or `string` and `optional<string>` on the JVM and in C#. A derived interface can overload an operation it inherits. The inherited operation keeps its name, and only the new one needs a name in the languages without overloads.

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

Each language marks the generated declaration with its own deprecation, and code that still uses it gets the usual warning of the language. C and Objective-C carry the mark only in the documentation comment, so their compilers print no warning. Swift also prints the warning when it compiles the generated file, because that file uses the declaration itself.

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
    std::string title;
};
```

🍎 **Swift · See the Deprecated Record**

```swift
/// An old product kept for orders saved by earlier versions.
@available(*, deprecated, message: "Use Product")
public struct LegacyProduct: Hashable, Sendable {
    public var title: String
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
/** An old product kept for orders saved by earlier versions. */
@Deprecated("Use Product")
data class LegacyProduct(
    val title: String,
)
```

☕ **Java · See the Deprecated Record**

```java
/**
 * An old product kept for orders saved by earlier versions.
 * @deprecated Use Product
 */
@java.lang.Deprecated
public record LegacyProduct(String title) {}
```

🎯 **Dart · See the Deprecated Record**

```dart
/// An old product kept for orders saved by earlier versions.
@Deprecated('Use Product')
final class LegacyProduct extends DataClass {
```

🟨 **TypeScript · See the Deprecated Record**

```ts
/**
 * An old product kept for orders saved by earlier versions.
 * @deprecated Use Product
 */
export class LegacyProduct extends DataClass {
    constructor(title: string);
    readonly title: string;
}
```

🐍 **Python · See the Deprecated Record**

```python
# An old product kept for orders saved by earlier versions.
@deprecated("Use Product")
@dataclass(frozen=True, slots=True)
class LegacyProduct:
    title: str
```

Python records the message in `__deprecated__`, as PEP 702 does, and creating a `LegacyProduct` raises a `DeprecationWarning`.

🟪 **C# · See the Deprecated Record**

```csharp
/// <summary>An old product kept for orders saved by earlier versions.</summary>
[Obsolete("Use Product")]
public sealed record LegacyProduct(string Title);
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

One `import` can take several names. An import counts for its own file only.

📄 **IDL · Import Several Names at Once**

```idl
import shop.{Category, Tags};

record ReviewFilter {
    category: Category;
    tags: Tags;
    text: string;
}
```

`import shop.Product as Item;` gives the type another name in this file. `import shop as store;` names the whole module, so its types are `store.Product` and `store.Category`.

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

The generated code of `reviews` includes the headers of `shop`, such as `<shop/Product.hpp>`, so add both modules to the app binary. [CMake](build-integration.md#-cmake) shows it for any number of modules.

JavaScript imports the script of the other module by its relative path. When you publish a module as a package, name the package in the YAML of that module, and the other modules import it by that name:

📄 **YAML · Import the Shop as a Package** (`shop/module.yaml`)

```yaml
targets:
  wasm:
    module: "@shop/catalog"
```

[Several Modules](configuration.md#-several-modules) describes the `dependencies` block and the project file that generates both modules at once.

Each language refers to the imported types through the other module's own namespace, package or Swift module.

🟦 **C++ · Implement the Reviews**

```cpp
#include <memory>
#include <reviews/ProductReviews.hpp>
#include <shop/Product.hpp>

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
#include <reviews/product-reviews.h>
#include <shop/category.h>
#include <shop/product.h>
#include <shop/tags.h>

static int32_t rate_coffee(void) {
    reviews_product_reviews_ref reviews = POLYGLUE_TOKEN_INIT;

    if (reviews_product_reviews_create(&reviews, NULL) != POLYGLUE_OK) {
        return -1;
    }

    const shop_product coffee = {polyglue_text("Coffee"), 1299, SHOP_CATEGORY_GROCERY, SHOP_TAGS_ON_SALE, NULL};
    int32_t stars = 0;
    const polyglue_status status = reviews_product_reviews_rate(reviews, coffee, &stars, NULL);
    polyglue_provider_release(reviews, NULL);
    return status == POLYGLUE_OK ? stars : -1;
}
```

🟦 **C++ · Rate a Product of the Shop**

```cpp
#include <reviews/ProductReviews.hpp>
#include <shop/Category.hpp>
#include <shop/Product.hpp>
#include <shop/Tags.hpp>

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
#import "reviews-product-reviews.h"
#import "shop-product.h"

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
import { PolyGlue } from "./generated/support/wasm/polyglue.mjs";
import { ProductReviews } from "./reviews/generated/js/reviews.mjs";
import { Category, Product, Tags } from "./shop/generated/js/shop.mjs";

await PolyGlue.load();
const reviews = ProductReviews.create();
const stars = reviews.rate(new Product("Coffee", 1299, Category.Grocery, Tags.OnSale));
```

🐍 **Python · Rate a Product of the Shop**

```python
from reviews.product_reviews import ProductReviews
from shop.category import Category
from shop.product import Product
from shop.tags import Tags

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
- 🏷️ [Annotations](annotations.md) lists every annotation.
- 🔄 [External Types](external-types.md) keeps types your app already has, such as a map marker.
- 🔌 [Call Code Across Languages](cross-layer-calls.md) covers service slots and implementations created on first use.
- ⚙️ [Configuration](configuration.md) lists every `module.yaml` setting.
- 📚 Language guides: [C](languages/c.md), [C++](languages/cpp.md), [Swift](languages/swift.md), [Objective-C](languages/objective-c.md), [Kotlin](languages/kotlin.md), [Java](languages/java.md), [Dart](languages/dart.md), [JavaScript](languages/javascript.md), [Python](languages/python.md) and [C#](languages/csharp.md).
