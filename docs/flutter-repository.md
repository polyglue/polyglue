# Call a native repository from Flutter

Flutter uses the generated Dart interface. The application chooses which implementation the interface points to when it connects the repository. Dart calls C++ directly through FFI when the repository is implemented in C++. Dart reaches a Kotlin or Swift implementation through the same native bridge and that platform's adapter.

## Define the contract

Describe the values the app needs in IDL. The repository can keep its SQLite schema, HTTP client and JSON parsing private. For example, a C++ implementation can use nlohmann/json internally and return a typed `Product` across the bridge.

```text
module catalog;

record Product {
    id: string;
    name: string;
}

interface ProductRepository {
    async find(id: string): optional<Product>;
}
```

In the intended Dart API, a missing product is `null`. The UI calls the same method for any connected provider.

```dart
Future<Product?> loadProduct(ProductRepository repository, String id) async {
  return await repository.find(id);
}
```

The IDL and Dart snippets illustrate the intended async API. See [current coverage](#current-coverage) for executable examples.

## C++ owns the repository

| App | Call path |
| --- | --- |
| Flutter on Android | Dart → FFI → C ABI → C++ `ProductRepository` |
| Flutter on iOS | Dart → FFI → C ABI → C++ `ProductRepository` |
| Kotlin or Swift UI | Kotlin → JNI → C ABI → C++, or Swift → Apple adapter → C ABI → C++ |

The generated C adapter connects Dart to your C++ implementation. The Android or iOS plugin can load the native library and supply a repository reference when the app starts. Each Flutter repository call travels directly through FFI and the generated C adapter. A C++ repository can serve both Flutter and a native screen inside the same app and context.

## Kotlin or Swift owns the repository

| App | Call path |
| --- | --- |
| Flutter on Android | Dart → FFI → C ABI → JNI → Kotlin `ProductRepository` |
| Flutter on iOS | Dart → FFI → C ABI → Apple adapter → Swift `ProductRepository` |
| C++ business code | C++ → C ABI → JNI or Apple adapter → the same provider |

The Kotlin class on Android or the Swift type on iOS implements the generated contract. The platform adapter registers that implementation and holds its host reference for the lifetime of the provider. The native runtime calls the registered adapter through a typed function table. The Dart result comes back through FFI to the originating isolate. The generated bridge routes every repository method to the registered platform implementation.

## Wire the app at startup

1. Generate the Dart and C/C++ bindings from the shared IDL. Generate Kotlin or Swift bindings for any host that consumes or implements the contract. Package the required adapters with one compatible native core per execution context.
2. Initialize the native context explicitly and attach each participating runtime to it. On Android, this joins Dart FFI and JNI to the same core. On iOS, it joins Dart FFI and the generated Apple adapter to the same core.
3. Bind the chosen provider and give Dart a typed connection to it. With one repository selected at startup, use a direct provider reference. For an app that selects or replaces implementations at runtime, the planned typed registry also supports dynamic lookup. [Three-layer registry example](../PROJECT.md#158-three-layer-application-example)
4. Pass the connected repository into the Flutter screen or its state management code. Close the Dart connection and provider owners when their work is finished. Stop new calls and drain pending delivery and cleanup before tearing down the attachments and context.

For SQLite or network operations, expose an async IDL method and keep blocking work on an application-owned executor suited to it. A Kotlin or Swift provider with platform affinity runs on its own configured dispatcher or executor. Flutter awaits the result on its Dart isolate. Returning a Dart `Future` around an already-blocking native call would still block the calling isolate. [Execution and thread rules](../PROJECT.md#1477-blocking-native-http-from-a-host-owned-worker-concrete-usage)

Flutter Web uses the browser's JS interop and a shared WebAssembly instance for browser providers. Kotlin/JNI and Swift/Apple providers run inside their respective native apps. [Flutter integration contract](../PROJECT.md#1613-flutter-integration-target)

## Current coverage

- Dart Native ↔ C++ synchronous calls are executable today. The Dart fixture calls a C++ provider and registers a Dart provider for C++ to call. [Dart Native example](dart-generation.md)
- Kotlin ↔ C++ and Swift ↔ C++ synchronous calls are covered by their own fixtures. [Kotlin example](kotlin-generation.md) · [Swift example](swift-generation.md)
- The combined Flutter plugin, shared attachment of Dart with a Kotlin or Swift provider in a single app, and the async `ProductRepository` example are planned integration work. Their acceptance tests must exercise the same Dart consumer against Kotlin on Android and Swift on iOS. [Flutter acceptance contract](../PROJECT.md#1613-flutter-integration-target)
