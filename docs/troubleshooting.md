# 🧰 Troubleshooting

This page lists problems that show up when you build or run an app with PolyGlue, and how to fix each one. Errors the generator reports while it reads your IDL and YAML have their own page: [Diagnostics](diagnostics.md).

## 🗺️ Contents

- [🚫 The First Call Fails With MissingBinary](#-the-first-call-fails-with-missingbinary)
- [☕ Kotlin or Java Throws UnsatisfiedLinkError](#-kotlin-or-java-throws-unsatisfiedlinkerror)
- [🔗 Python Reports a Symbol Not Found](#-python-reports-a-symbol-not-found)
- [⏳ The Web Says PolyGlue Is Not Loaded](#-the-web-says-polyglue-is-not-loaded)
- [🔚 A Dart Program Never Ends](#-a-dart-program-never-ends)
- [🔤 A Name Is a Keyword in C or C++](#-a-name-is-a-keyword-in-c-or-c)
- [🧩 The Compiler Does Not Find a Generated Header](#-the-compiler-does-not-find-a-generated-header)
- [☕ Java and Kotlin Want the Same Package](#-java-and-kotlin-want-the-same-package)
- [🪟 Java on Windows Crashes in msvcp140.dll](#-java-on-windows-crashes-in-msvcp140dll)
- [🐧 A Flutter App on Linux Aborts on a C++ Exception](#-a-flutter-app-on-linux-aborts-on-a-c-exception)
- [🌐 A C++ Coroutine Aborts on the Web](#-a-c-coroutine-aborts-on-the-web)
- [🟪 A C# Type Matches Its Namespace](#-a-c-type-matches-its-namespace)

## 🚫 The First Call Fails With MissingBinary

C#, Python and Dart open the app binary on the first call. When the runtime cannot find the file, that call fails with `MissingBinary`, and the message names the file it looked for. [The App Binary](configuration.md#-the-app-binary) explains the file name on each platform.

Each runtime looks for the file in its own place:

| Language | Where the runtime looks |
| --- | --- |
| C# | The `native` folder next to the app, then the folder of the app's assembly, then the platform loader's search path. |
| Python | The folders in `sys.path`, because the app binary is an extension module. |
| Dart | The platform loader's search path: `PATH` on Windows, `LD_LIBRARY_PATH` on Linux and `DYLD_FRAMEWORK_PATH` or the app's `Frameworks` folder for the framework on macOS. |

C, C++, Swift and Objective-C link the C++ code into the app itself, so they never open a file at run time. A missing library shows up as a link error instead.

💻 **Shell · Run a Python App With the App Binary**

```bash
PYTHONPATH=generated/python:generated/support/python:build python app.py
```

💻 **Shell · Run a Dart App on macOS With the App Binary**

```bash
dart compile exe bin/app.dart -o build/app
DYLD_FRAMEWORK_PATH=build/native build/app
```

Compile the app first, as above. macOS ignores `DYLD_FRAMEWORK_PATH` for the `dart` command itself, so `dart run` does not find the framework.

In C#, copy the library next to the app's assembly. This project item copies it into the output folder on every build:

🟪 **C# · Copy the App Binary Next to the App**

```xml
<ItemGroup>
  <None Include="../native/libshop.dylib" CopyToOutputDirectory="PreserveNewest" Link="native/%(Filename)%(Extension)" />
</ItemGroup>
```

## ☕ Kotlin or Java Throws UnsatisfiedLinkError

A Kotlin or Java app loads its library itself, once, before the first call. [Load the Library](languages/kotlin.md#-load-the-library) shows where. The error has two causes, and its message tells them apart:

- 📦 **The app did not load the library.** The message names a method, such as `No implementation found for ...` on Android. Call `System.loadLibrary("shop")` before the first call to generated code.
- 🔎 **Java cannot find the file.** The message says `no shop in java.library.path`, or `library "libshop.so" not found` on Android. Use the name you built, without `lib` and without the ending. On a desktop JVM, add its folder to the library path. On Android, build the library for the architecture of the device.

💻 **Shell · Run a Java App With the App Binary**

```bash
java -Djava.library.path=build/native/lib -cp build/classes shop.App
```

## 🔗 Python Reports a Symbol Not Found

The app binary opens, but the message says a symbol was not found, such as `symbol not found in flat namespace '__ZN10repository4Auth6createEv'`. The name is a C++ function of your module, here `repository::Auth::create()`. The binary has the generated code that calls it, but no C++ file that defines it.

Implement each `static` operation of a `+cpp` interface, and compile that file into the app binary:

🧰 **CMake · Add Your C++ Code to the Python App Binary**

```cmake
Python3_add_library(accounts MODULE WITH_SOABI auth.cpp)
polyglue_add_module(accounts repository/generated LANGUAGES cpp python)
```

The same rule holds for the app binary of every other language.

## ⏳ The Web Says PolyGlue Is Not Loaded

On the web, a call before the app binary finished loading fails with `NotReady`, and the message says `PolyGlue is not loaded. Call await PolyGlue.load() before using the shop module`. Call `await PolyGlue.load()` once when the app starts, before the first call:

🟨 **JavaScript / TypeScript · Load PolyGlue Before the First Call**

```javascript
import { PolyGlue } from "./generated/support/wasm/polyglue.mjs";
import { Cart } from "./generated/js/shop.mjs";

await PolyGlue.load();
const cart = Cart.create();
```

🎯 **Dart · Load PolyGlue on Dart Web Before the First Call**

```dart
await PolyGlue.load();
final cart = Cart.create();
```

The [JavaScript guide](languages/javascript.md#-load-the-module) shows how to pass another location and handle a failed load.

## 🔚 A Dart Program Never Ends

A command-line Dart program prints its last line but keeps running. The isolate stays attached to the app binary until the program closes PolyGlue, so the Dart VM keeps waiting for native work. Call `await PolyGlue.close()` when the isolate is done, in a `finally` block so it also runs after a failure:

🎯 **Dart · Close PolyGlue When the Program Ends**

```dart
Future<void> main() async {
  try {
    final cart = Cart.create();
    print(await cart.total());
  } finally {
    await PolyGlue.close();
  }
}
```

A Flutter app does not need this, because its isolate ends with the app. The [Dart guide](languages/dart.md) explains what `close()` clears.

## 🔤 A Name Is a Keyword in C or C++

The generator stops with `NATIVE_NAME: Name cannot be emitted as a native identifier: delete`. The IDL name is a reserved word in C or C++, such as `delete`, `new` or `default`, or a macro of the C library, such as `errno` or `stdin`. Give the declaration another name for those languages, one annotation per line. Every other language keeps the IDL name:

📄 **IDL · Name the Delete Operation Remove in C and C++**

```idl
interface UserRepository +cpp {
    @c.name("remove")
    @cpp.name("remove")
    async delete(id: int64): bool;
}
```

C calls `repository_user_repository_remove`, C++ calls `remove`, Objective-C calls `delete:completion:` and C# calls `DeleteAsync`. Swift, Kotlin, Java, Dart, JavaScript and Python call `delete`. [Custom Names](idl-feature-guide.md#-custom-names) lists every name annotation.

## 🧩 The Compiler Does Not Find a Generated Header

The build stops with a message such as `'domain/User.hpp' file not found`. The code of a module includes the headers of the modules it imports, so the header folders of every module must be on the include path.

With CMake, add every module to the target, also the ones that others only import:

🧰 **CMake · Add Both Modules**

```cmake
polyglue_add_module(accounts domain/generated LANGUAGES cpp)
polyglue_add_module(accounts repository/generated LANGUAGES cpp)
```

In another build system, add `generated/cpp` of each module, and `generated/c` when you generate C or Swift. Never add the folder inside them. [What Goes Into Each Build](build-integration.md#-what-goes-into-each-build) lists every folder.

## ☕ Java and Kotlin Want the Same Package

The generator stops with `JVM_PACKAGE_CONFLICT: Java and Kotlin bindings would both declare their classes in accounts.domain`. When a module declares Java and Kotlin, Kotlin uses the record and enum classes of the Java bindings and puts its own classes in another package. Leave `targets.kotlin.package` out, and Kotlin uses the Java package followed by `.kotlin`:

📄 **YAML · Let Kotlin Use Its Own Package**

```yaml
targets:
  java:
    package: accounts.domain
  kotlin: {}
```

## 🪟 Java on Windows Crashes in msvcp140.dll

The JVM stops with `EXCEPTION_ACCESS_VIOLATION` and names `msvcp140.dll`, the C++ runtime. The JDK loads its own copy of that file first, and many JDKs bring a version older than 14.40. Code from a newer Visual Studio then crashes when it locks a `std::mutex`.

The PolyGlue support and every target that links it already build for the older runtime. Another C++ library in your app needs the same definition:

🧰 **CMake · Build a Library for the C++ Runtime of the JDK**

```cmake
target_compile_definitions(my_library PRIVATE _DISABLE_CONSTEXPR_MUTEX_CONSTRUCTOR)
```

You can also use a newer JDK, such as Corretto 17.0.21, which brings a current runtime.

## 🐧 A Flutter App on Linux Aborts on a C++ Exception

The app prints `terminate called after throwing an instance of` and stops, even when the C++ code catches the exception. The Flutter engine for Linux exports some of the functions that unwind the stack, and they take the place of the ones in `libgcc_s`. The C++ runtime then works with two different unwinders.

Add one line at the end of `linux/runner/CMakeLists.txt`. The program then loads `libgcc_s` before the engine:

🧰 **CMake · Load the Unwinder of GCC First**

```cmake
target_link_options(${BINARY_NAME} PRIVATE "LINKER:--push-state,--no-as-needed,-lgcc_s,--pop-state")
```

## 🌐 A C++ Coroutine Aborts on the Web

The page prints `Aborted()` or `RuntimeError: unreachable` when an async call fails, or the build stops with `unexpected catch`. The same C++ code works on every other platform. Emscripten 7.0.1 builds some coroutines wrongly when a `try` block with a `co_await` sits inside a loop, which is an [open problem of LLVM](https://github.com/llvm/llvm-project/issues/226735).

Move the `try` block to a [task](languages/cpp.md#-tasks) of its own, without a loop, and await that task inside the loop:

🟦 **C++ · Try One Delivery in a Task of Its Own**

```cpp
#include <functional>
#include <polyglue/runtime-error.hpp>
#include <polyglue/task.hpp>
#include <vector>

class Deliveries {
   public:
    static polyglue::Task<int> deliver(std::vector<std::function<polyglue::Future<void>()>> sends) {
        int delivered = 0;

        for (const auto& send : sends) {
            delivered += co_await attempt(send) ? 1 : 0;
        }

        co_return delivered;
    }

   private:
    static polyglue::Task<bool> attempt(std::function<polyglue::Future<void>()> send) {
        try {
            co_await send();
        } catch (const polyglue::RuntimeError&) {
            co_return false;
        }

        co_return true;
    }
};
```

A cancellation still reaches the call, and the task stays on its executor. The [level feed](../examples/subscriptions/cpp/cpp-level-feed.hpp) of the examples does this.

## 🟪 A C# Type Matches Its Namespace

The generator stops with `CSHARP_NAME_COLLISION: C# type name Vault matches a segment of the namespace Bank.Vault`. Inside the namespace `Bank.Vault`, the name `Vault` would mean the namespace and not the type. Choose a namespace whose segments differ from your type names:

📄 **YAML · Choose a C# Namespace That Differs From the Types**

```yaml
targets:
  csharp:
    namespace: Bank.VaultKit
```
