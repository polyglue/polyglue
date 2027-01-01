# 🚀 Getting Started

This guide builds a small shop. C++ implements a cart and a product catalog. C, C++, Swift, Objective-C, Kotlin, Java, Dart, JavaScript, TypeScript, Python and C# create the cart, share it and fetch products from the catalog.

You will:

1. 📥 Install the `polyglue` command.
2. 📄 Describe the shop in IDL.
3. ⚙️ Configure the modules in YAML.
4. ✨ Generate the code.
5. 🟦 Implement the shop in C++.
6. 🔨 Build the app binary.
7. 📞 Call the shop from every language.

## 🗺️ Contents

- [🧩 What PolyGlue Does](#-what-polyglue-does)
- [📥 Step 1: Install PolyGlue](#-step-1-install-polyglue)
- [📄 Step 2: Describe the Shop](#-step-2-describe-the-shop)
- [⚙️ Step 3: Configure the Modules](#-step-3-configure-the-modules)
- [✨ Step 4: Generate the Code](#-step-4-generate-the-code)
- [🟦 Step 5: Implement the Shop in C++](#-step-5-implement-the-shop-in-c)
- [🔨 Step 6: Build the App Binary](#-step-6-build-the-app-binary)
- [📞 Step 7: Call the Shop From Every Language](#-step-7-call-the-shop-from-every-language)
- [🧹 Release Native Objects](#-release-native-objects)
- [🪄 Implement an Interface in Another Language](#-implement-an-interface-in-another-language)
- [📚 Next Steps](#-next-steps)

## 🧩 What PolyGlue Does

You describe your types and interfaces once, in IDL files. PolyGlue writes the code that lets every language call them inside one app. A Swift or Kotlin developer sees an ordinary class. They never see the bridge.

PolyGlue only writes source code. You compile it with your usual tools, such as CMake, Xcode, Gradle, pub, npm or dotnet.

## 📥 Step 1: Install PolyGlue

PolyGlue needs Python 3.12 or newer and [uv](https://docs.astral.sh/uv/).

💻 **Shell · Install the Command**

```bash
uv tool install polyglue
polyglue --version
```

## 📄 Step 2: Describe the Shop

Create a folder for your app. It holds two modules: `shop` with the cart, and `catalog` with the product catalog.

📁 **Files · The Shop App**

```text
shop-app/
  polyglue.yaml
  shop/
    shop.idl
    module.yaml
  catalog/
    catalog.idl
    module.yaml
  native/
    cart.cpp
    product-catalog.cpp
    CMakeLists.txt
```

A `record` is a plain value that is copied between languages. An `interface` is an object that lives in one language and is called from the others. `+cpp` says that C++ implements it. A `static` operation is a function on the type, not on an object. Here `create()` makes a new cart, and `shared()` returns the one cart the whole app shares.

📄 **IDL · Describe the Cart** (`shop/shop.idl`)

```idl
/// A product the shop sells.
record Product {
    id: string;
    name: string;
    priceCents: int64;
}

/// A shopping cart, implemented in C++ and used from every language.
interface Cart +cpp {
    static create(): Cart;
    static shared(): Cart;
    add(product: Product, quantity: int32): void;
    count(): int32;
    totalCents(): int64;
}
```

An `async` operation returns at once and delivers its result later, so a slow call, such as an HTTP request, never blocks the caller.

📄 **IDL · Describe the Product Catalog** (`catalog/catalog.idl`)

```idl
/// The details of a product, as a web service returns them.
record ProductDetails {
    id: string;
    name: string;
    priceCents: int64;
}

/// Fetches products from the shop's web service, implemented in C++.
interface ProductCatalog +cpp {
    static shared(): ProductCatalog;
    async fetch(id: string): ProductDetails;
}
```

The [IDL feature guide](idl-feature-guide.md) explains every type and keyword, and [Annotations](annotations.md) lists every annotation.

## ⚙️ Step 3: Configure the Modules

Each module has a `module.yaml`. It names the module, lists its IDL files and lists the languages to generate. Every setting has a default, so most targets need no settings.

📄 **YAML · Configure the Shop Module** (`shop/module.yaml`)

```yaml
module:
  name: shop
sources: [shop.idl]
targets:
  c: {}
  cpp:
    namespace: shop
  swift: {}
  objc: {}
  kotlin:
    package: com.example.shop.kotlin
    model_source: kotlin
  java:
    package: com.example.shop
  dart: {}
  wasm: {}
  python: {}
  csharp: {}
```

📄 **YAML · Configure the Catalog Module** (`catalog/module.yaml`)

```yaml
module:
  name: catalog
sources: [catalog.idl]
targets:
  c: {}
  cpp:
    namespace: catalog
  swift: {}
  objc: {}
  kotlin:
    package: com.example.catalog.kotlin
    model_source: kotlin
  java:
    package: com.example.catalog
  dart: {}
  wasm: {}
  python: {}
  csharp: {}
```

Kotlin and Java need different packages. With `model_source: kotlin`, the Kotlin code declares its own records, so a Kotlin app does not need the Java files. [Share Models With Java](languages/kotlin.md#-share-models-with-java) shows how both share one set of records.

The project file lists both modules and names the app. The app name gives the app binary its name, `shop`.

📄 **YAML · List the Modules** (`polyglue.yaml`)

```yaml
project:
  name: shop
modules:
  - shop/module.yaml
  - catalog/module.yaml
```

This guide lists every language. Your app keeps only the targets it needs. For example, an Android app picks `kotlin` or `java`. [Configuration](configuration.md) lists every setting.

## ✨ Step 4: Generate the Code

Run both commands in the `shop-app` folder. Without `--config`, they read `polyglue.yaml`.

💻 **Shell · Write the Support and the Code**

```bash
polyglue support
polyglue generate
```

`polyglue support` copies the PolyGlue support library into `generated/support`. Run it once, and again after you update PolyGlue or add a language. `polyglue generate` writes the code. Run it after every change of the IDL. Never edit the generated files.

Each module gets a `generated` folder with one folder per language:

📁 **Files · The Generated Code and the Support**

```text
shop-app/
  generated/support/        The support library, one copy for the app
  shop/generated/
    c/shop/                 cart.h and product.h
    cpp/shop/               Cart.hpp and Product.hpp
    bridge/                 Internal C++ code behind the languages
    java/  kotlin/  objc/  swift/  js/  dart/  python/  csharp/
  catalog/generated/
    ...
```

Every record and interface has its own header, `shop/Cart.hpp` in C++ and `shop/cart.h` in C. Your code includes the ones it uses. The `bridge` folder holds internal code that connects your classes to every other language. It compiles with your app, and you never open it.

PolyGlue writes only code, and no file for CMake, Gradle or Xcode. The next steps show the build of this app, and [Build the Generated Code](build-integration.md) explains the build of each platform. [What Generate Writes](configuration.md#-what-generate-writes) describes every folder.

## 🟦 Step 5: Implement the Shop in C++

Write a class that extends the generated `shop::Cart`. Then define the two static operations. `create()` returns a new cart. `shared()` keeps one cart in a function-local static, which C++ creates once and safely, even when several threads call it at the same time. The cart itself guards its totals with a mutex, because any language may call it from any thread.

🟦 **C++ · Implement the Cart** (`native/cart.cpp`)

```cpp
#include <memory>
#include <mutex>
#include <shop/Cart.hpp>
#include <shop/Product.hpp>

namespace shop {

class CppCart final : public Cart {
   public:
    void add(Product product, int32_t quantity) override {
        const std::lock_guard lock(mutex);
        storedCount += quantity;
        storedTotalCents += product.priceCents * quantity;
    }

    int32_t count() override {
        const std::lock_guard lock(mutex);
        return storedCount;
    }

    int64_t totalCents() override {
        const std::lock_guard lock(mutex);
        return storedTotalCents;
    }

   private:
    std::mutex mutex;
    int32_t storedCount = 0;
    int64_t storedTotalCents = 0;
};

std::shared_ptr<Cart> Cart::create() {
    return std::make_shared<CppCart>();
}

std::shared_ptr<Cart> Cart::shared() {
    static const auto instance = std::make_shared<CppCart>();
    return instance;
}

}  // namespace shop
```

An async operation gets a `polyglue::Completion`. Complete it once, now or later, from any thread. PolyGlue never creates a thread for you, so your HTTP library does the waiting.

🟦 **C++ · Implement the Product Catalog** (`native/product-catalog.cpp`)

```cpp
#include <catalog/ProductCatalog.hpp>
#include <catalog/ProductDetails.hpp>
#include <memory>
#include <string>
#include <utility>

namespace catalog {

class CppProductCatalog final : public ProductCatalog {
   public:
    void fetch(std::string id, polyglue::Completion<ProductDetails> completion) override {
        // A real app sends an HTTP request here and completes when the response arrives.
        completion.complete(ProductDetails{std::move(id), "Apple", 120});
    }
};

std::shared_ptr<ProductCatalog> ProductCatalog::shared() {
    static const auto instance = std::make_shared<CppProductCatalog>();
    return instance;
}

}  // namespace catalog
```

To report a failure instead, call `completion.fail(polyglue::Status::ProviderFailed)`.

## 🔨 Step 6: Build the App Binary

Every module of your app compiles into one native library, the app binary. It holds your C++ code, the generated C++ code of every module and the PolyGlue support. Its name comes from the project: `shop`.

| Platform | App Binary |
| --- | --- |
| Android and Linux | `libshop.so` |
| macOS | `libshop.dylib` |
| Windows | `shop.dll` |
| Dart on iOS and macOS | `shop.framework` |
| Python | The `shop` extension module |
| Web | `native/shop.wasm` and its loader `native/shop.mjs` |

A Kotlin or Java app loads the binary itself, once, before the first call to generated code:

🤖 **Kotlin · Load the Shop**

```kotlin
System.loadLibrary("shop")
```

☕ **Java · Load the Shop**

```java
System.loadLibrary("shop");
```

On Android, a good place is the `Application` class, as [Load the Library](languages/kotlin.md#-load-the-library) shows. Dart, Python and C# open the binary on the first call, and when the file is missing, that call fails with `MissingBinary` and names the file. See [The App Binary](configuration.md#-the-app-binary).

The support folder has a CMake function, `polyglue_add_module`. It adds the generated code of one module to your target, with its header folders and the support it needs. Name the languages the binary serves after `LANGUAGES`: `cpp` for your C++ code, and the language of the app, such as `kotlin`, `java`, `dart` or `csharp`.

🔨 **CMake · Build the App Binary** (`native/CMakeLists.txt`)

```cmake
cmake_minimum_required(VERSION 3.25)
project(shop LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(APP_LANGUAGE "kotlin" CACHE STRING "The language of the app that opens this binary")
include(../generated/support/cmake/polyglue.cmake)

add_library(shop SHARED cart.cpp product-catalog.cpp)
polyglue_add_module(shop ../shop/generated LANGUAGES cpp ${APP_LANGUAGE})
polyglue_add_module(shop ../catalog/generated LANGUAGES cpp ${APP_LANGUAGE})

if(APPLE AND APP_LANGUAGE STREQUAL "dart")
    set_target_properties(shop PROPERTIES FRAMEWORK TRUE MACOSX_FRAMEWORK_IDENTIFIER com.example.shop)
endif()
```

`APP_LANGUAGE` is a setting of this file only, so one file builds the binary of each language here.

💻 **Shell · Build the Java App Binary**

```bash
cmake -S native -B build/java -DAPP_LANGUAGE=java -DCMAKE_BUILD_TYPE=Release
cmake --build build/java --parallel
```

Python builds its app binary as an extension module.

🔨 **CMake · Build the Python App Binary**

```cmake
find_package(Python3 3.12 REQUIRED COMPONENTS Interpreter Development.Module)
include(../generated/support/cmake/polyglue.cmake)

Python3_add_library(shop MODULE WITH_SOABI cart.cpp product-catalog.cpp)
polyglue_add_module(shop ../shop/generated LANGUAGES cpp python)
polyglue_add_module(shop ../catalog/generated LANGUAGES cpp python)
```

The web builds one WebAssembly module with [Emscripten](https://emscripten.org). Configure it with `emcmake cmake`.

🔨 **CMake · Build the Web App Binary**

```cmake
include(../generated/support/cmake/polyglue.cmake)

add_executable(shop cart.cpp product-catalog.cpp)
polyglue_add_module(shop ../shop/generated LANGUAGES cpp js)
polyglue_add_module(shop ../catalog/generated LANGUAGES cpp js)
target_link_options(shop PRIVATE --no-entry -sMODULARIZE -sEXPORT_ES6 -sENVIRONMENT=web,node -sALLOW_MEMORY_GROWTH -sEXPORTED_FUNCTIONS=_malloc,_free -sEXPORTED_RUNTIME_METHODS=HEAPU8)
set_target_properties(shop PROPERTIES SUFFIX ".mjs" RUNTIME_OUTPUT_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}/../generated/native")
```

The last line writes the binary and its loader into the `native` folder next to the support folder, where `PolyGlue.load()` looks for them.

C, C++, Swift and Objective-C link the C++ code straight into the app. Build it as a static library, and link it with your app.

🔨 **CMake · Link the Shop Into a C or C++ App**

```cmake
include(../generated/support/cmake/polyglue.cmake)

add_library(shop-core STATIC cart.cpp product-catalog.cpp)
polyglue_add_module(shop-core ../shop/generated LANGUAGES cpp c)
polyglue_add_module(shop-core ../catalog/generated LANGUAGES cpp c)

add_executable(shop-app main.cpp)
target_link_libraries(shop-app PRIVATE shop-core)
```

The app gets the header folders of both modules from `shop-core`. An app in C++ alone needs only `cpp`. Write `swift` or `objc` in place of `c` for an app in Swift or Objective-C.

Your app also compiles the code of its own language. [Build the Generated Code](build-integration.md) has the complete build of [Android](build-integration.md#-android), a [JVM app](build-integration.md#-jvm), a [Swift package or Xcode](build-integration.md#-swift-package-and-xcode), [Objective-C](build-integration.md#-objective-c), [.NET](build-integration.md#-net), [Python](build-integration.md#-python), [Dart and Flutter](build-integration.md#-dart-and-flutter) and the [web](build-integration.md#-javascript-and-dart-web).

## 📞 Step 7: Call the Shop From Every Language

No language knows that the shop is written in C++. Each one calls an ordinary class with its own types and naming style. A failed call reports a PolyGlue error in that language's usual way: an exception, a thrown Swift error, an `NSError` or a status code in C.

### 🛒 Create and Share a Cart

Every language gets the shared cart, adds three apples and reads the totals. Then it creates a second, empty cart.

C has no classes, exceptions or garbage collector, so the C code uses three small types:

- 🚦 `polyglue_status` is what every call returns. `POLYGLUE_OK` means it worked, and any other value says what failed.
- 📝 `polyglue_error_details` is an optional last argument that receives the reason for a failure. Pass `NULL` when the status is enough.
- 🎫 `polyglue_token` stands for an object that lives in C++, such as the cart. Start it empty with `POLYGLUE_TOKEN_INIT`, let a call fill it in, and release it with `polyglue_provider_release` when you are done.

Each interface has its own name for the token, such as `shop_cart_ref`. The [IDL feature guide](idl-feature-guide.md#-c-basics-status-error-details-and-tokens) explains all three with an example.

⚙️ **C · Use the Shared Cart**

```c
#include <inttypes.h>
#include <shop/cart.h>
#include <shop/product.h>
#include <stdio.h>

int main(void) {
    shop_cart_ref cart = POLYGLUE_TOKEN_INIT;

    if (shop_cart_shared(&cart, NULL) != POLYGLUE_OK) {
        return 1;
    }

    const shop_product apple = {polyglue_text("apple"), polyglue_text("Apple"), 120};
    shop_cart_add(cart, apple, 3, NULL);

    int32_t count = 0;
    int64_t totalCents = 0;
    shop_cart_count(cart, &count, NULL);
    shop_cart_total_cents(cart, &totalCents, NULL);
    printf("%" PRId32 " items, %" PRId64 " cents\n", count, totalCents);

    shop_cart_ref other = POLYGLUE_TOKEN_INIT;

    if (shop_cart_create(&other, NULL) == POLYGLUE_OK) {
        shop_cart_count(other, &count, NULL);
        printf("%" PRId32 " items in a new cart\n", count);
        polyglue_provider_release(other, NULL);
    }

    polyglue_provider_release(cart, NULL);
    return 0;
}
```

🟦 **C++ · Use the Shared Cart**

```cpp
const auto cart = shop::Cart::shared();
cart->add({"apple", "Apple", 120}, 3);
std::cout << cart->count() << " items, " << cart->totalCents() << " cents\n";

const auto other = shop::Cart::create();
std::cout << other->count() << " items in a new cart\n";
```

🍎 **Swift · Use the Shared Cart**

```swift
import Shop

let cart = try Cart.shared()
try cart.add(product: Product(id: "apple", name: "Apple", priceCents: 120), quantity: 3)
print("\(try cart.count()) items, \(try cart.totalCents()) cents")

let other = try Cart.create()
print("\(try other.count()) items in a new cart")
```

🅾️ **Objective-C · Use the Shared Cart**

```objc
#import "shop-cart.h"
#import "shop-product.h"

NSError *error = nil;
ShopCart *cart = [ShopCart sharedWithError:&error];
ShopProduct *apple = [[ShopProduct alloc] initWithId:@"apple" name:@"Apple" priceCents:120];
[cart add:apple quantity:3 error:&error];

int32_t count = 0;
int64_t totalCents = 0;
[cart countWithResult:&count error:&error];
[cart totalCentsWithResult:&totalCents error:&error];
NSLog(@"%d items, %lld cents", count, totalCents);

ShopCart *other = [ShopCart createWithError:&error];
[other countWithResult:&count error:&error];
NSLog(@"%d items in a new cart", count);
```

🤖 **Kotlin · Use the Shared Cart**

```kotlin
import com.example.shop.kotlin.Cart
import com.example.shop.kotlin.Product

val cart = Cart.shared()
cart.add(Product("apple", "Apple", 120), 3)
println("${cart.count()} items, ${cart.totalCents()} cents")

val other = Cart.create()
println("${other.count()} items in a new cart")
```

☕ **Java · Use the Shared Cart**

```java
import com.example.shop.Cart;
import com.example.shop.Product;

Cart cart = Cart.shared();
cart.add(new Product("apple", "Apple", 120), 3);
System.out.println(cart.count() + " items, " + cart.totalCents() + " cents");

Cart other = Cart.create();
System.out.println(other.count() + " items in a new cart");
```

🎯 **Dart · Use the Shared Cart**

```dart
import 'package:shop/shop.dart';

final cart = Cart.shared();
cart.add(Product('apple', 'Apple', BigInt.from(120)), 3);
print('${cart.count()} items, ${cart.totalCents()} cents');

final other = Cart.create();
print('${other.count()} items in a new cart');
```

When an isolate is done with PolyGlue, call `await PolyGlue.close()`. On Dart Web, call `await PolyGlue.load()` once when the app starts, before the first call.

The app uses both generated packages. They share the `polyglue_support` package of the support folder and already point to it, so the app lists only the packages it imports.

🎯 **YAML · Add the Packages** (`pubspec.yaml`)

```yaml
dependencies:
  shop:
    path: ../shop/generated/dart
  catalog:
    path: ../catalog/generated/dart
```

On the web, call `await PolyGlue.load()` once when the app starts. It loads `generated/native/shop.wasm`, next to the support folder. You can pass another location, show progress while it loads and handle a failure. A call before the load fails with `NotReady`.

🟨 **JavaScript / TypeScript · Use the Shared Cart**

```ts
import { PolyGlue } from "./generated/support/wasm/polyglue.mjs";
import { Cart, Product } from "./shop/generated/js/shop.mjs";

await PolyGlue.load();

const cart = Cart.shared();
cart.add(new Product("apple", "Apple", 120n), 3);
console.log(`${cart.count()} items, ${cart.totalCents()} cents`);

const other = Cart.create();
console.log(`${other.count()} items in a new cart`);
```

🐍 **Python · Use the Shared Cart**

```python
from shop.cart import Cart
from shop.product import Product

cart = Cart.shared()
cart.add(Product(id="apple", name="Apple", price_cents=120), 3)
print(f"{cart.count()} items, {cart.total_cents()} cents")

other = Cart.create()
print(f"{other.count()} items in a new cart")
```

🟪 **C# · Use the Shared Cart**

```csharp
using Shop;

var cart = Cart.Shared();
cart.Add(new Product("apple", "Apple", 120), 3);
Console.WriteLine($"{cart.Count()} items, {cart.TotalCents()} cents");

var other = Cart.Create();
Console.WriteLine($"{other.Count()} items in a new cart");
```

Every language prints the same lines, and `NSLog` adds the time in front of each one:

📄 **Output · The Cart Totals**

```text
3 items, 360 cents
0 items in a new cart
```

### 🌐 Fetch a Product

Every language fetches a product from the catalog without blocking its own thread. Each one uses its own async style.

C starts the call with the process runtime and passes a function that runs once when the result arrives. The function owns the result and clears it.

⚙️ **C · Fetch a Product**

```c
#include <catalog/product-catalog.h>
#include <catalog/product-details.h>
#include <inttypes.h>
#include <polyglue/error-details.h>
#include <stdio.h>
#include <stdlib.h>

static void fetched(void *data) {
    const polyglue_token operation = *(const polyglue_token *)data;
    catalog_product_details product;
    polyglue_token owner = POLYGLUE_TOKEN_INIT;
    polyglue_error_details *details = NULL;

    if (polyglue_async_take(operation, &product, sizeof(product), &owner, &details) == POLYGLUE_OK) {
        printf("Fetched for %" PRId64 " cents\n", product.priceCents);
        polyglue_value_clear(&owner);
    } else {
        const polyglue_bytes_view message = polyglue_error_details_message(details);
        printf("Fetch failed: %.*s\n", (int)message.size, (const char *)message.data);
        polyglue_error_details_destroy(details);
    }

    polyglue_async_operation_release(operation, NULL);
}

int main(void) {
    catalog_product_catalog_ref productCatalog = POLYGLUE_TOKEN_INIT;
    polyglue_token *request = calloc(1, sizeof(*request));
    polyglue_notification wake = {request, fetched, free};

    catalog_product_catalog_shared(&productCatalog, NULL);
    catalog_product_catalog_fetch(productCatalog, polyglue_text("apple"), request, NULL);
    polyglue_async_watch(*request, &wake, NULL);
    polyglue_provider_release(productCatalog, NULL);
    return 0;
}
```

C++ gets a `polyglue::Future`. Call `get()` to wait, or `co_await` it in a [task](languages/cpp.md#-tasks).

🟦 **C++ · Fetch a Product**

```cpp
const auto details = catalog::ProductCatalog::shared()->fetch("apple").get();
std::cout << details.name << " costs " << details.priceCents << " cents\n";
```

🍎 **Swift · Fetch a Product**

```swift
import Catalog

let details = try await ProductCatalog.shared().fetch(id: "apple")
print("\(details.name) costs \(details.priceCents) cents")
```

🅾️ **Objective-C · Fetch a Product**

```objc
#import "catalog-product-catalog.h"
#import "catalog-product-details.h"

NSError *error = nil;
CatalogProductCatalog *productCatalog = [CatalogProductCatalog sharedWithError:&error];
[productCatalog fetch:@"apple" completion:^(CatalogProductDetails *details, NSError *fetchError) {
    if (details != nil) {
        NSLog(@"%@ costs %lld cents", details.name, details.priceCents);
    } else {
        NSLog(@"The fetch failed: %@", fetchError);
    }
}];
```

An async operation is a `suspend` function. Call it from a coroutine, such as `viewModelScope.launch` on Android.

🤖 **Kotlin · Fetch a Product**

```kotlin
import com.example.catalog.kotlin.ProductCatalog

suspend fun showApple() {
    val details = ProductCatalog.shared().fetch("apple")
    println("${details.name} costs ${details.priceCents} cents")
}
```

☕ **Java · Fetch a Product**

```java
import com.example.catalog.ProductCatalog;

ProductCatalog.shared().fetch("apple").thenAccept(details -> System.out.println(details.name() + " costs " + details.priceCents() + " cents"));
```

🎯 **Dart · Fetch a Product**

```dart
import 'package:catalog/catalog.dart';

final details = await ProductCatalog.shared().fetch('apple');
print('${details.name} costs ${details.priceCents} cents');
```

One `PolyGlue.load()` serves every module, because all of them share the app binary.

🟨 **JavaScript / TypeScript · Fetch a Product**

```ts
import { ProductCatalog } from "./catalog/generated/js/catalog.mjs";

const details = await ProductCatalog.shared().fetch("apple");
console.log(`${details.name} costs ${details.priceCents} cents`);
```

🐍 **Python · Fetch a Product**

```python
import asyncio

from catalog.product_catalog import ProductCatalog


async def main() -> None:
    details = await ProductCatalog.shared().fetch("apple")
    print(f"{details.name} costs {details.price_cents} cents")


asyncio.run(main())
```

An async operation is a coroutine, so Python awaits it inside a running event loop.

Only async operations get the `Async` suffix. Each one takes an optional `CancellationToken`.

🟪 **C# · Fetch a Product**

```csharp
using Catalog;

var details = await ProductCatalog.Shared().FetchAsync("apple");
Console.WriteLine($"{details.Name} costs {details.PriceCents} cents");
```

## 🧹 Release Native Objects

A cart lives in C++, and your language holds a reference to it. You do not need to free that reference. When your code stops using the cart, the garbage collector frees the reference, and PolyGlue releases the C++ object behind it. Swift and Objective-C release it when the last reference goes away, and C++ does the same with `std::shared_ptr`.

Sometimes an object holds something heavy, such as a camera, a file or a network connection. Then you may want to free it right now, not at some later moment. That is what `release()` does. It frees the native reference at once. Calling it again does nothing. A call through a released reference fails with a stale handle error, which C# reports as `ObjectDisposedException`. Call it only when timing matters. Most code never needs it.

C has no collector, so C code releases every reference it gets.

⚙️ **C · Release a Cart**

```c
polyglue_provider_release(cart, NULL);
```

🤖 **Kotlin · Release a Cart**

```kotlin
val cart = Cart.create()
PolyGlue.release(cart)
```

☕ **Java · Release a Cart**

```java
Cart cart = Cart.create();
PolyGlue.release(cart);
```

🎯 **Dart · Release a Cart**

```dart
final cart = Cart.create();
PolyGlue.release(cart);
```

🟨 **JavaScript / TypeScript · Release a Cart**

```ts
const cart = Cart.create();
PolyGlue.release(cart);
```

🐍 **Python · Release a Cart**

```python
cart = Cart.create()
cart.release()
```

In C#, `Dispose()` does what `release()` does in the other languages, and in JavaScript and TypeScript `PolyGlue.release(cart)` does.

🟪 **C# · Release a Cart**

```csharp
var cart = Cart.Create();
cart.Dispose();
```

### 📦 Release a Cart When a Block Ends

Python and C# can also release an object for you. You open a block, use the object inside it, and the language releases the object as soon as the code leaves the block. That happens when the block ends normally, when the code returns from inside it, and when an error is thrown inside it. So the object is always freed right after its work, even when something goes wrong.

Use this form for an object you need only for a short task, such as a cart that adds a few products and prints its total. After the block, a call through the object fails: Python raises `PolyGlueError` with `STALE_HANDLE`, and C# throws `ObjectDisposedException`.

In Python, the `with` block releases the cart when the indented code ends.

🐍 **Python · Release a Cart When the Block Ends**

```python
with Cart.create() as cart:
    cart.add(Product(id="apple", name="Apple", price_cents=120), 3)
    print(f"{cart.count()} items, {cart.total_cents()} cents")
```

The `with` block does the same work as this code, which calls `release()` in a `finally` block that runs even after an error.

🐍 **Python · Release a Cart in a Finally Block**

```python
cart = Cart.create()

try:
    cart.add(Product(id="apple", name="Apple", price_cents=120), 3)
    print(f"{cart.count()} items, {cart.total_cents()} cents")
finally:
    cart.release()
```

C# has two forms. A `using` declaration releases the cart when the method or block that contains it ends.

🟪 **C# · Release a Cart When the Method Ends**

```csharp
using var cart = Cart.Create();
cart.Add(new Product("apple", "Apple", 120), 3);
Console.WriteLine($"{cart.Count()} items, {cart.TotalCents()} cents");
```

A `using` statement releases the cart at its closing brace, so the rest of the method runs after the cart is gone.

🟪 **C# · Release a Cart When the Braces End**

```csharp
using (var cart = Cart.Create())
{
    cart.Add(new Product("apple", "Apple", 120), 3);
    Console.WriteLine($"{cart.Count()} items, {cart.TotalCents()} cents");
}
```

Kotlin, Java, Dart and JavaScript have no block form for PolyGlue objects. Release the object in a `finally` block when an error may happen before that.

## 🪄 Implement an Interface in Another Language

In this guide, C++ implements everything. Any language can implement an interface too, and C++ or any other language calls it. Mark the interface with the implementing language and name the class. PolyGlue creates it on first use, so no setup code is needed.

📄 **IDL · Name the Kotlin Implementation**

```idl
/// Shows a message to the shopper. Kotlin implements it on Android.
@kotlin.implementation("com.example.app.AndroidNotifier")
interface Notifier +kotlin {
    show(message: string): void;
}
```

[Call Code Across Languages](cross-layer-calls.md#-create-an-implementation-on-first-use) shows the implementation and the call in every language.

## 📚 Next Steps

- 🔌 [Call Code Across Languages](cross-layer-calls.md): direct calls, async, service slots and implementations in every language.
- 📖 [IDL Feature Guide](idl-feature-guide.md): every type and keyword.
- 🏷️ [Annotations](annotations.md): every annotation.
- 🧱 [Build the Generated Code](build-integration.md): what goes into the build of each platform.
- ⚙️ [Configuration](configuration.md): every `module.yaml` and `polyglue.yaml` setting and the CLI.
- 🌍 Language guides: [C](languages/c.md), [C++](languages/cpp.md), [Swift](languages/swift.md), [Objective-C](languages/objective-c.md), [Kotlin](languages/kotlin.md), [Java](languages/java.md), [Dart](languages/dart.md), [JavaScript and TypeScript](languages/javascript.md), [Python](languages/python.md) and [C#](languages/csharp.md).
