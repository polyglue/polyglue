# Getting started

This guide takes you from an empty folder to a C++ greeter that Swift and Kotlin create and call. It takes about fifteen minutes.

You will:

1. Install the `polyglue` command.
2. Describe the greeter in an IDL file.
3. Configure the project in `module.yaml`.
4. Generate C++, Swift and Kotlin code.
5. Implement the greeter in C++.
6. Create it and call it from Swift and Kotlin, and let C++ call back into them.

## What PolyGlue does

PolyGlue reads a description of your types and interfaces and writes the code that lets languages call each other inside one app. You write the description once. PolyGlue writes C++ classes, Swift protocols, Kotlin interfaces and the bridge between them.

PolyGlue only writes source code. You compile it with your normal tools: CMake, Xcode, Gradle and so on.

## Step 1: install

PolyGlue needs Python 3.12 or newer and [uv](https://docs.astral.sh/uv/). Install the command from a clone of the repository.

```bash
git clone https://github.com/polyglue/polyglue.git
cd polyglue
uv tool install .
polyglue --version
```

## Step 2: describe the greeter

Create a folder named `greetings` with a file `greetings.idl`.

```idl
record Greeting {
    text: string;
    count: int32;
}

interface Greeter +cpp {
    static create(prefix: string): Greeter;
    greet(name: string): Greeting;
    announce(listener: GreetingListener, name: string): int32;
}

interface GreetingListener +cpp +kotlin +swift {
    onGreeting(greeting: Greeting): void;
}
```

A `record` is a plain value with fields. An `interface` is a set of operations. The markers after its name, such as `+cpp`, say which languages implement it, as in Djinni. `Greeter` is implemented in C++, so Swift and Kotlin only call it. `GreetingListener` can be implemented in C++, Kotlin or Swift.

A `static` operation belongs to the interface itself. `create` is a factory: every language calls `Greeter.create(...)` and gets a new greeter. Static operations are allowed on interfaces implemented in C++. The [IDL feature guide](idl-feature-guide.md) lists everything you can write.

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

## Step 5: implement the greeter in C++

The generated C++ interface is an abstract class. Implement it like any other C++ class.

```cpp
#include "greetings.hpp"

namespace app::greetings {

class CppGreeter final : public Greeter {
   public:
    explicit CppGreeter(std::string prefix) : storedPrefix(std::move(prefix)) {}

    Greeting greet(std::string name) override {
        ++storedCount;
        return {storedPrefix + ", " + name, storedCount};
    }

    int32_t announce(std::shared_ptr<GreetingListener> listener, std::string name) override {
        listener->onGreeting(greet(std::move(name)));
        return storedCount;
    }

   private:
    std::string storedPrefix;
    int32_t storedCount = 0;
};

}  // namespace app::greetings
```

Then define the static operation that the generated class declares. Every language reaches your implementation through it.

```cpp
std::shared_ptr<app::greetings::Greeter> app::greetings::Greeter::create(std::string prefix) {
    return std::make_shared<CppGreeter>(std::move(prefix));
}
```

Build it with CMake. The generated `support` folder has its own `CMakeLists.txt`, and the generated `greetings.cpp` connects the static operations to the other languages, so compile it with your code.

```cmake
add_subdirectory(greetings/generated/cpp/support polyglue-support)
add_library(greetings-core STATIC greeter.cpp greetings/generated/cpp/greetings.cpp)
target_include_directories(greetings-core PUBLIC greetings/generated/cpp)
target_link_libraries(greetings-core PUBLIC polyglue::cpp)
```

## Step 6: call it from Swift and Kotlin

Swift creates the greeter on its type and calls it. A Swift listener goes to C++ as an ordinary argument, and C++ calls it back.

```swift
final class SwiftGreetingListener: GreetingListener, Sendable {
    func onGreeting(greeting: Greeting) throws {
        print(greeting.text)
    }
}

let greeter = try Greeter.create(prefix: "Hello")
print(try greeter.greet(name: "Ana").text)
_ = try greeter.announce(listener: SwiftGreetingListener(), name: "Bia")
```

Kotlin does the same. You never release the greeter yourself: when nothing refers to it anymore, the garbage collector frees it and PolyGlue releases the C++ object behind it.

```kotlin
import com.example.greetings.Greeter
import com.example.greetings.Greeting
import com.example.greetings.GreetingListener

class KotlinGreetingListener : GreetingListener {
    override fun onGreeting(greeting: Greeting) {
        println(greeting.text)
    }
}

val greeter = Greeter.create("Hello")
println(greeter.greet("Ana").text)
greeter.announce(KotlinGreetingListener(), "Bia")
```

Swift and Kotlin do not know the greeter is written in C++. They call an ordinary class or interface, and errors arrive as `PolyGlueRuntimeError`. An object that holds something heavy, such as a camera, a file or a connection, can be freed at once with `release()` in Kotlin, Java, Dart, JavaScript and Python, or `Dispose()` in C#. Swift and C++ free it as soon as the last reference goes away. Because `Greeter` is marked `+cpp`, Swift sees a final class and Kotlin a sealed interface: they can call it but not implement it.

How to add the generated Swift and Kotlin sources to an Xcode or Gradle project is described in the [Swift](languages/swift.md) and [Kotlin](languages/kotlin.md) guides. The complete program is in [examples/greetings](../examples/greetings).

## What next

- PolyGlue has two ways to reach an implementation. `static` factories, as in this guide, create objects implemented in C++. [Service slots](cross-layer-calls.md) hold one shared instance that every platform reaches, whichever language implements it. Use a service slot when several layers must share the same object.
- [IDL feature guide](idl-feature-guide.md) shows every IDL feature with C++, Swift and Kotlin examples.
- [Configuration](configuration.md) lists every `module.yaml` setting.
- Language guides: [C](languages/c.md), [C++](languages/cpp.md), [Swift](languages/swift.md), [Kotlin](languages/kotlin.md), [Objective-C](languages/objective-c.md), [Dart](languages/dart.md), [JavaScript](languages/javascript.md) and [Python](languages/python.md).
