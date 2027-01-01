# 🧱 Build the Generated Code

PolyGlue only writes code. It writes no file for CMake, Gradle, Xcode, SwiftPM or .NET, so your project decides what goes into the build of each platform. This page shows what to add on each one, with a complete build file.

Every example uses this SDK, with two modules, `shop.cart` and `shop.stock`:

📁 **Files · The SDK of This Page**

```text
polyglue.yaml
modules/
  support/                      Written by polyglue support
    c/  core/  cpp/  jni/  jvm/  kotlin/  swift/  cmake/
  cart/
    module.yaml
    idl/
    generated/                  Written by polyglue generate
      c/  cpp/  bridge/  kotlin/  swift/
    implementation/             Written by you
      cpp/
  stock/
    ...
```

💻 **Shell · Write the Support and the Code**

```bash
polyglue support --config polyglue.yaml
polyglue generate --config polyglue.yaml
```

## 🗂️ Contents

- [🗺️ What Goes Into Each Build](#-what-goes-into-each-build)
- [🔨 CMake](#-cmake)
- [🤖 Android](#-android)
- [☕ JVM](#-jvm)
- [🍎 Swift Package and Xcode](#-swift-package-and-xcode)
- [🧱 Objective-C](#-objective-c)
- [🟣 .NET](#-net)
- [🐍 Python](#-python)
- [🎯 Dart and Flutter](#-dart-and-flutter)
- [🌐 JavaScript and Dart Web](#-javascript-and-dart-web)
- [✅ Check Your Build](#-check-your-build)

## 🗺️ What Goes Into Each Build

An app has two builds: the native library, which is the app binary, and the app in its own language.

| Language | Into the App Binary | Into the App |
| --- | --- | --- |
| C | `generated/c/internal` | |
| C++ | Your code | |
| Kotlin | `generated/bridge/jni/kotlin`, `support/jni` | `generated/kotlin`, `support/kotlin`, `support/jvm` |
| Java | `generated/bridge/jni/java`, `support/jni` | `generated/java`, `support/java`, `support/jvm` |
| Swift | `generated/c/internal` | `generated/swift`, the headers of `generated/c`, `support/swift` |
| Objective-C | `generated/objc`, `support/objc` | |
| C# | `generated/bridge/wire`, `support/wire` | `generated/csharp`, `support/csharp` |
| Python | `generated/python/internal`, `support/python` | `generated/python`, `support/python` |
| Dart Native | `generated/bridge/wire`, `support/wire`, `support/dart/src` | `generated/dart`, `support/dart` |
| JavaScript | `generated/bridge/wire`, `support/wire`, `support/wasm/*.cpp` | `generated/js`, `support/wasm/*.mjs` |
| Dart Web | `generated/bridge/wire`, `support/wire`, `support/wasm/*.cpp` | `generated/dart`, `support/dart`, `support/wasm/*.mjs` |

Every app binary also needs `generated/bridge/common` of each module, which connects your C++ classes to all languages, and the runtime in `support/core/src` once. These folders belong on the include path:

- `generated/cpp` of each module, and `generated/c` when your code or Swift uses the C API
- `generated` of each module, only for its own generated files
- `support/c/include` and `support/cpp/include`
- `support/<language>/include` for each language that has this folder

The native code needs C++20.

## 🔨 CMake

The support folder has functions for CMake in `cmake/polyglue.cmake`. They know the layout of a module and of the support, never your modules by name. You call them from your own `CMakeLists.txt`.

| Function | What It Does |
| --- | --- |
| `polyglue_add_module(<target> <generated folder> LANGUAGES ...)` | Adds the generated sources, the header folders and the support of one module |
| `polyglue_add_support(<target> LANGUAGES ...)` | Adds only the support |

The languages are `c`, `cpp`, `csharp`, `dart`, `java`, `js`, `kotlin`, `objc`, `python` and `swift`. Name only the ones this binary serves, because each one adds code to it. Name `c` too when an interface of the module has the marker `+c`. Swift compiles in the package of your app and calls the C API of the module, which `swift` adds.

🔨 **CMake · Build the App Binary of Every Platform**

```cmake
cmake_minimum_required(VERSION 3.25)
project(shop LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
include(modules/support/cmake/polyglue.cmake)

# Your own code, found by its folder, so a new module needs no change here.
file(GLOB_RECURSE implementations CONFIGURE_DEPENDS modules/*/implementation/cpp/*.cpp)
file(GLOB modules CONFIGURE_DEPENDS modules/*/generated)

if(ANDROID)
    set(type SHARED)
    set(languages cpp kotlin)
elseif(APPLE)
    set(type STATIC)
    set(languages cpp swift)
else()
    set(type STATIC)
    set(languages cpp)
endif()

add_library(shop ${type} ${implementations})

foreach(module IN LISTS modules)
    polyglue_add_module(shop "${module}" LANGUAGES ${languages})
endforeach()
```

The build compiles each part of the support once, however many modules use it. Add each module to one target of the app binary, with all the languages of that build. The languages share the bridge of the module, so a module in two targets of one binary defines the same functions twice.

- **C, C++, Swift and Objective-C apps.** They link the binary, so build it as a static library. A shared library does not export the functions of the runtime to them.
- **More than one native library in the app.** Set the property `POLYGLUE_CORE_MODE` of each target to `embedded`, `shared` or `borrowed` before the first call. The default, `embedded`, puts the runtime inside your library.
- **Your library has its own `JNI_OnLoad`.** Set the option `POLYGLUE_JNI_ON_LOAD` to `OFF` and return `polyglue_jni_on_load(vm)` from yours.

### 🧰 Another Native Build System

Without CMake, compile these files yourself. The folder `support/core/borrowed` is only for the `borrowed` mode, so leave it out.

| What | Sources | Flags |
| --- | --- | --- |
| Runtime | `support/core/src/*.cpp` | C++20, `-DPOLYGLUE_BUILDING_RUNTIME`, hidden visibility |
| Every language | `generated/bridge/common/**/*.cpp` | C++20 |
| C and Swift | `generated/c/internal/**/*.cpp` | C++20 |
| C#, Dart and JavaScript | `generated/bridge/wire/**/*.cpp`, `support/wire/*.cpp` | C++20 |
| Java and Kotlin | `generated/bridge/jni/kotlin/**/*.cpp`, `generated/bridge/jni/java/**/*.cpp`, `support/jni/*.cpp` | C++20, `-DPOLYGLUE_JNI_ON_LOAD` for `support/jni` |
| Python | `generated/python/internal/**/*.cpp`, `support/python/polyglue-binary.cpp` | C++20 |
| Dart Native | `support/dart/src/*.cpp` | C++20 |
| Objective-C | `generated/objc/**/*.mm`, `support/objc/*.mm` | C++20, `-fobjc-arc`, the Foundation framework |
| JavaScript | `support/wasm/*.cpp` | C++20, `-fwasm-exceptions` for every source and the link |

With MSVC, the runtime and the code of Java and Kotlin also need `/D_DISABLE_CONSTEXPR_MUTEX_CONSTRUCTOR`, because a JDK can load an older C++ runtime first.

## 🤖 Android

An Android app or SDK builds the app binary with the `CMakeLists.txt` above and compiles the Kotlin code of every module with one copy of the support.

🐘 **Gradle · Build the Library With Every Module**

```kotlin
plugins {
    id("com.android.library") version "9.5.2"
}

val modules = file("modules").listFiles().orEmpty().map { it.resolve("generated/kotlin") }.filter { it.isDirectory }
val support = file("modules/support")

android {
    namespace = "com.example.shop"
    compileSdk = 36

    defaultConfig {
        minSdk = 24
    }

    externalNativeBuild {
        cmake {
            path = file("CMakeLists.txt")
            version = "4.1.2"
        }
    }

    compileOptions {
        isCoreLibraryDesugaringEnabled = true
    }

    sourceSets.named("main") {
        kotlin.directories.addAll(modules.map { it.path })
        kotlin.directories.add(support.resolve("kotlin").path)
        java.directories.add(support.resolve("jvm").path)
    }
}

dependencies {
    implementation("org.jetbrains.kotlinx:kotlinx-coroutines-core:1.11.0")
    coreLibraryDesugaring("com.android.tools:desugar_jdk_libs:2.1.5")
}
```

- **The version of CMake.** The Android tools use an older CMake by default, and the `CMakeLists.txt` above asks for 3.25, so name a newer version.
- **`support/jvm` is Java.** Kotlin needs it too, because it holds the JNI runtime.
- **Loading the library.** Your app calls `System.loadLibrary` once before its first call. [Load the Library](languages/kotlin.md#-load-the-library) shows where. The app that uses an AAR loads the library of the AAR the same way, unless the AAR has code of its own that does it.
- **Dates on old devices.** A module with a date, a time, a timestamp or a duration uses `java.time`, which Android has from API 26. With a lower `minSdk`, turn on core library desugaring as above. Without it the app fails on its first date. When you ship an AAR, the app that uses it must turn it on too.
- **Java instead of Kotlin.** Add `generated/java`, `support/java` and `support/jvm` to the Java folders, and call `polyglue_add_module` with `LANGUAGES cpp java`. When a module declares both, Java holds the models and Kotlin uses them, so add both folders and both languages.
- **Shrinking with R8.** Native code finds a few classes by name. [Shrink the App With R8](languages/kotlin.md#-shrink-the-app-with-r8) has the rules to keep them.

The full example is in [examples/android](../examples/android).

## ☕ JVM

A desktop or server app lists the same folders in its own Gradle build:

🐘 **Gradle · Build a JVM App With Every Module**

```kotlin
val modules = listOf("cart", "stock")

kotlin {
    sourceSets.named("main") {
        kotlin.srcDirs(modules.map { "modules/$it/generated/kotlin" })
        kotlin.srcDirs("modules/support/kotlin")
    }
}

sourceSets.named("main") {
    java.srcDirs("modules/support/jvm")
}
```

Your program calls `System.loadLibrary("shop")` before its first call, as [Load the Library](languages/kotlin.md#-load-the-library) shows. Start it with `-Djava.library.path=<folder of the library>`. The full example is in [examples/jvm](../examples/jvm).

## 🍎 Swift Package and Xcode

Swift compiles the support and the generated code in your own package. SwiftPM refuses a target outside the package folder, so put `Package.swift` above the modules, or copy the folders into the package you ship.

Each module is two targets: a small C target with the C API of the module, and the Swift target you import.

🍎 **Swift · Describe the Package of the SDK**

```swift
// swift-tools-version: 6.0
import PackageDescription

let package = Package(
    name: "Shop",
    platforms: [.macOS(.v12), .iOS(.v15)],
    products: [
        .library(name: "Shop", targets: ["ShopCart", "ShopStock", "ShopCore"]),
    ],
    targets: [
        // The support, which every module shares.
        .target(name: "PolyGlueRuntime", path: "modules/support", sources: ["core/src"], publicHeadersPath: "c/include", cxxSettings: [.headerSearchPath("cpp/include")]),
        .target(name: "PolyGlue", dependencies: ["PolyGlueRuntime"], path: "modules/support/swift"),

        // The stock module.
        .target(name: "ShopStockC", dependencies: ["PolyGlueRuntime"], path: "modules/stock/generated/c", exclude: ["internal"], publicHeadersPath: "."),
        .target(name: "ShopStock", dependencies: ["PolyGlue", "ShopStockC"], path: "modules/stock/generated/swift"),

        // The cart module, which imports the stock module.
        .target(name: "ShopCartC", dependencies: ["PolyGlueRuntime", "ShopStockC"], path: "modules/cart/generated/c", exclude: ["internal"], publicHeadersPath: "."),
        .target(name: "ShopCart", dependencies: ["PolyGlue", "ShopCartC", "ShopStock"], path: "modules/cart/generated/swift"),

        // The compiled C++ core.
        .binaryTarget(name: "ShopCore", path: "Shop.xcframework"),
    ],
    cxxLanguageStandard: .cxx20
)
```

- **The C target.** Xcode and SwiftPM build a target only when it has a source file, so `generated/c/module.c` is one that only includes a header of the support.
- **The names.** The Swift target has the name of `targets.swift.module`, and the C target the same name with `C` at the end.
- **A module that imports another one** depends on that module in each target: the Swift target on its Swift target and the C target on its C target.
- **The C++ core** you ship holds `generated/bridge/common` and `generated/c/internal` of each module. With CMake, `polyglue_add_module` adds both with `LANGUAGES cpp swift`.
- **Your app** writes `import PolyGlue` where it uses `ServiceRegistry` or another type of the support.
- **The runtime.** The package compiles it in `PolyGlueRuntime`, so leave the runtime out of the C++ core you ship, or the app has it twice. With CMake it is the static library `polyglue-runtime`.
- **Classes named in the IDL.** A module with `@swift.implementation` also has a folder `implementations`. Its C file is a target of its own, and your app compiles its Swift file. [Create a Service on First Use](languages/swift.md#-create-a-service-on-first-use) shows it.

The full example, with a compiled core and an iOS build, is in [examples/apple/modules](../examples/apple/modules).

## 🧱 Objective-C

`polyglue_add_module` with `LANGUAGES cpp objc` compiles the Objective-C code of a module with ARC, adds its folder to the include path and links Foundation. When the target is a static library, the app that links it gets the linker flag `-ObjC`, which keeps every Objective-C class in the app:

🔨 **CMake · Build the Objective-C Code of Every Module**

```cmake
project(shop LANGUAGES C CXX OBJC OBJCXX)

foreach(module IN LISTS modules)
    polyglue_add_module(shop "${module}" LANGUAGES cpp objc)
endforeach()
```

In an Xcode project, add `generated/objc` and `support/objc` to the target, turn on ARC and C++20, and add `generated`, `generated/cpp`, `generated/objc`, `support/objc/include`, `support/c/include` and `support/cpp/include` to the header search paths. Add `-ObjC` to Other Linker Flags of the app when the code comes from a static library. Your code imports the header of each type it uses, such as `#import "shop-cart.h"`, or the Clang module of the folder with `@import ShopCart;`.

## 🟣 .NET

A C# project lists the generated files of every module and one copy of the support. The app binary is copied to a `native` folder next to the program.

📄 **XML · Describe the .NET Project**

```xml
<Project Sdk="Microsoft.NET.Sdk">

  <PropertyGroup>
    <OutputType>Exe</OutputType>
    <TargetFramework>net11.0</TargetFramework>
    <Nullable>enable</Nullable>
    <AllowUnsafeBlocks>true</AllowUnsafeBlocks>
    <EnableDefaultCompileItems>false</EnableDefaultCompileItems>
  </PropertyGroup>

  <ItemGroup>
    <Compile Include="app/**/*.cs" />
    <Compile Include="modules/*/generated/csharp/**/*.cs" />
    <Compile Include="modules/support/csharp/**/*.cs" />
    <None Include="build/lib/**/*shop.*" CopyToOutputDirectory="PreserveNewest" Link="native/%(Filename)%(Extension)" />
  </ItemGroup>

</Project>
```

The namespace comes from the module name, so the module `shop.cart` gives `Shop.Cart`. When a type of the module has the last name too, such as `Cart`, set `targets.csharp.namespace`.

The support calls the app binary through P/Invoke, which needs `AllowUnsafeBlocks`. Build the binary with `LANGUAGES cpp csharp`, which compiles `bridge/common` and `bridge/wire` of the module into it. The full example is in [examples/csharp](../examples/csharp).

## 🐍 Python

The app binary is one extension module, and Python needs three things on its import path: the generated packages, the support package and the folder of the binary.

🔨 **CMake · Build the Extension Module**

```cmake
find_package(Python3 3.12 REQUIRED COMPONENTS Interpreter Development.Module)
include(modules/support/cmake/polyglue.cmake)

Python3_add_library(shop MODULE WITH_SOABI ${implementations})

foreach(module IN LISTS modules)
    polyglue_add_module(shop "${module}" LANGUAGES cpp python)
endforeach()
```

💻 **Shell · Run the App**

```bash
export PYTHONPATH="modules/cart/generated/python:modules/stock/generated/python:modules/support/python:build"
python app.py
```

To ship the app, put the packages of the modules, `polyglue_support` and the extension module in your own wheel. The full example is in [examples/python](../examples/python).

## 🎯 Dart and Flutter

Each module is a Dart package in `generated/dart`, and its `pubspec.yaml` already points to the support package. It is the one build file PolyGlue writes, because Dart finds code only through a package. Your app names the packages it imports:

📄 **YAML · Use the Generated Packages**

```yaml
dependencies:
  shop_cart:
    path: modules/cart/generated/dart
  shop_stock:
    path: modules/stock/generated/dart
```

Build the app binary with `LANGUAGES cpp dart`. In a Flutter plugin, the `CMakeLists.txt` of Android, Linux and Windows and the podspec or `Package.swift` of iOS and macOS build it. Apple platforms need a framework named after the binary, such as `shop.framework`. The full example is in [examples/dart/linked](../examples/dart/linked).

## 🌐 JavaScript and Dart Web

Emscripten builds the app binary with `LANGUAGES cpp js`, or `LANGUAGES cpp dart` for a page that only has Dart code:

🔨 **CMake · Build the WebAssembly Binary**

```cmake
add_executable(shop ${implementations})
set_target_properties(shop PROPERTIES SUFFIX ".mjs")
target_link_options(shop PRIVATE --no-entry -sMODULARIZE -sEXPORT_ES6 -sEXPORTED_FUNCTIONS=_malloc,_free -sEXPORTED_RUNTIME_METHODS=HEAPU8)

foreach(module IN LISTS modules)
    polyglue_add_module(shop "${module}" LANGUAGES cpp js)
endforeach()
```

A page that only has Dart code needs the `support/wasm` and `native` folders. The generated scripts import the support by its relative path, so serve or bundle the folders in the same places:

📁 **Files · What the Web Server Needs**

```text
modules/
  cart/generated/js/      shop-cart.mjs, shop-cart.d.mts
  stock/generated/js/
  support/wasm/
  native/                 shop.wasm and shop.mjs, the app binary
```

A module that uses another one imports its script by its relative path too, so the page needs no bundler and no import map. To publish a module as a package, set `targets.wasm.module` in its YAML to the package name.

The default place of the binary is the folder `native` next to the support folder. Pass another location to `PolyGlue.load()` when you keep it elsewhere. The full example is in [examples/wasm](../examples/wasm).

### 📦 With a Bundler

A bundler such as Vite moves the scripts to other folders, so the default place no longer points to the binary. Serve `shop.wasm` and `shop.mjs` together, for example from the folder `public/native`, and pass the location of the `.wasm` file:

🟨 **JavaScript · Load the Binary From a Fixed Place**

```js
await PolyGlue.load("/native/shop.wasm");
```

Vite warns about two lines of `support/wasm/wasm-loader.mjs`: one that finds the default place, and one that imports the script next to the binary. Both read an address that exists only when the page runs, so Vite cannot check them during the build and leaves them as they are. The app works with the warnings.

To hide them, mark both lines with a plugin in the settings of your app. Never edit the support folder, because `polyglue support` replaces it:

🟨 **JavaScript · Hide the Two Warnings in Vite** (`vite.config.js`)

```js
const runtimeLocations = {
    name: "runtime-locations",
    enforce: "pre",
    transform(code, id) {
        if (!id.split("?")[0].endsWith("/support/wasm/wasm-loader.mjs")) {
            return null;
        }

        return code.replace("import(loader)", "import(/* @vite-ignore */ loader)").replace('new URL("../../"', 'new URL(/* @vite-ignore */ "../../"');
    },
};

export default { plugins: [runtimeLocations] };
```

## ✅ Check Your Build

- **`SUPPORT_FOLDER` from `polyglue generate` or `polyglue validate`:** the support belongs to another version or lacks a language. Run `polyglue support` again.
- **`polyglue_add_module` stops with "has no bridge/jni/kotlin code":** the module YAML does not declare that target. Add it and run both commands.
- **`MissingBinary` on the first call:** the app cannot find the library. See [The App Binary](configuration.md#-the-app-binary).
- **`UnsatisfiedLinkError` in Kotlin or Java:** the app did not load the library, or cannot find it. See [Troubleshooting](troubleshooting.md#-kotlin-or-java-throws-unsatisfiedlinkerror).
- **A symbol of `polyglue_` is defined twice:** two libraries of the app hold the runtime. Compile it once, or choose a core mode.
