<p align="center">
    <a href="https://github.com/polyglue/polyglue"><img width="180" src="https://raw.githubusercontent.com/polyglue/polyglue/main/extras/images/logo.svg" alt="PolyGlue logo"></a><br>
    <strong>PolyGlue</strong>
</p>

<p align="center">
    <a href="https://github.com/polyglue/polyglue/actions/workflows/python.yml"><img src="https://github.com/polyglue/polyglue/actions/workflows/python.yml/badge.svg?branch=main&amp;event=push" alt="Python CI status"></a>
    <a href="https://github.com/polyglue/polyglue/actions/workflows/support.yml"><img src="https://github.com/polyglue/polyglue/actions/workflows/support.yml/badge.svg?branch=main&amp;event=push" alt="Support CI status"></a>
    <a href="https://github.com/polyglue/polyglue/actions/workflows/c.yml"><img src="https://github.com/polyglue/polyglue/actions/workflows/c.yml/badge.svg?branch=main&amp;event=push" alt="C CI status"></a>
    <a href="https://github.com/polyglue/polyglue/actions/workflows/cxx.yml"><img src="https://github.com/polyglue/polyglue/actions/workflows/cxx.yml/badge.svg?branch=main&amp;event=push" alt="CXX CI status"></a>
    <a href="https://github.com/polyglue/polyglue/actions/workflows/swift.yml"><img src="https://github.com/polyglue/polyglue/actions/workflows/swift.yml/badge.svg?branch=main&amp;event=push" alt="Swift CI status"></a>
    <a href="https://github.com/polyglue/polyglue/actions/workflows/objective-c.yml"><img src="https://github.com/polyglue/polyglue/actions/workflows/objective-c.yml/badge.svg?branch=main&amp;event=push" alt="Objective-C CI status"></a>
    <a href="https://github.com/polyglue/polyglue/actions/workflows/kotlin.yml"><img src="https://github.com/polyglue/polyglue/actions/workflows/kotlin.yml/badge.svg?branch=main&amp;event=push" alt="Kotlin CI status"></a>
    <a href="https://github.com/polyglue/polyglue/actions/workflows/wasm.yml"><img src="https://github.com/polyglue/polyglue/actions/workflows/wasm.yml/badge.svg?branch=main&amp;event=push" alt="WASM CI status"></a>
    <a href="https://github.com/polyglue/polyglue/actions/workflows/dart.yml"><img src="https://github.com/polyglue/polyglue/actions/workflows/dart.yml/badge.svg?branch=main&amp;event=push" alt="Dart CI status"></a>
</p>

<p align="center">Generate type-safe native bindings from a shared interface definition.</p>

## 🚀 Project

PolyGlue generates bindings for typed calls between languages in one process.

Describe your API in an interface definition language (IDL). Generate bindings for your targets. Compile them with the PolyGlue support library.

For example, two apps can call the same native logic. That logic can also call services supplied by each app.

<p align="center">
    <img width="740" src="https://raw.githubusercontent.com/polyglue/polyglue/main/extras/images/how-it-works.svg" alt="PolyGlue generates Swift and Kotlin bindings so iOS and Android apps can each use the same C++ source code.">
</p>

## ✨ Features

- Describe types and interfaces once and reuse them across modules.
- Call and implement typed interfaces in both directions.
- Configure every target in one YAML file, with defaults for anything you leave out.
- Generate source only. Your own toolchain compiles and ships it.
- Await async calls, and cancel them with the tool of each language. Dart futures have none.

## 💻 Languages

<p align="center">
    <img src="https://raw.githubusercontent.com/polyglue/polyglue/main/extras/images/languages/c.svg" width="88" height="88" alt="C" title="C">
    <img src="https://raw.githubusercontent.com/polyglue/polyglue/main/extras/images/languages/cpp.svg" width="88" height="88" alt="C++" title="C++">
    <img src="https://raw.githubusercontent.com/polyglue/polyglue/main/extras/images/languages/java.svg" width="88" height="88" alt="Java" title="Java">
    <img src="https://raw.githubusercontent.com/polyglue/polyglue/main/extras/images/languages/kotlin.svg" width="88" height="88" alt="Kotlin" title="Kotlin">
    <img src="https://raw.githubusercontent.com/polyglue/polyglue/main/extras/images/languages/objective-c.svg" width="88" height="88" alt="Objective-C" title="Objective-C">
    <img src="https://raw.githubusercontent.com/polyglue/polyglue/main/extras/images/languages/swift.svg" width="88" height="88" alt="Swift" title="Swift">
    <img src="https://raw.githubusercontent.com/polyglue/polyglue/main/extras/images/languages/python.svg" width="88" height="88" alt="Python" title="Python">
    <img src="https://raw.githubusercontent.com/polyglue/polyglue/main/extras/images/languages/dart.svg" width="88" height="88" alt="Dart" title="Dart">
    <img src="https://raw.githubusercontent.com/polyglue/polyglue/main/extras/images/languages/csharp.svg" width="88" height="88" alt="C#" title="C#">
    <img src="https://raw.githubusercontent.com/polyglue/polyglue/main/extras/images/languages/javascript.svg" width="88" height="88" alt="JavaScript" title="JavaScript">
    <img src="https://raw.githubusercontent.com/polyglue/polyglue/main/extras/images/languages/typescript.svg" width="88" height="88" alt="TypeScript" title="TypeScript">
</p>

## 🖥️ Platforms

