<p align="center">
    <a href="https://github.com/polyglue/polyglue"><img width="180" src="extras/images/logo.svg" alt="PolyGlue logo"></a><br>
    <strong>PolyGlue</strong>
</p>

<p align="center">
    <a href="https://github.com/polyglue/polyglue/actions/workflows/python.yml"><img src="https://img.shields.io/github/actions/workflow/status/polyglue/polyglue/python.yml?branch=main&amp;event=push&amp;style=flat&amp;label=Python" alt="Python CI status"></a>
    <a href="https://github.com/polyglue/polyglue/actions/workflows/support.yml"><img src="https://img.shields.io/github/actions/workflow/status/polyglue/polyglue/support.yml?branch=main&amp;event=push&amp;style=flat&amp;label=Support" alt="Support CI status"></a>
    <a href="https://github.com/polyglue/polyglue/actions/workflows/c.yml"><img src="https://img.shields.io/github/actions/workflow/status/polyglue/polyglue/c.yml?branch=main&amp;event=push&amp;style=flat&amp;label=C" alt="C CI status"></a>
    <a href="https://github.com/polyglue/polyglue/actions/workflows/cxx.yml"><img src="https://img.shields.io/github/actions/workflow/status/polyglue/polyglue/cxx.yml?branch=main&amp;event=push&amp;style=flat&amp;label=CXX" alt="CXX CI status"></a>
    <a href="https://github.com/polyglue/polyglue/actions/workflows/swift.yml"><img src="https://img.shields.io/github/actions/workflow/status/polyglue/polyglue/swift.yml?branch=main&amp;event=push&amp;style=flat&amp;label=Swift" alt="Swift CI status"></a>
    <a href="https://github.com/polyglue/polyglue/actions/workflows/objective-c.yml"><img src="https://img.shields.io/github/actions/workflow/status/polyglue/polyglue/objective-c.yml?branch=main&amp;event=push&amp;style=flat&amp;label=Objective-C" alt="Objective-C CI status"></a>
    <a href="https://github.com/polyglue/polyglue/actions/workflows/kotlin.yml"><img src="https://img.shields.io/github/actions/workflow/status/polyglue/polyglue/kotlin.yml?branch=main&amp;event=push&amp;style=flat&amp;label=Kotlin" alt="Kotlin CI status"></a>
    <a href="https://github.com/polyglue/polyglue/actions/workflows/wasm.yml"><img src="https://img.shields.io/github/actions/workflow/status/polyglue/polyglue/wasm.yml?branch=main&amp;event=push&amp;style=flat&amp;label=WASM" alt="WASM CI status"></a>
    <a href="https://github.com/polyglue/polyglue/actions/workflows/dart.yml"><img src="https://img.shields.io/github/actions/workflow/status/polyglue/polyglue/dart.yml?branch=main&amp;event=push&amp;style=flat&amp;label=Dart" alt="Dart CI status"></a>
</p>

<p align="center">Generate type-safe native bindings from a shared interface definition.</p>

## 🚀 Project

PolyGlue is a code generator that lets different languages call each other and exchange typed data in the same process.

Define your data types and interfaces in an interface definition language (IDL). PolyGlue generates bindings for the targets you select. Compile the bindings and the matching PolyGlue support library with your existing toolchain.

For example, a Swift app on iOS and a Kotlin app on Android can each compile and call the same C++ logic. The C++ code can also call implementations supplied by either app.

<p align="center">
    <img width="740" src="extras/images/how-it-works.svg" alt="PolyGlue generates Swift and Kotlin bindings so iOS and Android apps can each use the same C++ source code.">
</p>

## ✨ Features

- Reuse records, enums, flags and interfaces across IDL modules.
- Call and implement interfaces using the generated types for your language.
- Configure generated names through the settings for each target.
- Run asynchronous operations with cancellation through the C and C++ bindings.

## 💻 Languages

