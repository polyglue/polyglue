<p align="center">
    <a href="https://github.com/polyglue/polyglue"><img width="180" src="extras/images/logo.svg" alt="PolyGlue logo"></a><br>
    <strong>PolyGlue</strong><br>
    Generate type-safe native bindings across languages and platforms.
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

## Project

PolyGlue is a code generator that allows different programming languages to call each other's methods and exchange data within the same application.

Define your data types and interfaces once in a common definition language (IDL). PolyGlue generates native bindings for each selected language. Compile them with the matching PolyGlue support library using your project's existing toolchain.

For example, share the same C++ code between an iOS app written in Swift and an Android app written in Kotlin. Calls work in both directions within each app, without a server or mandatory JSON serialization.

<p align="center">
    <img width="740" src="extras/images/how-it-works.svg" alt="PolyGlue generates Swift and Kotlin bindings so iOS and Android apps can each use the same C++ source code.">
</p>

## Features

- 🔗 **Native bindings:** type-safe calls and implementations in both directions.
- 🧩 **Modular IDL:** reusable records, enums, interfaces, variants and generic types.
- 📚 **Type system:** collections, nullable values, UTC timestamps and typed results.
- 🧬 **Custom types:** extend the type system with your own adapters.
- ⚡ **Async:** asynchronous methods, callbacks, streams and cancellation.
- 💾 **Memory:** borrowed views, owning references and zero-copy buffers where supported.
- 🔄 **Services:** optional registration, discovery and replacement of implementations.
- 🎨 **Customization:** module-specific naming, prefixes, annotations and template overrides.

## Languages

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

## Platforms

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

Choose the languages and targets for your project and compile the generated code with the appropriate toolchains. See the [target matrix](PROJECT.md#2-supported-languages-and-platforms) for language, runtime and platform coverage.

## Documentation

- [IDL feature guide](docs/idl-feature-guide.md) — feature examples and support across C++, Kotlin and Swift.
- [Project specification](PROJECT.md) — architecture, types, diagrams, examples and roadmap.
- [Engineering guidelines](AGENTS.md) — development and contribution rules.

## Contributing

Report bugs or suggest improvements through [GitHub Issues](https://github.com/polyglue/polyglue/issues). Read [AGENTS.md](AGENTS.md) before contributing.

## Support

Support the ongoing development of this project through [GitHub Sponsors](https://github.com/sponsors/paulocoutinhox) or [Ko-fi](https://ko-fi.com/paulocoutinho).

## License

This project is licensed under the [MIT License](LICENSE).

Made with ❤️ by [Paulo Coutinho](https://github.com/paulocoutinhox).
