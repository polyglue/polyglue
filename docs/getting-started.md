# Getting started

This guide takes you from an empty folder to a C++ service that Swift and Kotlin call. It takes about fifteen minutes.

You will:

1. Install the `polyglue` command.
2. Describe a service in an IDL file.
3. Configure the project in `module.yaml`.
4. Generate C++, Swift and Kotlin code.
5. Implement the service in C++ and register it.
6. Call it from Swift and Kotlin.

## What PolyGlue does

PolyGlue reads a description of your types and interfaces and writes the code that lets languages call each other inside one app. You write the description once. PolyGlue writes C++ classes, Swift protocols, Kotlin interfaces and the bridge between them.

PolyGlue only writes source code. You compile it with your normal tools: CMake, Xcode, Gradle and so on.

## Step 1: install

PolyGlue needs Python 3.15 and [uv](https://docs.astral.sh/uv/). Install the command from a clone of the repository.

```bash
git clone https://github.com/polyglue/polyglue.git
cd polyglue
uv tool install .
polyglue --version
```

## Step 2: describe the service

Create a folder named `greetings` with a file `greetings.idl`.

```idl
record Greeting {
    text: string;
    language: string;
}

interface Greeter {
    greet(name: string, language: string): Greeting;
}
```

A `record` is a plain value with fields. An `interface` is a set of operations that one language implements and other languages call. The [IDL feature guide](idl-feature-guide.md) lists everything you can write.

## Step 3: configure the project

Create `greetings/module.yaml`.

```yaml
module:
  name: greetings
sources: [greetings.idl]
targets:
  cpp:
    namespace: app::greetings
  swift: {}
  kotlin:
    package: com.example.greetings
```

`module.yaml` is the only configuration file. It says:

- `module.name`: the name of this group of IDL files. Other modules use it to import your types, and it is the default name of the generated code in every language.
- `sources`: which IDL files belong to it.
- `targets`: which languages to generate. Each target can change its own names, such as the C++ namespace or the Kotlin package.

Most projects have exactly one `module.yaml`. You only need more than one when separate libraries share types. See [Configuration](configuration.md).

## Step 4: generate

```bash
polyglue generate --config greetings/module.yaml
```

PolyGlue writes one folder per target, by default `greetings/generated/cpp`, `greetings/generated/swift` and `greetings/generated/kotlin`. Each folder contains the generated code and a `support` folder with the PolyGlue runtime sources that the generated code uses. Generate again whenever you change the IDL.

## Step 5: implement the service in C++

The generated C++ interface is an abstract class. Implement it like any other C++ class.

```cpp
#include "polyglue-native.hpp"

class CppGreeter final : public app::greetings::Greeter {
   public:
    app::greetings::Greeting greet(std::string name, std::string language) override {
        if (language == "pt") {
            return {"Olá, " + name, language};
        }

        return {"Hello, " + name, language};
    }
};
```

Then start the PolyGlue runtime and register the service. A context is the runtime state all languages share. Selecting it as the default makes its registry available to every layer as the global registry.

```cpp
#include <polyglue/default-context.hpp>
#include <polyglue/service-registry.hpp>

class GreetingsApp {
   public:
    void start() {
        if (polyglue_context_open(&context) != POLYGLUE_OK) {
            throw polyglue::RuntimeError(POLYGLUE_INTERNAL_ERROR);
        }

        selection.emplace(polyglue::DefaultContext::select(context));
        greeter.emplace(polyglue::ServiceRegistry::global().registerService<app::greetings::Greeter>(std::make_shared<CppGreeter>()));
    }

   private:
    polyglue_token context{};
    std::optional<polyglue::DefaultContext> selection;
    std::optional<polyglue::ServiceRegistration> greeter;
};
```

Build it with CMake. The generated `support` folder has its own `CMakeLists.txt`.

```cmake
add_subdirectory(greetings/generated/cpp/support polyglue-support)
add_library(greetings-core STATIC greetings-app.cpp)
target_include_directories(greetings-core PRIVATE greetings/generated/cpp)
target_link_libraries(greetings-core PUBLIC PolyGlue::cpp)
```

Expose a small C function such as `greetings_start()` that calls `start()`, so the app can start the core before it uses any service.

## Step 6: call it from Swift and Kotlin

Swift gets the service from the global registry by its protocol.

```swift
let greeter = try ServiceRegistry.global.get(Greeter.self)
let greeting = try greeter.greet(name: "Ana", language: "pt")
print(greeting.text)
```

Kotlin does the same with the interface class.

```kotlin
import com.example.greetings.Greeter
import com.example.greetings.get
import polyglue.support.ServiceRegistry

ServiceRegistry.global.get(Greeter::class).use { greeter ->
    val greeting = greeter.greet("Ana", "pt")
    println(greeting.text)
}
```

Swift and Kotlin do not know the service is written in C++. They call a normal protocol or interface, and errors arrive as `PolyGlueRuntimeError`.

How to add the generated Swift and Kotlin sources to an Xcode or Gradle project is described in the [Swift](languages/swift.md) and [Kotlin](languages/kotlin.md) guides.

## What next

- [Share services between layers](cross-layer-calls.md) explains the registry in depth, including services implemented in Swift and Kotlin and used from C++.
- [IDL feature guide](idl-feature-guide.md) shows every IDL feature with C++, Swift and Kotlin examples.
- [Configuration](configuration.md) lists every `module.yaml` setting.
- Language guides: [C](languages/c.md), [C++](languages/cpp.md), [Swift](languages/swift.md), [Kotlin](languages/kotlin.md), [Objective-C](languages/objective-c.md), [Dart](languages/dart.md) and [JavaScript](languages/javascript.md).