<p align="center">
    <img src="extras/images/languages/c.svg" width="88" height="88" alt="C" title="C">
    <img src="extras/images/languages/cpp.svg" width="88" height="88" alt="C++" title="C++">
    <img src="extras/images/languages/java.svg" width="88" height="88" alt="Java" title="Java">
    <img src="extras/images/languages/kotlin.svg" width="88" height="88" alt="Kotlin" title="Kotlin">
    <img src="extras/images/languages/objective-c.svg" width="88" height="88" alt="Objective-C" title="Objective-C">
    <img src="extras/images/languages/swift.svg" width="88" height="88" alt="Swift" title="Swift">
    <img src="extras/images/languages/python.svg" width="88" height="88" alt="Python" title="Python">
    <img src="extras/images/languages/dart.svg" width="88" height="88" alt="Dart" title="Dart">
    <img src="extras/images/languages/csharp.svg" width="88" height="88" alt="C#" title="C#">
    <img src="extras/images/languages/javascript.svg" width="88" height="88" alt="JavaScript" title="JavaScript">
    <img src="extras/images/languages/typescript.svg" width="88" height="88" alt="TypeScript" title="TypeScript">
</p>

## 🖥️ Platforms

<p align="center">
    <img src="extras/images/platforms/linux.svg" width="88" height="88" alt="Linux" title="Linux">
    <img src="extras/images/platforms/windows.svg" width="88" height="88" alt="Windows" title="Windows">
    <img src="extras/images/platforms/macos.svg" width="88" height="88" alt="macOS" title="macOS">
    <img src="extras/images/platforms/android.svg" width="88" height="88" alt="Android" title="Android">
    <img src="extras/images/platforms/android-xr.svg" width="88" height="88" alt="Android XR" title="Android XR">
    <img src="extras/images/platforms/ios.svg" width="88" height="88" alt="iOS" title="iOS">
    <img src="extras/images/platforms/ipados.svg" width="88" height="88" alt="iPadOS" title="iPadOS">
    <img src="extras/images/platforms/tvos.svg" width="88" height="88" alt="tvOS" title="tvOS">
    <img src="extras/images/platforms/watchos.svg" width="88" height="88" alt="watchOS" title="watchOS">
    <img src="extras/images/platforms/visionos.svg" width="88" height="88" alt="visionOS" title="visionOS">
    <img src="extras/images/platforms/mac-catalyst.svg" width="88" height="88" alt="Mac Catalyst" title="Mac Catalyst">
    <img src="extras/images/platforms/web.svg" width="88" height="88" alt="Web" title="Web">
    <img src="extras/images/platforms/nodejs.svg" width="88" height="88" alt="Node.js" title="Node.js">
    <img src="extras/images/languages/flutter.svg" width="88" height="88" alt="Flutter" title="Flutter">
    <img src="extras/images/languages/webassembly.svg" width="88" height="88" alt="WebAssembly" title="WebAssembly">
</p>

Check generation, runtime and build coverage in the [target matrix](PROJECT.md#2-supported-languages-and-platforms).

## 📚 Documentation

- Explore IDL features, examples and binding support in the [IDL feature guide](docs/idl-feature-guide.md).
- Generate, compile and run the calculator example with the [native bindings guide](docs/native-generation.md).
- Find the type system, runtime contracts and target matrix in the [project specification](PROJECT.md).

## 🤝 Contributing

Report bugs or suggest improvements through [GitHub Issues](https://github.com/polyglue/polyglue/issues). For development setup and contribution rules, see the [engineering guidelines](AGENTS.md).

## ☕ Support

Support the ongoing development of this project through [GitHub Sponsors](https://github.com/sponsors/paulocoutinhox) or [Ko-fi](https://ko-fi.com/paulocoutinho).

## 📄 License

This project is licensed under the [MIT License](LICENSE).

Made with ❤️ by [Paulo Coutinho](https://github.com/paulocoutinhox).
