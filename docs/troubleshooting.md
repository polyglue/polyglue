# 🧰 Troubleshooting

This page lists problems that show up when you build or run an app with PolyGlue, and how to fix each one. Errors the generator reports while it reads your IDL and YAML have their own page: [Diagnostics](diagnostics.md).

## 🗺️ Contents

- [🚫 The First Call Fails With MissingBinary](#-the-first-call-fails-with-missingbinary)
- [🔗 Python Reports a Symbol Not Found](#-python-reports-a-symbol-not-found)
- [⏳ The Web Says PolyGlue Is Not Loaded](#-the-web-says-polyglue-is-not-loaded)
- [🔚 A Dart Program Never Ends](#-a-dart-program-never-ends)
- [🧭 C Returns INVALID_ORIGIN](#-c-returns-invalid_origin)
- [🔤 A Name Is a Keyword in C or C++](#-a-name-is-a-keyword-in-c-or-c)
- [🧩 An Imported Module Needs a Header Prefix](#-an-imported-module-needs-a-header-prefix)
- [☕ Java and Kotlin Want the Same Package](#-java-and-kotlin-want-the-same-package)
- [🪟 Java on Windows Crashes in msvcp140.dll](#-java-on-windows-crashes-in-msvcp140dll)
- [🐧 A Flutter App on Linux Aborts on a C++ Exception](#-a-flutter-app-on-linux-aborts-on-a-c-exception)
- [🟪 A C# Type Matches Its Namespace](#-a-c-type-matches-its-namespace)

## 🚫 The First Call Fails With MissingBinary

Kotlin, Java, C#, Python and Dart open the app binary on the first call. When the runtime cannot find the file, that call fails with `MissingBinary`, and the message names the file it looked for. [The App Binary](configuration.md#-the-app-binary) explains the file name on each platform.

Each runtime looks for the file in its own place:

| Language | Where the runtime looks |
| --- | --- |
| Kotlin and Java | The folders in `java.library.path`, or the app's native libraries on Android. |
| C# | The folder of the app's assembly, then the platform loader's search path. |
| Python | The folders in `sys.path`, because the app binary is an extension module. |
| Dart | The platform loader's search path: `PATH` on Windows, `LD_LIBRARY_PATH` on Linux and `DYLD_FRAMEWORK_PATH` or the app's `Frameworks` folder for the framework on macOS. |

C, C++, Swift and Objective-C link the C++ code into the app itself, so they never open a file at run time. A missing library shows up as a link error instead.

💻 **Shell · Run a Java App With the App Binary**

```bash
java -Djava.library.path=build/native/lib -cp build/classes shop.App
```

💻 **Shell · Run a Python App With the App Binary**

```bash
PYTHONPATH=build/python/modules python app.py
```

💻 **Shell · Run a Dart App on macOS With the App Binary**

```bash
DYLD_FRAMEWORK_PATH=build/native dart run bin/app.dart
```

In C#, copy the library next to the app's assembly. This project item copies it into the output folder on every build:

🟪 **C# · Copy the App Binary Next to the App**

```xml
<ItemGroup>
  <None Include="../native/libshop_native.dylib" CopyToOutputDirectory="PreserveNewest" />
</ItemGroup>
```

## 🔗 Python Reports a Symbol Not Found

The app binary opens, but the message says a symbol was not found, such as `symbol not found in flat namespace '_repository_auth_statics_provider'`. The binary was built without the generated C++ source of a module. That source holds the static operations, such as `create()` and `shared()`, and the code that reaches your C++ implementation.

Compile the generated `.cpp` file of every module with static operations into the app binary, next to your own C++ code:

📄 **CMake · Add the Generated C++ Source to the Python App Binary**

```cmake
Python3_add_library(accounts_native MODULE WITH_SOABI accounts.cpp "${POLYGLUE_REPOSITORY_CPP_BUNDLE}/repository.cpp")
```

The same rule holds for the app binary of every other language.

## ⏳ The Web Says PolyGlue Is Not Loaded

On the web, a call before the app binary finished loading fails with `NotReady`, and the message says `PolyGlue is not loaded. Call await PolyGlue.load() before using module shop`. Call `await PolyGlue.load()` once when the app starts, before the first call:

🟨 **JavaScript / TypeScript · Load PolyGlue Before the First Call**

```javascript
import { PolyGlue, Cart } from "./shop.mjs";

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

## 🧭 C Returns INVALID_ORIGIN

An async call from C fails at the start with `POLYGLUE_INVALID_ORIGIN`. The object and the context come from different places. An object that a static operation such as `create()` or `shared()` returns belongs to the process runtime, so start its async calls in the runtime context:

⚙️ **C · Start an Async Call on a Shared Object**

```c
polyglue_token context = POLYGLUE_TOKEN_INIT;
polyglue_token repository = POLYGLUE_TOKEN_INIT;

polyglue_runtime_context(&context, NULL);
repository_user_repository_shared(&repository, NULL);
repository_user_repository_count_start_completion(context, repository, counted, &outcome);
polyglue_provider_release(repository, NULL);
```

An object you bind yourself with a `_bind` function belongs to the context you pass to that function. Start its async calls in the same context.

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

## 🧩 An Imported Module Needs a Header Prefix

The generator stops with `NATIVE_IMPORT: Set targets.c.include_prefix in module domain so importing modules can include its c header`. Another module imports this one, and the generated code of the importing module includes its header by path. Give the imported module an `include_prefix` for every target the message names:

📄 **YAML · Give the Imported Module a Header Prefix**

```yaml
module:
  name: domain
sources: [user.idl]
targets:
  c:
    include_prefix: accounts/domain
  cpp:
    include_prefix: accounts/domain
```

[Several Modules](configuration.md#-several-modules) explains how modules import each other.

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

The generated [Flutter plugin](languages/dart.md#-flutter) fixes this. An app that uses the Dart package without the plugin adds one line at the end of `linux/runner/CMakeLists.txt`. The program then loads `libgcc_s` before the engine:

🧰 **CMake · Load the Unwinder of GCC First**

```cmake
target_link_options(${BINARY_NAME} PRIVATE "LINKER:--push-state,--no-as-needed,-lgcc_s,--pop-state")
```

## 🟪 A C# Type Matches Its Namespace

The generator stops with `CSHARP_NAME_COLLISION: C# type name Vault matches a segment of the namespace Bank.Vault`. Inside the namespace `Bank.Vault`, the name `Vault` would mean the namespace and not the type. Choose a namespace whose segments differ from your type names:

📄 **YAML · Choose a C# Namespace That Differs From the Types**

```yaml
targets:
  csharp:
    namespace: Bank.VaultKit
```