<p align="center">
    <img src="https://raw.githubusercontent.com/polyglue/polyglue/main/extras/images/platforms/linux.svg" width="88" height="88" alt="Linux" title="Linux">
    <img src="https://raw.githubusercontent.com/polyglue/polyglue/main/extras/images/platforms/windows.svg" width="88" height="88" alt="Windows" title="Windows">
    <img src="https://raw.githubusercontent.com/polyglue/polyglue/main/extras/images/platforms/macos.svg" width="88" height="88" alt="macOS" title="macOS">
    <img src="https://raw.githubusercontent.com/polyglue/polyglue/main/extras/images/platforms/android.svg" width="88" height="88" alt="Android" title="Android">
    <img src="https://raw.githubusercontent.com/polyglue/polyglue/main/extras/images/platforms/android-xr.svg" width="88" height="88" alt="Android XR" title="Android XR">
    <img src="https://raw.githubusercontent.com/polyglue/polyglue/main/extras/images/platforms/ios.svg" width="88" height="88" alt="iOS" title="iOS">
    <img src="https://raw.githubusercontent.com/polyglue/polyglue/main/extras/images/platforms/ipados.svg" width="88" height="88" alt="iPadOS" title="iPadOS">
    <img src="https://raw.githubusercontent.com/polyglue/polyglue/main/extras/images/platforms/tvos.svg" width="88" height="88" alt="tvOS" title="tvOS">
    <img src="https://raw.githubusercontent.com/polyglue/polyglue/main/extras/images/platforms/watchos.svg" width="88" height="88" alt="watchOS" title="watchOS">
    <img src="https://raw.githubusercontent.com/polyglue/polyglue/main/extras/images/platforms/visionos.svg" width="88" height="88" alt="visionOS" title="visionOS">
    <img src="https://raw.githubusercontent.com/polyglue/polyglue/main/extras/images/platforms/mac-catalyst.svg" width="88" height="88" alt="Mac Catalyst" title="Mac Catalyst">
    <img src="https://raw.githubusercontent.com/polyglue/polyglue/main/extras/images/platforms/web.svg" width="88" height="88" alt="Web" title="Web">
    <img src="https://raw.githubusercontent.com/polyglue/polyglue/main/extras/images/platforms/nodejs.svg" width="88" height="88" alt="Node.js" title="Node.js">
    <img src="https://raw.githubusercontent.com/polyglue/polyglue/main/extras/images/languages/flutter.svg" width="88" height="88" alt="Flutter" title="Flutter">
    <img src="https://raw.githubusercontent.com/polyglue/polyglue/main/extras/images/languages/webassembly.svg" width="88" height="88" alt="WebAssembly" title="WebAssembly">
</p>

## 📚 Documentation

- [Getting started](https://github.com/polyglue/polyglue/blob/main/docs/getting-started.md)
- [IDL feature guide](https://github.com/polyglue/polyglue/blob/main/docs/idl-feature-guide.md)
- [Call code across languages](https://github.com/polyglue/polyglue/blob/main/docs/cross-layer-calls.md)
- [Configuration and command line](https://github.com/polyglue/polyglue/blob/main/docs/configuration.md)
- [Build the generated code](https://github.com/polyglue/polyglue/blob/main/docs/build-integration.md)
- [Diagnostics](https://github.com/polyglue/polyglue/blob/main/docs/diagnostics.md)
- [Troubleshooting](https://github.com/polyglue/polyglue/blob/main/docs/troubleshooting.md)
- [Annotations](https://github.com/polyglue/polyglue/blob/main/docs/annotations.md)
- [External types](https://github.com/polyglue/polyglue/blob/main/docs/external-types.md)
- [Custom templates](https://github.com/polyglue/polyglue/blob/main/docs/templates.md)
- [Memory and ownership](https://github.com/polyglue/polyglue/blob/main/docs/memory.md)
- [Runtime and ABI](https://github.com/polyglue/polyglue/blob/main/docs/runtime.md)
- [Examples](https://github.com/polyglue/polyglue/blob/main/docs/examples.md)
- [Threads and isolates](https://github.com/polyglue/polyglue/blob/main/docs/threading.md)
- [Test matrix](https://github.com/polyglue/polyglue/blob/main/docs/test-matrix.md)
- [Security review of untrusted inputs](https://github.com/polyglue/polyglue/blob/main/docs/security-review.md)
- [Cross-language acceptance](https://github.com/polyglue/polyglue/blob/main/docs/acceptance.md)
- Language guides: [C](https://github.com/polyglue/polyglue/blob/main/docs/languages/c.md), [C++](https://github.com/polyglue/polyglue/blob/main/docs/languages/cpp.md), [Swift](https://github.com/polyglue/polyglue/blob/main/docs/languages/swift.md), [Kotlin](https://github.com/polyglue/polyglue/blob/main/docs/languages/kotlin.md), [Java](https://github.com/polyglue/polyglue/blob/main/docs/languages/java.md), [Objective-C](https://github.com/polyglue/polyglue/blob/main/docs/languages/objective-c.md), [Dart](https://github.com/polyglue/polyglue/blob/main/docs/languages/dart.md), [JavaScript](https://github.com/polyglue/polyglue/blob/main/docs/languages/javascript.md), [Python](https://github.com/polyglue/polyglue/blob/main/docs/languages/python.md) and [C#](https://github.com/polyglue/polyglue/blob/main/docs/languages/csharp.md)

## 🤝 Contributing

[Report bugs or suggest changes](https://github.com/polyglue/polyglue/issues).

[Read the engineering guidelines](https://github.com/polyglue/polyglue/blob/main/AGENTS.md).

## ☕ Support

Support the ongoing development of this project through [GitHub Sponsors](https://github.com/sponsors/paulocoutinhox) or [Ko-fi](https://ko-fi.com/paulocoutinho).

## 📄 License

This project is licensed under the [MIT License](https://github.com/polyglue/polyglue/blob/main/LICENSE).

Made with ❤️ by [Paulo Coutinho](https://github.com/paulocoutinhox).
