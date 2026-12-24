# PolyGlue — Project specification

> **Current development version:** `0.0.1` (unreleased, local and CI testing only).
>
> **Status:** The installed generator analyzes IDL selected by module YAML manifests and generates [C11](docs/languages/c.md), [C++20](docs/languages/cpp.md), [Swift](docs/languages/swift.md), [Objective-C](docs/languages/objective-c.md), [Kotlin/JNI](docs/languages/kotlin.md), [Java/JNI](docs/languages/java.md), [Dart](docs/languages/dart.md) with Flutter plugins, [WASM32 with JavaScript and TypeScript](docs/languages/javascript.md), [Python](docs/languages/python.md) and [C#](docs/languages/csharp.md) bindings for each module a module or project YAML selects. Every target generates records, variants, enums, flags, collections, business results, interfaces with inheritance, callbacks, streams, shared buffers, weak references, synchronous and async operations in both directions, the [service registry](docs/cross-layer-calls.md) and references to the declarations of a dependency module. The [module YAML](docs/configuration.md) configures every target. Each section has a status that says what is implemented, and what a status calls planned is not generated today. Detailed progress lives in [KANBAN.md](KANBAN.md).

PolyGlue is a source generator. It writes bindings, the generated source manifest, ordinary integration metadata and the version-matched companion support sources. Consumers compile, package and distribute the result with their own toolchains. PolyGlue never builds, packages, publishes or deploys consumer artifacts.

Always write the product name as PolyGlue in documentation and user-facing text. Keep lowercase polyglue for technical identifiers such as the Python package, CLI command and repository path.

## Contents

- [1. Product and scope](#1-product-and-scope)
  - [1.1 The idea in one picture](#11-the-idea-in-one-picture)
  - [1.2 Required outcomes](#12-required-outcomes)
  - [1.3 Non-goals and decisions](#13-non-goals-and-decisions)
  - [1.4 Engineering boundaries](#14-engineering-boundaries)
- [2. Supported languages and platforms](#2-supported-languages-and-platforms)
  - [2.1 Language targets](#21-language-targets)
  - [2.2 Platform matrix](#22-platform-matrix)
- [3. Generator usage and release policy](#3-generator-usage-and-release-policy)
  - [3.1 Command line](#31-command-line)
  - [3.2 Installation and Python API](#32-installation-and-python-api)
  - [3.3 Tooling and dependency policy](#33-tooling-and-dependency-policy)
  - [3.4 Version and release authorization](#34-version-and-release-authorization)
  - [3.5 Future PyPI Trusted Publishing](#35-future-pypi-trusted-publishing)
- [4. IDL language](#4-idl-language)
  - [4.1 Files and modules](#41-files-and-modules)
  - [4.2 Language constructs](#42-language-constructs)
  - [4.3 Lexical rules and syntax baseline](#43-lexical-rules-and-syntax-baseline)
  - [4.4 Imports](#44-imports)
  - [4.5 Visibility, constants and defaults](#45-visibility-constants-and-defaults)
  - [4.6 Enums, flags and variants](#46-enums-flags-and-variants)
  - [4.7 Interfaces, inheritance and overloads](#47-interfaces-inheritance-and-overloads)
  - [4.8 Implementation languages, static operations and factories](#48-implementation-languages-static-operations-and-factories)
  - [4.9 Generics and specialization](#49-generics-and-specialization)
- [5. Type system](#5-type-system)
  - [5.1 Type catalog](#51-type-catalog)
  - [5.2 Value and error rules](#52-value-and-error-rules)
  - [5.3 Type mapping contract](#53-type-mapping-contract)
  - [5.4 Equality, keys and numeric conversion](#54-equality-keys-and-numeric-conversion)
  - [5.5 Legal value positions](#55-legal-value-positions)
  - [5.6 Dart integer profile](#56-dart-integer-profile)
  - [5.7 Lowering rules](#57-lowering-rules)
  - [5.8 Compound values and equality](#58-compound-values-and-equality)
  - [5.9 Construction, destruction and execution domains](#59-construction-destruction-and-execution-domains)
  - [5.10 Value model per target](#510-value-model-per-target)
  - [5.11 Optional values, nulls and defaults](#511-optional-values-nulls-and-defaults)
  - [5.12 Date and time](#512-date-and-time)
  - [5.13 External types](#513-external-types)
  - [5.14 How values cross languages](#514-how-values-cross-languages)
  - [5.15 Per-type acceptance](#515-per-type-acceptance)
- [6. Modules and configuration](#6-modules-and-configuration)
  - [6.1 Modules](#61-modules)
  - [6.2 Module identity and versions](#62-module-identity-and-versions)
  - [6.3 Module YAML schema](#63-module-yaml-schema)
  - [6.4 Defaults and implementation status](#64-defaults-and-implementation-status)
  - [6.5 Precedence, merging and validation](#65-precedence-merging-and-validation)
  - [6.6 Project YAML](#66-project-yaml)
  - [6.7 Dependencies between modules](#67-dependencies-between-modules)
  - [6.8 Target selection](#68-target-selection)
  - [6.9 The app binary](#69-the-app-binary)
- [7. Naming and formatting](#7-naming-and-formatting)
  - [7.1 Case styles and naming categories](#71-case-styles-and-naming-categories)
  - [7.2 Default public names](#72-default-public-names)
  - [7.3 Prefixes and suffixes](#73-prefixes-and-suffixes)
  - [7.4 Acronyms, reserved words and collisions](#74-acronyms-reserved-words-and-collisions)
  - [7.5 Filenames](#75-filenames)
  - [7.6 Formatting and file headers](#76-formatting-and-file-headers)
  - [7.7 Public signature resolution](#77-public-signature-resolution)
  - [7.8 Swift names, labels and Apple exposure](#78-swift-names-labels-and-apple-exposure)
  - [7.9 Callable surfaces per target](#79-callable-surfaces-per-target)
  - [7.10 Public API without generator artifacts](#710-public-api-without-generator-artifacts)
- [8. Annotations](#8-annotations)
  - [8.1 Annotation catalog](#81-annotation-catalog)
  - [8.2 Universal annotations](#82-universal-annotations)
  - [8.3 Target annotations](#83-target-annotations)
  - [8.4 Generated Apple attributes](#84-generated-apple-attributes)
  - [8.5 Other generated attributes](#85-other-generated-attributes)
- [9. Output layout and imports](#9-output-layout-and-imports)
  - [9.1 Logical and physical identity](#91-logical-and-physical-identity)
  - [9.2 Cross-module output](#92-cross-module-output)
  - [9.3 Output directories and integration files](#93-output-directories-and-integration-files)
  - [9.4 Module public entry points](#94-module-public-entry-points)
  - [9.5 Shared target artifact ownership](#95-shared-target-artifact-ownership)
- [10. Compiler and templates](#10-compiler-and-templates)
  - [10.1 Pipeline](#101-pipeline)
  - [10.2 Responsibilities and backends](#102-responsibilities-and-backends)
  - [10.3 Determinism and incremental reuse](#103-determinism-and-incremental-reuse)
  - [10.4 Output ownership and publication](#104-output-ownership-and-publication)
  - [10.5 Template overrides](#105-template-overrides)
  - [10.6 Render context and safety](#106-render-context-and-safety)
  - [10.7 Input limits and trust](#107-input-limits-and-trust)
  - [10.8 Diagnostics](#108-diagnostics)
- [11. Native runtime and ABI](#11-native-runtime-and-abi)
  - [11.1 Responsibilities and ABI rules](#111-responsibilities-and-abi-rules)
  - [11.2 Typed function tables](#112-typed-function-tables)
  - [11.3 Contexts, attachments and admission](#113-contexts-attachments-and-admission)
  - [11.4 Initialization, construction and teardown](#114-initialization-construction-and-teardown)
  - [11.5 Call and return across the ABI](#115-call-and-return-across-the-abi)
  - [11.6 Lifecycle operations and runtime errors](#116-lifecycle-operations-and-runtime-errors)
  - [11.7 Handles and ownership tickets](#117-handles-and-ownership-tickets)
  - [11.8 Contract fingerprints](#118-contract-fingerprints)
  - [11.9 Physical ABI baseline](#119-physical-abi-baseline)
  - [11.10 Operational ABI inventory](#1110-operational-abi-inventory)
  - [11.11 Shared core across independently built libraries](#1111-shared-core-across-independently-built-libraries)
- [12. Memory and buffers](#12-memory-and-buffers)
  - [12.1 Buffer contracts](#121-buffer-contracts)
  - [12.2 Ownership matrix](#122-ownership-matrix)
  - [12.3 Host representations and rules](#123-host-representations-and-rules)
  - [12.4 Borrow scopes and aliasing](#124-borrow-scopes-and-aliasing)
  - [12.5 DataRef storage and retirement](#125-dataref-storage-and-retirement)
  - [12.6 Memory domains and zero-copy](#126-memory-domains-and-zero-copy)
  - [12.7 Proxy identity and cycles](#127-proxy-identity-and-cycles)
  - [12.8 Resource limits and accounting](#128-resource-limits-and-accounting)
  - [12.9 Race invariants and diagnostics](#129-race-invariants-and-diagnostics)
  - [12.10 Memory test evidence](#1210-memory-test-evidence)
- [13. Async, callbacks, streams and threads](#13-async-callbacks-streams-and-threads)
  - [13.1 Async operations](#131-async-operations)
  - [13.2 Operation lifecycle](#132-operation-lifecycle)
  - [13.3 Cancellation](#133-cancellation)
  - [13.4 Callbacks](#134-callbacks)
  - [13.5 Streams](#135-streams)
  - [13.6 Listeners and subscriptions](#136-listeners-and-subscriptions)
  - [13.7 Shutdown and scheduler rejection](#137-shutdown-and-scheduler-rejection)
  - [13.8 Execution domains and schedulers](#138-execution-domains-and-schedulers)
  - [13.9 Affinity annotation and configuration](#139-affinity-annotation-and-configuration)
  - [13.10 Sync, async, reentrancy and memory visibility](#1310-sync-async-reentrancy-and-memory-visibility)
  - [13.11 Host execution profiles](#1311-host-execution-profiles)
  - [13.12 Application threads and direct native entry](#1312-application-threads-and-direct-native-entry)
  - [13.13 Blocking native call from an application worker](#1313-blocking-native-call-from-an-application-worker)
  - [13.14 Capability transfer and ordering](#1314-capability-transfer-and-ordering)
  - [13.15 Host suspension and lifecycle events](#1315-host-suspension-and-lifecycle-events)
  - [13.16 Execution conformance](#1316-execution-conformance)
- [14. Interfaces and services](#14-interfaces-and-services)
  - [14.1 Ordinary object references come first](#141-ordinary-object-references-come-first)
  - [14.2 Service slots](#142-service-slots)
  - [14.3 Process runtime](#143-process-runtime)
  - [14.4 Calls, data and threads](#144-calls-data-and-threads)
  - [14.5 Observation](#145-observation)
  - [14.6 Example: a media player](#146-example-a-media-player)
  - [14.7 Failure semantics](#147-failure-semantics)
  - [14.8 Implementations created on first use](#148-implementations-created-on-first-use)
  - [14.9 Service tests](#149-service-tests)
- [15. Language backends](#15-language-backends)
  - [15.1 Common backend contract](#151-common-backend-contract)
  - [15.2 C](#152-c)
  - [15.3 C++](#153-c)
  - [15.4 Java](#154-java)
  - [15.5 Kotlin](#155-kotlin)
  - [15.6 Objective-C](#156-objective-c)
  - [15.7 Swift](#157-swift)
  - [15.8 Python](#158-python)
  - [15.9 Dart](#159-dart)
  - [15.10 Flutter integration](#1510-flutter-integration)
  - [15.11 C#](#1511-c)
  - [15.12 JavaScript](#1512-javascript)
  - [15.13 TypeScript](#1513-typescript)
  - [15.14 WebAssembly](#1514-webassembly)
  - [15.15 Platform specifics and runtime paths](#1515-platform-specifics-and-runtime-paths)
  - [15.16 Host attachment and disposal](#1516-host-attachment-and-disposal)
  - [15.17 Generated source and support integration](#1517-generated-source-and-support-integration)
- [16. Example applications](#16-example-applications)
  - [16.1 Shared modules](#161-shared-modules)
  - [16.2 HTTP client](#162-http-client)
  - [16.3 Camera and grayscale](#163-camera-and-grayscale)
  - [16.4 Fake login and repository](#164-fake-login-and-repository)
  - [16.5 Cross-language acceptance](#165-cross-language-acceptance)
- [17. Test specification](#17-test-specification)
  - [17.1 Test design policy](#171-test-design-policy)
  - [17.2 Python generator coverage](#172-python-generator-coverage)
  - [17.3 Compiler, configuration and output tests](#173-compiler-configuration-and-output-tests)
  - [17.4 Conformance inventory and evidence](#174-conformance-inventory-and-evidence)
  - [17.5 Type, value and ABI cases](#175-type-value-and-abi-cases)
  - [17.6 Memory safety and concurrency](#176-memory-safety-and-concurrency)
  - [17.7 Async, streams, executors and threads](#177-async-streams-executors-and-threads)
  - [17.8 Service, listener and lifecycle cases](#178-service-listener-and-lifecycle-cases)
  - [17.9 Public API and naming conformance](#179-public-api-and-naming-conformance)
  - [17.10 Support library integration](#1710-support-library-integration)
  - [17.11 Performance](#1711-performance)
- [18. Continuous integration](#18-continuous-integration)
  - [18.1 Jobs](#181-jobs)
  - [18.2 Isolated execution](#182-isolated-execution)
  - [18.3 Rules and evidence](#183-rules-and-evidence)
  - [18.4 Caching](#184-caching)
  - [18.5 Trust boundaries](#185-trust-boundaries)
- [19. Documentation and branding](#19-documentation-and-branding)
  - [19.1 Repository layout](#191-repository-layout)
  - [19.2 Document roles](#192-document-roles)
  - [19.3 User documentation and diagrams](#193-user-documentation-and-diagrams)
- [20. Acceptance gates](#20-acceptance-gates)

## 1. Product and scope

**One definition. Multiple languages. Native interoperability.**

A Flutter app may need an Android feature written in Kotlin and an iOS feature written in Swift. Without a shared contract, developers write the same models and connecting code several times and keep signatures, errors and memory rules in sync by hand.

PolyGlue removes that duplication. A contract is written once in an Interface Definition Language (IDL), and the Python generator emits native-looking types and bindings for each selected language. A binding is generated code that lets one language call another. The application still implements every method. The companion support library is the small runtime used at execution time. It is not a server and needs no JSON, network transport or Python in non-Python applications.

PolyGlue consists of a deterministic Python source generator and the version-matched companion `support/` sources. The generator reads IDL and module YAML and emits types, bindings, adapters, the generated source manifest and the ordinary integration metadata those bindings need. It does not compile, package, sign, publish or deploy consumer artifacts. Consumers own those steps with their own toolchains. PolyGlue CI compiles and runs generated code only as conformance evidence.

### 1.1 The idea in one picture

The same contract generates both sides of a connection. Either language can be the caller or the implementation when their runtimes can safely coexist.

```mermaid
flowchart TD
    IDL["One IDL contract: types and methods"] --> G["PolyGlue generator"]
    G --> A["Generated API for language A"]
    G --> B["Generated API for language B"]
    A <-->|Typed calls and results| R["Support library and generated adapters"]
    R <-->|Typed calls and results| B
    A --- C["Application A"]
    B --- P["Application B"]
```

| Term | Meaning |
| --- | --- |
| IDL | A language-neutral description of types and operations |
| Record | A named group of values, such as a user |
| Interface | A contract describing the methods an object offers |
| Consumer | Code that calls a method |
| Provider | Code that implements the method |
| Proxy | A generated object that forwards a call to another implementation |
| Adapter | Generated code that converts values and invokes the correct runtime |
| ABI | The binary rules both sides follow when calling each other |
| Service slot | The one implementation of an interface that every layer gets, set by any layer, where the last set wins |
| Module | The logical compilation and dependency unit, declared by a `module.yaml` |
| Project | A `polyglue.yaml` that lists modules generated together |
| Target | A selected programming language or integration profile |
| Public module, namespace or package | The language-native name through which a consumer imports generated code |
| Runtime | The support code that connects compatible language attachments |

PolyGlue generates the connection between languages, not business logic. A first project has one record and one interface method, generated for two languages, implemented in one and called from the other. Later steps add modules, optionals, async methods, callbacks, shared buffers and the registry.

### 1.2 Required outcomes

**Convention over configuration.** Public naming, module, package and namespace names, output layout and template overrides have deterministic documented defaults and granular overrides where meaningful (sections 6, 7 and 10). Internal symbols, temporaries, private storage and marshalling strategies are generator responsibilities, not configuration. A minimal module works without copying a template. A setting exists only when its user-visible benefit is documented.

**Language-native public APIs.** Each language gets an independently planned public API, not a transliteration of C ABI names or another language's syntax. Swift exposes no Objective-C prefixes by default, Kotlin inherits no JNI names and Dart exposes no C handles as application types. Public calls use native types, error and async conventions whenever they preserve the canonical contract. The implementation language is chosen independently of the public language. Ownership, type precision, ABI compatibility and executor safety are never traded for an idiomatic-looking signature.

- One IDL describes data models, repositories, services, callbacks, factories and async operations, and a module can import declarations from another module.
- A contract implemented in Kotlin can be consumed from Flutter, C++ or another runtime, and the same contract can be implemented in Dart or Swift.
- Memory is shared without copying only through explicit buffer types. Otherwise copies are explicit.
- The generator and the support library live in one repository and are versioned and tested together.
- Service slots let any layer set an implementation and every layer get it. Ordinary interface references work without them.

### 1.3 Non-goals and decisions

| Topic | Decision |
| --- | --- |
| Existing IDL compatibility | None. PolyGlue defines an independent language |
| Protocol Buffers | Out of scope |
| Network RPC | Out of scope. No mandatory transport or serialization |
| Provider as a built-in IDL type | Omitted. Interfaces and callbacks implement factories |
| Future syntax | `async` in IDL. Futures are target representations |
| Typed business errors | `Result<T, E>` |
| Global service locator | Optional, never required to invoke an interface |
| Python in production | Only when Python is a selected application runtime |
| External formatters | Optional. Generated source is readable by default |
| Universal cross-runtime sync dispatch | Not promised where thread or isolate constraints make it unsafe |
| Building, packaging and distribution | Owned by the consumer. PolyGlue only generates source |

Implementations are original, third-party notices are preserved and existing generator or runtime source is not copied. Dependencies are few, the runtime is small and no feature is claimed without verification.

### 1.4 Engineering boundaries

The implementation is small, direct and maintainable. Every component serves a real consumer, a documented contract or a credible failure mode. Only the current contract is implemented. Replaced code, obsolete configuration, aliases, version-detection branches and unused dependencies are removed with their callers, and old PolyGlue API, IDL, configuration, manifest and ABI formats are not preserved. Version and ABI checks reject incompatible artifacts and never route to legacy code. Failures are never hidden by defaults, silent retries, alternate implementations, ignored errors or workarounds. Explicit template inheritance, a deliberately selected provider override and safe finalization are defined behavior, not fallbacks. Unsupported operations fail with useful diagnostics.

The generator is one pipeline from IDL and configuration through semantic IR, target planning and rendering. Reusable ABI, ownership and invocation machinery lives in one support core with host-specific helpers, built from plain typed data and composition. Contributors follow the owner rules in AGENTS.md.

## 2. Supported languages and platforms

### 2.1 Language targets

Every language acts as a consumer and as a provider wherever its runtime permits the operation.

| Target | Boundary | Async surface |
| --- | --- | --- |
| C | Versioned C ABI | Completion function and opaque operation handle |
| C++ | C++20 interface over the C ABI | Awaitable or future |
| Java | JNI | CompletableFuture |
| Kotlin | JNI and JVM | suspend function |
| Objective-C | Objective-C++ | Completion block |
| Swift | Native Apple adapter | async throws |
| Python | CPython adapter | awaitable and async def |
| Dart | Dart FFI or web adapter | Future |
| Flutter | Dart bindings plus native plugin integration | Implemented on Android, iOS, macOS, Linux, Windows and the web |
| C# | .NET interop | Task |
| JavaScript | WebAssembly and JS adapter | Promise |
| TypeScript | JS implementation plus type declarations | Promise |

| Host family | Shared implementation boundary |
| --- | --- |
| C and C++ | One native core, one typed C ABI and a C++ RAII facade |
| Java and Kotlin | One JNI support layer, root management and model conversion, with different public async shapes |
| Objective-C and Swift | One Apple integration over the C ABI with shared ARC support where legal, and independent public callable surfaces |
| Python | One CPython integration |
| Dart and Flutter | One Dart API and FFI adapter, with Flutter supplying integration only |
| C# | One .NET interop integration |
| JS, TS and Dart Web | One JS bridge to the same core compiled to WASM, reused by TS declarations and the Dart facade |

Flutter is an integration target, not a language. TypeScript adds declarations to the shared JavaScript implementation. Java and Kotlin share one JVM model by default when both are selected, with independent ownership configurable (section 9). Swift and Objective-C share imported types or use distinct namespaced wrappers. Conflicting definitions are never generated. An adapter is not a second runtime, and its backend-specific code is limited to representation, host lifecycle, scheduling and typed invocation. Sharing is proven by tests, not inferred from similar syntax.

### 2.2 Platform matrix

| Platform | Required primary targets | Evidence |
| --- | --- | --- |
| Linux | C, C++, Java, Kotlin, Python, Dart, Flutter, C# | Native execution |
| Windows | C, C++, Java, Kotlin, Python, Dart, Flutter, C# | Native execution |
| macOS | C, C++, Objective-C, Swift, Java, Kotlin, Python, Dart, Flutter, C# | Native execution |
| Android | C, C++, Java, Kotlin, Dart, Flutter | Emulator, plus device smoke where required |
| Android XR | C, C++, Java, Kotlin | SDK build and compatible emulator or device |
| iOS and iPadOS | C, C++, Objective-C, Swift, Dart, Flutter | Simulator, plus device smoke where required |
| tvOS | C, C++, Objective-C, Swift | SDK build and simulator |
| watchOS | C, C++, Objective-C, Swift | SDK build and simulator |
| visionOS | C, C++, Objective-C, Swift | SDK build and visionOS simulator or device |
| Mac Catalyst | C, C++, Objective-C, Swift | SDK build and execution |
| Web browser | C and C++ via WASM, JS, TS, Dart and Flutter Web | Browser execution |
| Node.js | C and C++ via WASM, JS, TS | Node execution |

The table is the required coverage plan, not verified support. Each combination needs a capability entry and actual evidence. SDK floors in examples are illustrative until validated. Native visionOS support is independent of Flutter, and Flutter on visionOS depends on upstream engine support. Flutter Web uses the JS and WASM adapters, not `dart:ffi`. Build-only, emulator or simulator, browser and physical-device evidence are reported separately. An unavailable runner is a blocker, not a pass.

Status: with `targets.dart.web: true` the `dart` target also generates a Dart Web implementation over the generated JavaScript bundle through `dart:js_interop`, with the same public API as Dart Native and conditional exports in the package entry. It carries scalars with exact `BigInt` for 64-bit values, text, bytes, optionals, records, enums, flags, interfaces with static operations and references in both directions, sync and async calls and service slots shared with JavaScript and C++ on one WASM instance, and `examples/dart/web` runs in Chromium in `wasm.yml`. Lists, nested lists and lists of records cross as JavaScript arrays element by element, and scalar arrays as typed arrays, with 64-bit elements checked against their range before they become a `BigInt64Array` or `BigUint64Array`. Sets and maps cross as JavaScript `Set` and `Map` values in their order. A date crosses as the JavaScript `PolyGlueDate`, and a timestamp and a duration as exact `BigInt` microseconds and nanoseconds. A uuid crosses as its canonical lowercase text, a `Result` as the JavaScript `{ ok, value }` or `{ ok, error }` object, and a variant as the JavaScript `{ tag, value }` object. A generic record instance and a `specialize` alias use the JavaScript instance names, such as `BoxInt32`. An async operation a Dart class implements answers JavaScript with a promise that rejects with the `PolyGlueError` the Dart code throws. On the Web a `CancellationSource` is a JavaScript `AbortController`, and a call passes its token as the controller's `AbortSignal`, so a call with a token that is already cancelled fails with `cancelled` before the implementation runs, as in JavaScript. A Dart function passes to native code as a JavaScript function with the lifetime its parameter declares. A stream a call returns is a Dart `Stream` that reads the JavaScript `AsyncIterable`, pauses with its listener and cancels the native stream when the listener cancels. A buffer is a `PolyGlueData` that wraps the JavaScript one. A Dart implementation calls a scoped callback it receives as a Dart function over the JavaScript function the bundle lends. A stream a Dart implementation returns is a JavaScript `AsyncIterable` that pulls one item at a time through a `StreamIterator` and cancels the Dart subscription when the reader stops early. Interface inheritance follows Dart Native: a call-only hierarchy shares one library, a received reference becomes the most derived interface its implementation advertises through the bundle's `cast`, and an interface only Dart implements is still hosted by the JavaScript bundle, whose TypeScript types keep the markers. A Dart object passed as its base reaches native code as that base, as in JavaScript. A module imports the types of another module: each module calls through its own JavaScript module, a record or interface of another module crosses through that module's bridge, and the support package of a project lists the script of every Dart Web module, because a call cannot wait for an import. Public constants are the same Dart declarations as in Dart Native, including lists, exact `BigInt` arrays and bytes. The Web job of `flutter.yml` builds `examples/flutter/journal` with `flutter build web` and runs the journal checks in Chromium, with the app binary and the JavaScript modules next to the page. It is also the browser variant of the three-layer sample: C++, a JavaScript module of the page and Dart set one `PageOwner` slot in turn.

## 3. Generator usage and release policy

### 3.1 Command line

The CLI is named `polyglue`. A module is configured by `module.yaml` beside its IDL files, and a project that lists modules uses `polyglue.yaml`. IDL files use the `.idl` extension.

```bash
polyglue --version
polyglue analyze-sources --config modules/domain/module.yaml
polyglue validate --config modules/domain/module.yaml
polyglue generate --config modules/domain/module.yaml
polyglue generate --config modules/domain/module.yaml --target cpp --output build/generated/cpp
```

| Command | Responsibility |
| --- | --- |
| `polyglue analyze-sources` | Parse and resolve the selected modules and report source diagnostics |
| `polyglue validate` | Validate semantic contracts and the output plan for a target without writing files |
| `polyglue generate` | Generate types, bindings, adapters, the source manifest and integration metadata for a target |

CLI flags only choose the configuration file (`--config`), the target (`--target`) and the output directory (`--output`). Without `--target`, `validate` and `generate` process every target declared in the module YAML, each into `targets.<id>.output` or `generated/<id>` beside the manifest (section 6). `--json` selects machine-readable output, and `--overwrite-owned` explicitly authorizes regenerating files the manifest already owns (section 9). Every other setting lives in the module YAML (section 6). Without `--config`, the CLI reads `polyglue.yaml` in the current directory and never searches parent directories. A `module.yaml` applies built-in defaults and that module's settings. A `polyglue.yaml` processes each listed module and its dependency closure.

Validation completes before any write. A failure exits with code 1 and a diagnostic carrying a symbolic code, message, source span and related spans. Generation works offline from the installed package.

### 3.2 Installation and Python API

Development uses uv from a source checkout. After an authorized release, consumers may run `uvx polyglue` or install with pip, pin a version or use a modified checkout without changing their IDL. The wheel and sdist contain the grammar, built-in templates and the complete version-matched support sources. The CLI and the Python API share one resolver and plan.

```python
from polyglue.compiler import Compiler

compiler = Compiler.from_file("modules/domain/module.yaml")
compiler.validate("cpp")
compiler.generate("cpp", output, overwrite_owned=False)
```

### 3.3 Tooling and dependency policy

The generator runs on CPython 3.12 and newer and is developed on the latest stable CPython with uv, pyproject.toml with a src layout, uv.lock, Lark, Jinja2, safe YAML loading, typed dataclasses, argparse, pytest, pytest-cov and coverage.py with branch measurement, Hypothesis and Ruff. Support sources use C++20 and a C11 ABI with no required third-party runtime dependency.

```bash
uv sync --locked
uv run --locked ruff check .
uv run --locked ruff format --check .
uv run --locked pytest
uv build --no-sources
```

Every direct dependency, action, compiler and SDK uses the newest stable upstream release, verified at implementation time, and coupled toolchains are upgraded together. An older direct version needs a documented incompatibility and owner approval. Upgrades are deliberate (`uv add`, `uv lock --upgrade`) with the lockfile committed, and ordinary CI installs the committed resolution without changing it. Actions are pinned to immutable commits with the release tag in a comment, and native sources are pinned by revision or checksum. No parallel Python environment workflow, automatic dependency-update PR or scheduled repository mutation exists.

### 3.4 Version and release authorization

The current version is **0.0.1**, an unreleased development version. pyproject.toml holds the single canonical version, and the CLI version, generated metadata and source manifests derive from it. The ABI version and user module versions are independent. A `1.0.0` in an example module is illustrative.

- The version changes only when the owner explicitly requests it, never on commits, builds or green CI.
- A version change does not authorize a tag, GitHub Release, TestPyPI or PyPI upload or any other publication.
- Local and CI builds are identified by commit SHA and checksum and are not releases.
- Tags, releases and registry uploads require explicit owner authorization, and placeholder packages are never published.
- PyPI publication is prohibited until every mandatory acceptance gate passes on the exact candidate revision and the owner approves that specific version.

### 3.5 Future PyPI Trusted Publishing

The intended pending publisher is project `polyglue`, owner `polyglue`, repository `polyglue`, workflow `publish.yml` and environment `pypi`. No upload-capable workflow exists until the owner authorizes it. When authorized, publication is a manually dispatched, protected job that alone receives `id-token: write`, uploads the exact tested wheel and sdist through OIDC without stored tokens and never uses skip-existing.

## 4. IDL language

### 4.1 Files and modules

An IDL file has no module declaration. It belongs to the module whose `module.yaml` selects it, and that YAML owns the module name, sources and dependencies (section 6). All files of one module share one declaration scope, and imports name other modules by their YAML module name.

`modules/domain/idl/user.idl`:

```text
enum UserStatus {
    Active = 1,
    Inactive = 2,
    Blocked = 3
}

/// Represents a registered user.
record User {
    id: int64;
    name: string;
    email: optional<string>;
    loggedIn: bool = false;
    status: UserStatus = UserStatus.Active;
}
```

`modules/repository/idl/user-repository.idl`:

```text
import domain.User;
import domain.UserStatus;

interface UserRepository {
    async findById(id: int64): optional<User>;
    async findAll(): list<User>;
    async findByStatus(status: UserStatus): list<User>;
    async save(user: User): User;
    async saveAll(users: list<User>): list<User>;
    async count(): int64;
    async exists(id: int64): bool;
    async delete(id: int64): bool;
    async deleteAll(): void;
}
```

This is a core acceptance fixture. Status belongs to User, so findByStatus filters the same data that save and findById return, and loggedIn is a separate boolean. Every target implements and consumes these contracts across module and language boundaries without JSON conversion or handwritten bridges.

### 4.2 Language constructs

| Construct | Semantics |
| --- | --- |
| import | Compile-time symbol reference, independent of physical output |
| record | Independent value semantics with an idiomatic host representation |
| enum and flags | Explicit integer values and bit masks |
| variant | Tagged union with explicit alternatives |
| interface | Object identity, methods and cross-language references |
| callback | Typed callable with a sync or async completion contract and explicit lifetime |
| async | Modifier for an asynchronous method or callback |
| const | Typed constant |
| static | Explicitly bound operation without an instance receiver |
| public and private | Export visibility |
| generic parameters | Generic records instantiated with concrete arguments |
| specialize | Optional public alias and owner for a concrete instantiation |
| documentation | `///` comments copied to target documentation |
| annotations | Typed semantic or backend metadata (section 8) |

### 4.3 Lexical rules and syntax baseline

The checked-in Lark grammar is the single syntax definition, interpreted by one semantic resolver. The grammar is case-sensitive, and a file contains imports followed by declarations. Whitespace and `//` and `/* */` comments are insignificant outside literals, and a `///` comment attaches to the next eligible declaration. The parser records exact source spans and never decides target names or layouts.

- Identifiers are ASCII and match `[A-Za-z_][A-Za-z0-9_]*`. Keywords and builtin type names are reserved. Target-language keywords are handled by the naming planner (section 7).
- Annotation keys follow their registered grammar (section 8). Dotted paths name modules and qualified declarations.
- Literals are `true`, `false`, `null`, signed decimal integers, decimal floats with an optional exponent, double-quoted strings and qualified constant or member references. `[value, ...]` is a list, array or set literal and `{key: value, ...}` a map literal, with the expected type deciding.
- Strings are UTF-8 with escapes for quote, backslash, newline, carriage return, tab and Unicode scalars. Malformed escapes, unpaired surrogates and invalid encoding are rejected.
- Method modifiers appear in the order `static`, `async`. A method has no visibility of its own (section 4.5).
- There are no arithmetic expressions, implicit enum ordinals, host-language evaluation or legacy spellings.

```text
import domain.User;
import common.Page;

const MaxUsers: int32 = 100;

enum State {
    Idle = 0,
    Running = 1
}

flags Permission {
    Read = 1,
    Write = 2,
    ReadWrite = 3
}

variant Response {
    Success: User;
    Failure: string;
    NotFound;
}

record Filter {
    name: optional<string> = null;
    limit: int32 = MaxUsers;
}

async callback Changed(value: User): void;

interface Store {
    async find(id: int64): optional<User>;
    async find(filter: Filter): list<User>;
    async observe(@ownership("retained") listener: Changed): void;
}

interface ExtendedStore : Store {
    static async create(): ExtendedStore;
    async page(): Page<User>;
}

specialize common.Page<domain.User> as UserPage;
```

This grammar fixture needs real imported declarations. The overload needs explicit target names where it collides (section 4.7). The retained callback makes its provider responsible for removal and cleanup, with no implicit subscription. Duplicate names, ambiguous imports and unresolved references are rejected with related source locations.

### 4.4 Imports

```text
import domain.User;
import domain.{User, UserStatus};
import domain as model;
import domain.User as DomainUser;
```

Imports are explicit: a qualified symbol, grouped symbols, a module alias or a symbol alias. Wildcards are invalid, and imports and aliases are file-scoped. Unqualified names resolve from the module scope and explicit imports, and conflicting bindings are rejected rather than guessed. A module alias qualifies references without changing canonical names. A fully qualified name may disambiguate inside the declared dependency graph but never reaches an undeclared module, a path or a private declaration. The YAML supplies dependency edges, and imports select symbols, never files or packages. Resolution uses exact canonical module IDs, independent of paths, naming overrides and file order. Unknown, ambiguous or inaccessible symbols are diagnosed at their spans.

### 4.5 Visibility, constants and defaults

Declarations are public unless marked `private`. A private top-level declaration is module-local and cannot be imported, and no exported signature may expose it. All methods of a public interface form its public contract. Visibility affects export planning, not memory isolation.

Status: every target generates a private record, enum, flags, variant, callback and interface like a public one, so code of the module's own languages uses it unchanged, while an import from another module fails with `PRIVATE_SYMBOL` and a public signature that names it fails with `PRIVATE_SIGNATURE_TYPE`. A private constant generates nothing, because the field defaults that name it hold its evaluated value. The C and C++ streams sample and one interface of the Kotlin, Java, Python, C#, Swift, Objective-C, JS/TS and Dart samples are private.

Constants and field defaults are typed literals, constant references or enum and flags member references of a compatible type, such as `UserStatus.Active`. `null` is allowed only in optional positions. A `date` literal is the string `YYYY-MM-DD` of a Gregorian day from year 1 to 9999. A `timestamp` literal is the UTC string `YYYY-MM-DDThh:mm:ssZ` with at most six decimals, and never a leap second or another offset. A `duration` literal is the ISO 8601 string `PTnHnMnS` with an optional leading minus sign and at most nine decimals, and never days, because a calendar day is not always 24 hours. Each is computed with exact integers, and a malformed or out-of-range text fails with `INVALID_TEMPORAL_LITERAL`. A type without a literal form, such as `uuid`, `Result`, a record or an interface, rejects every other literal with `INVALID_LITERAL_TYPE`. Numeric literals are never narrowed through a host float and are range- and precision-checked against the resolved type. Empty collection literals need an expected concrete type. Duplicate keys and set elements are rejected, and array literals accept only scalars. There are no implicit conversions and no compile-time execution.

Constants and defaults are evaluated once before rendering into generated values, not runtime lookups. They must be materializable without runtime ownership, so active capabilities and borrows are rejected, including inside generic or external values. An absent optional or inactive variant branch creates no capability. Cyclic constant and default references, including through imports, are rejected, and expansion is bounded by the compiler limits (section 10). Mutable shared constant storage is never exposed.

### 4.6 Enums, flags and variants

Enums and flags use explicit integer assignments, with value rules in sections 5.2 and 5.8. Variant cases carry a typed payload (`Name: Type;`) or none (`Name;`). A payload-free case has only its tag and reuses the active-tag mechanism of `Result<void, E>`. Case names are distinct. Tags are zero-based in declaration order with no explicit tag syntax, so reordering cases changes the contract.

Declaration order is semantic for record fields, parameters, variant tags and function tables. Everywhere else generated order is documented and stable, independent of filesystem traversal or scheduling.

### 4.7 Interfaces, inheritance and overloads

**Inheritance.** `interface Child : Parent` declares at most one direct base. Multiple bases, mixins and diamonds are rejected, and independent roles use composition. Cycles, conflicting inherited declarations and unrepresentable mappings are rejected. An inherited operation keeps its declaring identity, and a derived provider implements every inherited instance operation. An upcast keeps the same implementation through a validated base view, with no duplicate provider or registration. A downcast succeeds only for an advertised compatible view, with no cross-language RTTI guessing. Facades preserve base views where the host lacks matching inheritance. A Swift final owning facade exposes a typed base-view conversion and a provider contract inheriting the base requirements. C#, Java, Kotlin and Dart use native inheritance only where it expresses the canonical view and otherwise a typed explicit conversion with the same ownership. An empty interface is rejected unless it inherits instance requirements. Registry registration is exact-interface only (section 14).

Status: C and C++ generate single inheritance with base views and `cast`, also from a base another module declares. Each C++ interface class binds an implementation through a protected virtual `polyglueBind`, which a derived class overrides with its own table, so an implementation passed or stored as a base of any module binds as its most derived interface. JS/TS generates a derived interface that extends its base in TypeScript, proxies with every inherited operation, provider tables that embed their base tables, and a `cast` on the derived interface's token that checks the advertised view through `polyglue_provider_supports`. A JavaScript object passed or stored as a base binds as the most derived interface it has every operation of, because each module declares its derived interfaces in the support when the app imports it, under every base they inherit, even a base of another module. Every module shares one map from proxies to their owners, so a proxy of one module lends its own reference and casts through another, and `ServiceRegistry.set` stores a proxy as the reference it already holds. C and C++ also inherit interfaces with async operations: an interface that inherits an async operation is async itself, its C++ `Provider` extends the `Provider` of an async base or the class of a synchronous one, its table embeds an entry of its own for every inherited operation, and the process runtime serves an async call through the base view the call names, as it does for a synchronous call. A provider stored or passed as a base binds through its virtual `polyglueBind` as its most derived interface. Kotlin inherits them too: the JNI glue gives every inherited async operation its own entry and finish under the derived index, and an async implementation binds through `polyglueProvide` as its most derived interface, in the scope of the service set that stores it or on `Dispatchers.Default` when it crosses as an argument. Java shares that glue and binds an async implementation through `polyglueProvide` the same way. Swift gives inherited async operations their own thunks under the derived storage and async methods on the derived proxy. Objective-C starts and delivers inherited async operations through the derived interface. Dart Native binds an async implementation with the start of its async operations, so a service slot stores it as its most derived interface, and Dart Web lends a Dart object as the most derived interface it implements, so JavaScript binds it with every inherited operation. JS/TS gives inherited async operations their own entries in the WebAssembly glue and finishes them through the export of the declaring operation. Python and C# inherit them with no other change, because their glue calls every operation through the derived table. Dart generates a derived interface whose base comes from another module as an `abstract mixin class` that implements the public `PolyGlueInherited` marker, so its `polyglueProvide` binds a Dart object as itself and the base module needs no list of its derived interfaces, on Dart Native and on Dart Web, where the object crosses as a JavaScript object with every operation of its most derived interface. Its static `cast` returns the same Dart object or a reference whose provider advertises it, and a call-only class is an `abstract base class` with a public `polyglue()` constructor, so a call-only class of another module can extend it. `ServiceRegistry.set` stores a proxy as the reference it holds, and a Dart object as its most derived interface. Swift generates a derived interface it implements as a protocol that refines its base protocol, and one implemented only in C or C++ as a class that subclasses its base class or conforms to its base protocol. A Swift provider binds nested tables with a thunk per inherited operation, a received reference becomes the most derived interface its provider advertises so `as?` casts it down, and a Swift implementation passed as a base interface is bound as the most derived protocol it conforms to. A protocol Swift implements cannot refine an interface Swift only calls. The base can come from another module: a derived protocol refines the public `PolyGlueInherited` protocol and its extension gives the default that binds it as itself, so Swift picks the most refined one at the conformance and a base module needs no list of its derived interfaces. A module adopts the received references of a foreign base as its own derived interfaces before it asks the declaring module, and `ServiceRegistry.cast(_:to:)` views any reference as a derived interface through `polyglue_provider_supports`. A class Swift only calls is `open` with a package initializer, so a class of another module can subclass it. Python generates a derived interface as a subclass of its base, also of a base another module declares, with provider tables that embed their base tables. Python finds the derived interfaces through the class hierarchy, so a base module needs no list of the modules that derive from it. A received reference becomes the most derived proxy its provider advertises, through `polyglue_provider_supports`, and a Python object passed or stored as a base is bound as the most derived interface it implements, so a C++ `cast` reaches it. C# generates a derived interface it implements as a C# interface that extends its base interface, and one it only calls as a class that extends the class of its base, or that implements the base interface C# may implement. A C# provider binds nested tables, a received reference becomes the most derived type its provider advertises so `is` casts it down, and a C# object passed or stored as a base binds as the most derived interface it implements. A class Python implements cannot derive from an interface Python only calls.

**Methods, not properties.** Interface operations always remain methods, including get and set names. There is no property keyword, method-to-property mapping, cached remote property or implicit change event, so dispatch, errors and blocking work are never hidden. Record fields map to ordinary native fields or accessors.

**Overloads.** An operation is identified by its declaring interface, logical name, ordered canonical argument types and instance or static discriminator. Parameter names, return type, `async` or display name alone cannot distinguish overloads. A redeclared inherited operation must match the declaring contract and keep its ID, or it is rejected. Collisions after lowering are rejected, including JVM erasure, Objective-C selectors, Swift labels and C symbols. C uses stable signature-derived symbols. A language without faithful overloads needs explicit distinct target names, never silent numbering. Adapters dispatch by resolved operation identity.

Status (overloads): C and C++ generate overloads within one interface and across inheritance. An operation that overloads an inherited one is overloaded too, so the base keeps its C name and the new operation gets a signature-derived one, such as `zoo_dog_name_bool`, and a C++ interface class and async provider bring the hidden base overloads back into scope with `using`. Swift, Kotlin, Java and C# emit real overloads, Kotlin and Java reject two overloads with one JVM erasure and C# rejects two with one CLR signature, such as `string` and `optional<string>`, both counting inherited operations. Objective-C, Dart, JS/TS and Python need a distinct `@objc.name`, `@dart.name`, `@javascript.name` or `@python.name` on every overload, including an overload of an inherited operation. The inheritance samples of every target call an overload of an inherited operation in both directions.

Status (Objective-C): a derived protocol inherits its base protocol, a call-only class subclasses its call-only base class, and each provider table embeds its base tables, so one provider serves every view. An object passed as a base lends its most derived interface, and `cast` on the service class or the call-only class returns the same implementation or `nil` through `polyglue_provider_supports`. C++ binds an implementation passed as a base with its most derived table, so a cast from any language finds it. The base can come from another module: a derived protocol adopts the public `PolyGlueObjcInherited` marker, and a lend walks the protocols of the object's class for the most derived marked protocol below the base, then lends through that protocol's service class, found by name. A missing service class fails the call instead of binding the base alone. Call-only classes are never restricted from subclassing, so a class of another module can subclass them. A service set lends, so a stored derived implementation keeps its derived interface. Interfaces with async operations inherit the same way on every target, checked by `examples/native-async-interfaces`, `examples/apple/inheritance`, `examples/apple/objc/zoo`, `examples/shelter`, `examples/java`, `examples/dart/inheritance`, `examples/dart/web`, `examples/wasm/advanced`, `examples/python` and `examples/csharp`.

Status (Kotlin): a derived interface extends its base interface, each provider table embeds its base tables, and a proxy reaches every inherited operation through one combined index. A proxy passed as a base lends its own reference, a Kotlin object passed as a base binds through the most derived interface it implements, and the companion `cast` returns the same implementation or `null` through `polyglue_provider_supports`. The base can come from another module: a derived interface Kotlin implements extends the public `polyglue.support.PolyGlueInherited` and overrides `polyglueProvide` to bind as itself, so JVM dispatch reaches the most derived binding with no list in the base module and no reflection that R8 could break. A module's JNI glue also reaches the operations its derived proxies inherit from another module, an interface Kotlin only calls is no longer sealed so another package can extend it, and a service set lends, so a stored proxy keeps its provider.

Status (Dart): a derived interface Dart implements is an `abstract interface class` that implements its base, and one Dart only calls is a final class that extends the class of a call-only base, so the adapters of one call-only hierarchy are parts of one library. Each provider table embeds its base tables and a Dart implementation reaches every inherited operation through one combined index. A received reference becomes the most derived interface its provider advertises through `polyglue_provider_supports`, so `is` and `as` cast it down, and a Dart object passed as a base binds through the most derived interface it implements. Dart Web inherits the same way, checked by `SignalBeacon` and `CampHearth` in `examples/dart/web`.

### 4.8 Implementation languages, static operations and factories

An interface may name the languages that implement it with markers after its name, as in Djinni: `+c`, `+cpp`, `+swift`, `+objc`, `+kotlin`, `+dart` and `+js`. An unknown or repeated marker is rejected. An interface without markers can be implemented in any language. The markers say where implementations live. They never change the canonical contract, so every language still calls every interface the same way.

A static operation is a typed operation without an instance receiver, and `static` precedes the other modifiers. As in Djinni, it is allowed only on an interface marked `+cpp` or `+c`, because the application defines it in that language and every other language calls it directly, such as `Greeter.create()`. There is no registration, lookup or runtime binding. A factory is an ordinary static operation returning an owning interface reference. The name `create` is only a convention.

The markers also split the roles. A language named by a marker can implement the interface. Every other language only calls it through a generated proxy and gets no implementable provider API for it, so a `+cpp` interface is call-only in Kotlin, Swift, Objective-C, Dart and JS/TS, and a `+kotlin +swift` interface is implementable in Kotlin and Swift and call-only in C++. An interface without markers can be implemented in any language, which service slots rely on.

```text
record Greeting {
    text: string;
}

interface Greeter +cpp {
    static create(prefix: string): Greeter;
    greet(name: string): Greeting;
}

interface GreetingListener +kotlin +swift +objc +dart +js {
    onGreeting(greeting: Greeting): void;
}
```

C++ declares the static operation in the generated class, and the application defines it next to its implementation:

```cpp
std::shared_ptr<app::Greeter> app::Greeter::create(std::string prefix) {
    return std::make_shared<CppGreeter>(std::move(prefix));
}
```

Every other language calls the type itself:

```swift
let greeter = try Greeter.create(prefix: "Hello")
```

```kotlin
val greeter = Greeter.create("Hello")
greeter.greet("Ana")
```

Internally the static operations of an interface form a hidden statics contract. Each static call reaches the C or C++ definitions through one statics provider and then uses the ordinary call path, so arguments, results, errors and ownership follow the instance rules (section 13). C exposes each static operation as a prefixed function. For a `+cpp` interface the generated C++ source provides the statics provider by calling the C++ static members. For a `+c` interface the application defines the generated statics function. An implementation in another language reaches C or C++ as an ordinary interface value passed as an argument or returned, such as a listener (section 14.1).

Static operations are not inherited and are not part of the instance table or the instance contract. A pure static interface has no instance proxy and cannot be a base, value, registry key, weak target or factory result.

Status: markers, their validation and the static rule are implemented. Synchronous static operations are generated for C and C++, and Kotlin, Swift and Objective-C call them directly. Kotlin, Swift, Objective-C and C++ follow the role split: a call-only interface is an open interface in Kotlin, where passing a Kotlin object for it fails with `InvalidArgument`, a final class in Swift, a class with class methods for its static operations in Objective-C and a C++ class only the generated proxy derives from, and only an implementing language has the service `set`. Kotlin, Swift and Objective-C pass and receive interface references as direct arguments and results of their calls. Dart calls static operations as static methods on the interface type through the app binary its isolate opened, a call-only interface is an `abstract final class` that only the generated proxy extends, Dart lends its own implementations and proxies as direct interface arguments, adopts returned references of call-only interfaces as proxies that the collector releases, or `release()` at once, and has `ServiceRegistry.set` only for an interface Dart may implement. Implementations in Kotlin, Swift, Objective-C, Dart and JS/TS take and return direct interface references: an argument is retained for the implementation, and a result is handed to native code, which releases it after the caller has retained it. In Kotlin, Dart and JS/TS a returned proxy hands its reference over. Dart receives references to any interface: on Dart Native, a reference to one of the isolate's own implementations returns that same Dart object, and on Dart Web it returns a reference that calls it. Kotlin, Swift and Objective-C also pass interface references inside records, optionals and `Result` values in both directions: a caller lends the references it passes and adopts the ones a native result holds, which the native glue retains for it, and an implementation retains what it receives and transfers what it returns. Dart and JS/TS do the same through a per-call exchange, and Dart reads only records whose references are to interfaces Dart calls. Kotlin, Swift and Dart pass direct interface references to and from async operations. C and C++ also reference interfaces with async operations: the reference is always an async proxy, `X::wrap` binds a local provider once, and the same provider comes back as a proxy over it. Kotlin, Java, Swift, Objective-C, Dart, JS/TS and C# reference an interface with async operations that they only call, so a static such as `static shared(): HttpClient` returns the same async proxy that its service slot does, and `kotlin.yml`, `java.yml`, `objective-c.yml`, `dart.yml`, `wasm.yml` and `csharp.yml` call `create()` and `shared()` and await the result. Python passes interface references as direct arguments and results and inside records, variants, optionals, `Result` values, lists and map values in both directions through a per-call exchange. Python calls them too, and `python-bindings.yml` awaits the async operations of an interface `create()` returns. Every managed target also passes references to an interface with async operations that it implements, as direct arguments and results, and receives them back, Dart Native as its own object: C++ awaits the managed implementation, and a reference that comes back answers its async operations. Dart receives no reference to an interface it implements, whether its operations are async or not. A Python implementation binds to the event loop that is running when it is lent, so C++ awaits it from another thread. C and C++ generate async static operations of `+cpp` interfaces: they run on the statics provider in the context of the process runtime, a C caller starts them with the operation's own function name and no context or provider, and C++ declares one function the application defines with a `Completion` and one that every caller uses and that returns a `polyglue::Future`, proven by `examples/native-async-statics` in the C++ workflow. Python awaits them as `async def` static methods, proven by `Kiln.bake` in `examples/python`. Kotlin calls them as `suspend` functions of the companion object and Java as static methods that return a `CompletableFuture`, proven by `Clinic.vaccinate` in `examples/shelter` and `Bank.convert` in `examples/java`. Swift awaits them as `async throws` static methods, proven by `Planner.remind` in `examples/apple/timeline`. Objective-C calls them as class methods with a completion block and a cancellable start, proven by `schedule` in `examples/apple/objc/timeline`. Dart Native awaits them as static methods that return a `Future`, proven by `Darkroom.expose` in `examples/dart/buffers`, and Dart Web awaits the JS/TS promise, proven by `Archive.file` in `examples/dart/web`. JS/TS awaits them as static methods that return a `Promise`, proven by `Timer.alarm` in `examples/wasm/advanced`. C# awaits them as static methods that return a `Task` and take an optional `CancellationToken`, proven by `Bank.AuditAsync` in `examples/csharp`, so every target calls async static operations of `+cpp` interfaces. An async operation also carries references inside its values on every target. A Swift protocol cannot host type-level calls, so the static operations of an interface Swift implements are in a caseless enum named after it, such as `ClockStatics.system()`, the shape of Djinni's Swift statics without the underscore. An interface with only static operations is pure static: every target generates its static calls and no instance type, proxy, provider or service slot, such as a Swift caseless enum and a Kotlin object. JS/TS follows the role split too: it calls static operations on the interface export, such as `Greeter.create(...)`, passes JavaScript implementations and returned proxies as direct interface arguments, adopts returned references as proxies that the collector releases, or `release()` at once, and has `ServiceRegistry.set` only for an interface JavaScript may implement.

### 4.9 Generics and specialization

The generic baseline is generic records, including nested concrete uses. Generic methods and open runtime types are not supported.

```text
record Page<T> {
    items: list<T>;
    page: int32;
    pageSize: int32;
    total: int64;
    hasNext: bool;
}
```

```text
import common.Page;
import domain.User;

interface PagedUserRepository {
    async findPage(page: int32, pageSize: int32): Page<User>;
}
```

Concrete instantiations are collected automatically from reachable signatures. Every target except C++ uses one concrete generated type per instance, such as `PageUser`, with the prefix or module name its language needs. C++ uses the template `Page<User>`. The canonical identity is the qualified definition plus canonical type arguments, not the rendered name or consuming module. The optional `specialize common.Page<domain.User> as UserPage;` adds a public alias and, where needed, an explicit owner without creating a second record. Conflicting owners, incompatible aliases, unbound parameters and infinite expansions are rejected.

**Ownership.** Each reachable concrete identity has exactly one physical owner in the module dependency closure, resolved before target filtering and independent of generation order.

- An explicit `specialize` in a module that reaches the definition and every argument owns it.
- Otherwise the owner is the one module that uses the instance, reaches the definition and all arguments and is reachable from every other use. A module that never uses an instance owns it only through a `specialize`, so a module generated on its own emits every instance it owns.
- When no unique owner exists, the diagnostic names the competing uses and the project adds an explicit `specialize`.
- A private non-escaping instantiation may use a private physical name with the same identity.
- The owner, arguments, visibility and physical names are recorded in the generated manifest. Duplicates are never generated.

Status: source analysis expands every concrete generic use with its arguments substituted, rejects illegal positions with the expansion chain, enforces `max_specializations` and `max_specialization_depth` on the instantiation graph and resolves each owner by explicit `specialize` or the use every other use reaches. C and C++ generate the instances a module owns, with C++ explicit specializations and `specialize` aliases. Objective-C generates each owned instance as its own class named after its C name, such as `PageUser` for `Page<User>`. Kotlin does the same with a class per instance and a `typealias` per `specialize` name. JS/TS generates a class per instance, such as `PageUser`, and exports each `specialize` alias as the same class. A module that imports a generic record uses the instances its dependency owns on every target, through the dependency's own types and specialize names, and an explicit `specialize` must be reachable from every module that uses the instance. A module also creates and owns instances of a generic record another module defines, which C++ emits as explicit specializations in the defining module's namespace, and every module declares the templates of all the generic records it defines. The manifest records each instance the module owns with its arguments, C name and specialize names (section 10.4). Swift generates each instance the module owns as its own struct named from its definition and arguments, such as `PageUser`, and a `specialize` alias as a `typealias`. An argument can be any type a record field holds, including lists, optionals, interface references and `DataRef`, which C names in snake_case, such as `shop_page_data_ref`.

Status: Dart generates the instances a module owns as classes named after their C names, such as `BoxInt32` for `Box<int32>`, and a `specialize` name as a `typedef` of its instance class.

**Resolver rules.** Symbols are predeclared across all source files before references resolve. Module dependency cycles are rejected independently of legal recursive type graphs. By-value layout cycles are checked after expansion, while finite indirection through a collection or capability is legal. Parsing and expansion are bounded by the compiler limits (section 10).

## 5. Type system

### 5.1 Type catalog

| Group | IDL types |
| --- | --- |
| Scalar | bool, int8, int16, int32, int64, uint8, uint16, uint32, uint64, float32, float64 |
| Text and binary | string, bytes |
| Collections | `list<T>`, `set<T>`, `map<K,V>`, `array<T>` |
| Optional and variant | `optional<T>`, variant |
| Named | record, enum, flags, interface |
| Special memory | DataView, MutableDataView, DataRef |
| Errors | `Result<T,E>` |
| Time and identity | date, timestamp, duration, uuid |
| Behavior | callback, async method or callback, `Stream<T>` |
| Lifetime and control | `WeakRef<T>`, CancellationToken |
| External | Declared type with per-target adapters (section 5.13) |

`void` is return-only, including the payload-free success of `Result<void, E>`, and every value position containing void is rejected. `null` is a literal, not a type. Constants, factories, inheritance and generics are language features, not wire types.

`list<T>` is the general ordered sequence. `array<T>` is a variable-length sequence of bool or fixed-width integer and float elements with a typed contiguous representation where the host supports one. A generic parameter substituted with a permitted scalar is legal. Records, references, collections, optionals, enums, flags and external types are rejected as array elements, even when an adapter uses a scalar. Both sequences share one conversion, validation and ownership engine. Bool arrays use explicit 0 and 1 bytes. Neither form implies zero-copy, and shared memory uses the buffer types (section 12).

### 5.2 Value and error rules

- Strings cross as validated UTF-8 with explicit lengths, and invalid Unicode fails. Tests cover non-ASCII, supplementary characters, embedded NUL and empty strings.
- Integers never silently truncate. Floats follow section 5.4.
- Null, absent, empty and zero are distinct.
- Enums are closed sets of unique signed 32-bit values, and flags closed unsigned 32-bit masks. Unknown values and bits are rejected at the boundary.
- `Result<T, E>` carries business success or failure. E is a legal non-void owning value, and neither branch contains a scoped borrow or a stream.
- Runtime failures such as conversion errors, missing services and invalid handles use a separate status, and cancellation is a separate terminal status. No exception unwinds across the ABI. A failed invocation never looks like absence or a business error.
- External types need imports, a canonical representation, adapters, ownership and tests for each target, with no fallback for an unmapped target.

```text
enum LoginError {
    InvalidCredentials = 1
}

interface Auth {
    async login(username: string, password: string): Result<User, LoginError>;
}
```

C++ uses one PolyGlue Result type. Swift uses `Result` when E conforms to `Error` and a generated tagged result otherwise, and an error enum may conform to `Error` without making Result throw. Other targets use a native or generated tagged result. Business errors never become unexpected exceptions. An async declaration wraps the mapped return type in the target's async mechanism.

### 5.3 Type mapping contract

These tables are the default public APIs, not native layouts. The C and WASM columns are the conceptual boundary representation, not a frozen ABI (section 11). Wrappers are small, typed and named by the naming rules (section 7), and exist only where a native type cannot preserve the full value or lifetime contract. Lowering is shared by type family. Every numeric conversion checks range and type. A pointer, offset or handle is valid only inside its owning runtime or WASM instance. Stream acquisition returns an owning stream handle, distinct from the subscription handle (section 13).

#### Meaning and native boundary

| IDL | Meaning | C | WebAssembly |
| --- | --- | --- | --- |
| `bool` | True or false | uint8_t (0/1) | i32 (0/1) |
| `int8` | Signed 8-bit integer | int8_t | i32, checked |
| `int16` | Signed 16-bit integer | int16_t | i32, checked |
| `int32` | Signed 32-bit integer | int32_t | i32 |
| `int64` | Signed 64-bit integer | int64_t | i64 |
| `uint8` | Unsigned 8-bit integer | uint8_t | i32, checked |
| `uint16` | Unsigned 16-bit integer | uint16_t | i32, checked |
| `uint32` | Unsigned 32-bit integer | uint32_t | i32 bit pattern |
| `uint64` | Unsigned 64-bit integer | uint64_t | i64 bit pattern |
| `float32` | 32-bit floating-point value | float | f32 |
| `float64` | 64-bit floating-point value | double | f64 |
| `string` | Unicode text | UTF-8 descriptor | UTF-8 in linear memory |
| `bytes` | Independent binary value | Owned byte descriptor | Owned byte buffer |
| `void` | Successful return with no payload | Status, no payload | Status, no payload |
| `record` | Named group of values | Generated value or handle | Canonical fields |
| `enum` | One declared integer value | int32_t + constants | i32, checked |
| `flags` | Combined named bits | uint32_t + constants | i32 bit mask |
| `variant` | One of several tagged alternatives | Tagged value + destroy | Tag + active payload if declared |
| `list<T>` | Ordered sequence | Typed descriptor or handle | Length + elements |
| `set<T>` | Unique values | Typed descriptor or handle | Canonical unique elements |
| `map<K,V>` | Keys mapped to values | Typed descriptor or handle | Canonical key/value pairs |
| `array<T>` | Scalar sequence with typed contiguous storage | Sequence lowering with typed scalar storage | Length + typed scalar buffer |
| `optional<T>` | Absent or present value | Presence tag + payload | Presence tag + payload |
| `Result<T,E>` | Business success or business error | Tagged result + destroy | Tag + active payload |
| `interface` | Reference to an implementation | Typed opaque handle | Context-local typed handle |
| `callback` | Callable passed to another implementation | Function table + context | Typed callback handle |
| `async method / callback` | Operation with asynchronous completion | Completion + operation handle | Operation handle + completion |
| `Stream<T>` | Owning stream with a separate subscription | Stream handle + subscription handle | Stream handle + subscription handle |
| `WeakRef<T>` | Reference that does not retain the object | Weak handle | Context-local weak handle |
| `CancellationToken` | Owning cancellation observation without source authority | Token handle | Token handle |
| `date` | Calendar date without time | int64_t epoch days | i64 epoch days |
| `timestamp` | UTC instant, exact microseconds | int64_t UTC microseconds | i64 UTC microseconds |
| `duration` | Signed elapsed nanoseconds | int64_t nanoseconds | i64 nanoseconds |
| `uuid` | 128-bit identifier | 16-byte value | 16 canonical bytes |
| `DataView` | Scoped read-only borrowed memory | Validated borrow token + const pointer/length | Validated borrow token + scoped offset/length |
| `MutableDataView` | Scoped exclusive writable memory | Validated exclusive borrow token + pointer/length | Validated exclusive borrow token + scoped offset/length |
| `DataRef` | Shared owning buffer reference | Owning handle | Context-local owner handle |
| `external` | User-defined host type with a canonical mapping | Declared type and adapter | Declared canonical representation |

#### Native and JVM public APIs

| IDL | C++ | Java | Kotlin | Objective-C | Swift |
| --- | --- | --- | --- | --- | --- |
| `bool` | bool | boolean | Boolean | BOOL | Bool |
| `int8` | std::int8_t | byte | Byte | int8_t | Int8 |
| `int16` | std::int16_t | short | Short | int16_t | Int16 |
| `int32` | std::int32_t | int | Int | int32_t | Int32 |
| `int64` | std::int64_t | long | Long | int64_t | Int64 |
| `uint8` | std::uint8_t | short | UByte | uint8_t | UInt8 |
| `uint16` | std::uint16_t | int | UShort | uint16_t | UInt16 |
| `uint32` | std::uint32_t | long | UInt | uint32_t | UInt32 |
| `uint64` | std::uint64_t | BigInteger | ULong | uint64_t | UInt64 |
| `float32` | float | float | Float | float | Float |
| `float64` | double | double | Double | double | Double |
| `string` | std::string | String | String | NSString | String |
| `bytes` | `std::vector<uint8_t>` | byte[] | ByteArray | NSData | Data |
| `void` | void | void / Void | Unit | void | Void |
| `record` | struct | Immutable class | data class | NSObject model | struct or imported model |
| `enum` | enum class | Generated enum | enum class | NS_ENUM | enum |
| `flags` | Flags wrapper | Flags wrapper | Flags wrapper | NS_OPTIONS | OptionSet |
| `variant` | Named case wrappers in a tagged value | Tagged class | Sealed class | Tagged object | Associated-value enum |
| `list<T>` | `std::vector<T>` | `List<T>` (boxed) | `List<T>` | NSArray of boxed or typed objects | [T] |
| `set<T>` | std::set or hash set | `Set<T>` | `Set<T>` | NSSet of canonical keys | `Set<T>` or canonical-key wrapper |
| `map<K,V>` | std::map or hash map | `Map<K,V>` | `Map<K,V>` | NSDictionary with canonical keys and boxed values | `Dictionary<K,V>` or canonical-key wrapper |
| `array<T>` | std::vector or exact typed wrapper (bool uses wrapper) | Exact primitive array or wrapper | Primitive or unsigned array or wrapper | Owned typed array wrapper | Typed array or wrapper |
| `optional<T>` | `std::optional<T>` | Nullable boxed T or wrapper | T? or wrapper | Nullable object or boxed optional | `Optional<T>` |
| `Result<T,E>` | PolyGlue Result | Generated Result | Sealed Result | Tagged result object | Result or tagged enum |
| `interface` | Owning interface reference | Native interface or class | Native interface or class | Protocol or class | Native protocol, or same-name owning facade for mixed interfaces (section 7) |
| `callback` | Callable wrapper | Functional interface | Function or SAM | Block | Closure |
| `async method / callback` | Awaitable or future | CompletableFuture | suspend | Completion block | async throws |
| `Stream<T>` | Owning async stream | Owning stream + Publisher adapter | Owning Flow adapter | Owning stream + subscription block | Owning AsyncSequence adapter |
| `WeakRef<T>` | Weak interface reference | Weak handle wrapper | Weak handle wrapper | Weak handle wrapper | Weak handle wrapper |
| `CancellationToken` | Token wrapper | Token wrapper | Token wrapper | Token wrapper | Token wrapper |
| `date` | std::chrono::year_month_day | LocalDate | LocalDate | Calendar date wrapper | Calendar date wrapper |
| `timestamp` | `sys_time<microseconds>` | Instant | Instant | Exact wrapper + NSDate conversion | Exact wrapper + Date conversion |
| `duration` | std::chrono::nanoseconds | Duration | java.time.Duration | Exact duration wrapper | Duration or exact wrapper |
| `uuid` | UUID value wrapper | UUID | UUID | NSUUID | UUID |
| `DataView` | Scoped read-only span | Checked read view | Checked read view | Checked read view | Scoped read-only access |
| `MutableDataView` | Scoped writable span | Checked write view | Checked write view | Checked write view | Scoped writable access |
| `DataRef` | RAII owner | Retained buffer owner | Retained buffer owner | Retained buffer owner | Retained buffer owner |
| `external` | Declared type and adapter | Declared type and adapter | Declared type and adapter | Declared type and adapter | Declared type and adapter |

#### Managed and web public APIs

| IDL | Python | Dart native | Dart Web | C# | JavaScript | TypeScript |
| --- | --- | --- | --- | --- | --- | --- |
| `bool` | bool | bool | bool | bool | boolean | boolean |
| `int8` | int | int | int | sbyte | number | number |
| `int16` | int | int | int | short | number | number |
| `int32` | int | int | int | int | number | number |
| `int64` | int | BigInt | BigInt | long | bigint | bigint |
| `uint8` | int | int | int | byte | number | number |
| `uint16` | int | int | int | ushort | number | number |
| `uint32` | int | int | int | uint | number | number |
| `uint64` | int | BigInt | BigInt | ulong | bigint | bigint |
| `float32` | float | double | double | float | number | number |
| `float64` | float | double | double | double | number | number |
| `string` | str | String | String | string | string | string |
| `bytes` | bytes | Uint8List | Uint8List | byte[] | Uint8Array | Uint8Array |
| `void` | None | void | void | void | undefined | void |
| `record` | Frozen dataclass | Immutable class | Immutable class | record or class | Immutable object | Readonly model + runtime object |
| `enum` | Enum | enum | enum | enum | Frozen constants | Checked numeric type |
| `flags` | IntFlag or checked wrapper | Flags wrapper | Flags wrapper | Flags enum or wrapper | Checked mask | Checked mask |
| `variant` | Tagged dataclass union | Sealed class | Sealed class | Tagged record hierarchy | Tagged object | Discriminated union |
| `list<T>` | list[T] | `List<T>` | `List<T>` | `IReadOnlyList<T>` | Array | `ReadonlyArray<T>` |
| `set<T>` | set[T] | `Set<T>` | `Set<T>` | `IReadOnlySet<T>` | Set | `Set<T>` |
| `map<K,V>` | dict[K,V] | `Map<K,V>` | `Map<K,V>` | `IReadOnlyDictionary<K,V>` | Map | `Map<K,V>` |
| `array<T>` | Owned typed buffer or exact scalar sequence | Exact TypedData or wrapper | Exact TypedData or wrapper | T[] or owned typed wrapper | TypedArray or exact scalar wrapper | TypedArray or exact scalar wrapper |
| `optional<T>` | T or None, or wrapper | T? or wrapper | T? or wrapper | T? or wrapper | T or null, or wrapper | T or null, or wrapper |
| `Result<T,E>` | Tagged result | Sealed Result | Sealed Result | Generated Result | Tagged object | Discriminated union |
| `interface` | Native class or ABC | Native interface or class | Native interface or class | Native interface, abstract class or facade | Native class and same-name runtime export | Native type and same-name runtime export |
| `callback` | Callable | Typed function | Typed function | Delegate | Function | Typed function |
| `async method / callback` | Awaitable (async def provider) | Future | Future | Task | Promise | Promise |
| `Stream<T>` | Owning async iterable adapter | Owning Stream adapter | Owning Stream adapter | Owning `IAsyncEnumerable<T>` adapter | Owning AsyncIterable adapter | Owning `AsyncIterable<T>` adapter |
| `WeakRef<T>` | Weak handle wrapper | Weak handle wrapper | Weak handle wrapper | Weak handle wrapper | Weak handle wrapper | Weak handle wrapper |
| `CancellationToken` | Token wrapper | Token wrapper | Token wrapper | CancellationToken adapter | AbortSignal adapter | AbortSignal adapter |
| `date` | datetime.date | Calendar date wrapper | Calendar date wrapper | DateOnly | Calendar date wrapper | Calendar date wrapper |
| `timestamp` | Exact wrapper + aware datetime conversion | Exact wrapper + UTC DateTime conversion | Exact wrapper + UTC DateTime conversion | Exact wrapper + DateTimeOffset conversion | bigint + Date conversion | bigint + Date conversion |
| `duration` | Exact wrapper + timedelta conversion | Exact wrapper + Duration conversion | Exact wrapper + Duration conversion | Exact wrapper + TimeSpan conversion | bigint nanoseconds | bigint nanoseconds |
| `uuid` | uuid.UUID | UUID wrapper | UUID wrapper | Guid | Canonical UUID string | Canonical UUID string |
| `DataView` | Checked read view | Checked read view | Checked read view | Scoped read-only access | Checked host or linear-memory view | Checked host or linear-memory view |
| `MutableDataView` | Checked write view | Checked write view | Checked write view | Scoped writable access | Checked writable memory view | Checked writable memory view |
| `DataRef` | Retained buffer owner | FFI buffer owner | Web buffer owner | SafeHandle owner | Host or linear-memory owner | Host or linear-memory owner |
| `external` | Declared type and adapter | Declared type and adapter | Declared type and adapter | Declared type and adapter | Declared type and adapter | Declared type and adapter |

Java unsigned values use checked wider types. Kotlin uses exact unsigned types over checked JNI bit carriers. JavaScript and Dart Web never pass exact 64-bit values through Number, and a signed JS or WASM bit pattern is not the unsigned value until decoded. C and Objective-C use explicit boxing or tagged forms for optionals, variants and generic collections. Records and collections never share mutable identity across a boundary, while interface and DataRef references retain ownership explicitly.

Status: JS/TS generates `Result` as a frozen object tagged by `ok`, typed as a discriminated union in TypeScript, lists of enums and flags with every element checked in both directions, public constants as frozen SCREAMING_SNAKE_CASE exports with exact BigInt and float values, variants as frozen objects tagged by their case and typed as a discriminated union, `date` as a `PolyGlueDate` calendar wrapper, and `timestamp` and `duration` as exact bigint values with `PolyGlueTimestamp` conversions to `Date` that never round. JS/TS passes lists of records, variants, optional elements and inner lists as read-only arrays, `set<K>` as a `Set` and `map<K, V>` as a `Map` of exact primitive keys, all through the packed layout of `polyglue::detail::RecordListWords` that the Dart and JNI glue share, and a key that native code repeats fails as an invalid descriptor. A list of interface references crosses as a synchronous argument or result and inside a record, an optional or a result, and a JavaScript implementation that returns a proxy retains a new owner for the caller. Lists of records that hold interface references cross the same way. A map whose values hold interface references crosses the same way. JavaScript has no overloading, so every overload needs its own `@javascript.name`, and two operations with one JavaScript name are rejected as a name collision.

Status: Dart generates lists of enums and flags as `List<E>` read-only snapshots, converting each element through the type's `fromRawValue` or `fromBits` in both directions, and public constants as top-level camelCase declarations that are `const` when Dart evaluates them at compile time and otherwise `final` over unmodifiable values, with exact `BigInt` and float values. Dart also generates lists of records, variants, optionals and nested lists as read-only `List<T>` values. Each list crosses as one packed byte value in the layout of `polyglue::detail::RecordListWords`, which the JNI glue shares: the element count, then each element's words and the size and bytes of each of its byte slots. A variant is a `sealed class` with one `final class` per case named after the variant and the case. Dart also generates `set<K>` as a read-only `Set<K>` and `map<K, V>` as a read-only `Map<K, V>`, packed in the same layout as the list of their keys or of their entries, each a key followed by its value, and it rejects a repeated key that native code sends. Dart has no overloads, so every overload needs a distinct `@dart.name`, and generation fails otherwise. Dart Native passes lists of interface references, lists of records that hold them and map values that hold them in both directions, and Dart Web rejects them.

Status: Objective-C generates `Result<T, E>` as an immutable class named after its types, such as `DemoBookFaultResult`, with `isSuccess`, `value`, `error` and success and failure constructors, so a business failure stays a result while a runtime failure is an `NSError`. Lists of enums and flags are `NSArray<NSNumber *>` with every element checked in both directions, and lists of records, interface references, optional elements and nested lists are `NSArray` of the generated objects with `NSNull` for an absent element, releasing every converted element when one fails. Public constants use the prefix and PascalCase: scalars, enums and flags are `static const` values with exact integer limits and float bits, and strings, lists and arrays are immutable objects created once. A variant is an immutable class with one factory per case, a `tag` enum and a payload property per case that is `nil` or zero for another case, and a tag the native side never declared fails with `InvalidDescriptor`. `date`, `timestamp` and `duration` are the support classes `PolyGlueDate`, `PolyGlueTimestamp` and `PolyGlueDuration` (Swift sees `ObjcDate`, `ObjcTimestamp` and `ObjcDuration`) with exact days, microseconds and nanoseconds, floor division for instants before 1970 and no dependence on the host time zone. Sets and maps are `NSSet` and `NSDictionary` with `NSNumber` for boolean, number and enum keys and values and `NSNull` for an absent optional value. Objective-C equality already keeps exact string, number and enum keys apart, so no key wrapper is needed, each key is checked on entry and a repeated key from the other language fails with `InvalidDescriptor`. Each overload of an operation needs its own `@objc.name`, and two methods that end with the same selector fail with `OBJC_NAME_COLLISION`. The generated `isEqual:` and `hash` of records, variants and results follow the float rule of section 5.8 through optionals, lists, maps and nested lists. A variant payload also holds an interface reference, a callback or a `DataRef`, and lists hold dates, timestamps and durations.

Status: Swift generates lists of enums and flags as `[E]` crossing as raw values, with every element checked in both directions, and lists of records, interface references, optional elements and nested lists as Swift arrays. A Swift list with structured elements converts every element into an arena that keeps the copied bytes and lent providers alive until the native call returns and frees them when converting a later element fails. Public constants are module-level camelCase `let` values with exact integer limits and float bits, and list constants are Swift values that a copy cannot change.

Status: Swift generates a variant as an `enum` with associated values that crosses by tag, rejects an unknown tag with `.invalidDescriptor` and converts inside record lists through the arena. `date`, `timestamp` and `duration` are the exact wrappers `PolyGlueDate`, `PolyGlueTimestamp` and `PolyGlueDuration`: a date validates Gregorian components and the year 0001 to 9999 range, and a conversion from `Date` or `Duration` fails with `.precisionLoss` instead of rounding and with `.conversionFailed` outside the range. Swift enum cases and flags members are camelCase, as section 7.2 requires. Variant payloads with interface references stay rejected. Sets become `Set` and maps Swift dictionaries, in every position including records, lists, optionals and map values. A `string` element or key is the canonical key `PolyGlueTextKey`, which compares and hashes the exact UTF-8 bytes instead of Swift's canonical String equality, so U+00E9 and U+0065 U+0301 stay distinct keys, and a duplicate key read from the native side fails with `.invalidDescriptor`. Swift emits real overloads, labeled by the IDL parameter names. Overloads always differ in their canonical parameter types and distinct IDL types map to distinct Swift types, so they never collide until `@swift.label` exists.

Status: Kotlin generates lists of enums and flags as read-only `List<E>` crossing as raw values, with every element checked through `fromRawValue` or `fromBits` in both directions. Lists of records, optional elements, interface references and nested lists of scalars, records and interface references cross the JNI boundary as one packed byte array per list, decoded into read-only lists, and a list element that fails to decode closes the references already adopted. A list of interface references crosses as an argument, a result, a record field, an optional payload and a result branch, and a Kotlin or Java implementation that returns a proxy retains a new reference for the caller, so the proxy stays usable. Lists of records that hold interface references cross the same way, and the glue releases every reference a Kotlin implementation transfers inside them. Public constants are top-level `val` values named in `SCREAMING_SNAKE_CASE` in a file facade named after the module, such as `ShopConstants`, with exact integer limits and float bits, read-only list constants and array constants that return a new copy on each read. Kotlin variants are sealed classes with a `data object` for each case without payload and a `value` for each case with one, crossing as the tag word followed by the widest case, and an undeclared tag fails with `InvalidDescriptor`. A variant case may hold an interface reference directly or inside a record, an optional, a list, a map or a nested list in Swift, Objective-C, Kotlin, Java, Python, C#, Dart Native, JS/TS, C and C++, which the variant retains and releases like a record field. A case also holds a `Result` or a `DataRef` on every target, directly or inside a record, an optional or a list, and a case holds a callback that its reader owns. Kotlin generates `set<K>` and `map<K, V>` as read-only `Set` and `Map` values that cross the JNI boundary as one packed list of keys or entries, with sets and maps nested in map values and interface references in map values, and a key that native code sends twice fails with `InvalidDescriptor`. Kotlin overloads are real Kotlin overloads, and two overloads whose parameters erase to the same JVM types fail with `KOTLIN_NAME_COLLISION`.

Status: C and C++ generate records and variants that list themselves, directly or through others, with forward declarations of the records, their lists and their helpers. A record that reaches itself through an optional or map value is rejected, and the managed targets reject records that list themselves. Every target generates optional constants and `bytes` constants, where a `bytes` literal is a list of numbers from 0 to 255 and Dart gives a read-only `Uint8List` view. Every target except C renders `bytes` field defaults, and each new record gets its own copy.

Status: every target takes `Result<T, E>` as a parameter, as a record field and as an optional payload or list element, in synchronous and async operations, validated at the call like any other argument. A result a record, optional or list embeds is emitted among the value layouts, before the value that holds it. Python takes them as the `Success` and `Failure` support values, and every other managed target as its own generated or support result type.

### 5.4 Equality, keys and numeric conversion

**Keys.** Map keys and set elements are limited to bool, integers, string, enum and uuid, plus external types whose adapters preserve one of those representations injectively in both directions. String equality is exact Unicode scalar sequence equality, which is byte equality of valid UTF-8, with no normalization, case folding, trimming or collation. U+00E9 and U+0065 U+0301 are distinct keys. UUID keys are 16 network-order bytes and canonical strings in JS.

Where host equality could merge distinct keys or split equal ones, such as Swift String normalization, Python bool versus int or JavaScript reference keys, the generator emits an immutable canonical-key wrapper with canonical equality and hashing, also at the public construction boundary because a merged host dictionary cannot recover lost keys. Objective-C keys also support NSCopying. An ordered comparator must distinguish exactly the canonical keys. Entries are validated after adapter conversion and before publication, and partial conversions are released on failure. Duplicate keys fail, with no last-wins policy. Machine hashes may differ across languages, but equality and accepted key sets agree. Set and map iteration order is not portable.

**Integers.** Values are range-checked mathematically before narrowing. Fractional Number input, booleans as integers and unsafe 64-bit Number input are rejected. C bool accepts only 0 and 1.

**Floats.** Narrowing to float32 uses IEEE-754 round-to-nearest ties-to-even. Signed zero and representable subnormals are preserved, and a finite input that overflows to infinity fails. NaN and infinities are valid with their classification preserved, without a promise about NaN payload bits. Tests use exact bit expectations, not float equality.

### 5.5 Legal value positions

Positions are validated recursively after generic and external expansion. The rules are identical on every target, and a host's ability to store a pointer never makes a forbidden position valid.

- `optional<optional<T>>` is rejected, including through substitution or aliases. An optional record, a list of optionals or a Result containing an optional is legal.
- DataView and MutableDataView are direct synchronous parameters only. External borrowed representations obey the same rule, and no scoped capability escapes through an adapter or alias.
- `WeakRef<T>` requires a concrete interface type, not a value, callback, stream, open generic or registry proxy. Upgrading returns an owning reference or absence for an expired object of the right origin. A wrong-origin or malformed token is an error, not absence.

  Status: C and C++ pass `WeakRef<T>` as a parameter, result, record field and optional value of a synchronous operation. The C ABI adds a weak ticket kind with `polyglue_provider_weaken`, `polyglue_weak_upgrade`, `polyglue_weak_retain` and `polyglue_weak_release`. An upgrade takes a strong reference atomically and reports absence after the last owner, and a wrong-kind or wrong-origin token is an error. C++ wraps it as `polyglue::WeakRef<T>` with `lock()`, and weakens only a reference that crosses as a provider. Swift passes `WeakRef<T>` in the same positions as `PolyGlueWeakRef<T>`, whose `lock()` opens the interface while it lives, in both directions, proven by `Downloader.remember`, `Downloader.watch` and `Uploader.weigh` in `examples/apple/callbacks`. Objective-C passes it in the same positions as `PolyGlueObjcWeakRef<T>`, whose `lockWithError:` opens the interface while it lives, in both directions, proven by `Timeline.remember`, `Timeline.rewatch` and `Timeline.relayWatch` with an Objective-C retoucher in `examples/apple/objc/timeline`. Kotlin passes it as `PolyGlueWeakRef<T>` in parameters and results of synchronous operations in both directions, weakens a native-provided reference with `toWeakRef()`, and is proven by `Shelter.remember`, `Shelter.recall` and `Shelter.recognize` with a Kotlin retoucher in `examples/shelter` on the JVM with CheckJNI. Java passes it in the same positions as `PolyGlueWeakRef<T>`, with a static `weaken()` on each weak target, proven by `Darkroom.remember`, `Darkroom.recall` and `Darkroom.recognize` with a Java retoucher in `examples/java` on the JVM with CheckJNI. Python passes it in the same positions as `PolyGlueWeakRef[T]`, with a static `weaken()` on each interface, proven by `Darkroom.remember`, `Darkroom.recall` and `Darkroom.recognize` with a Python retoucher in `examples/python`. Kotlin, Java and Python also pass it as a record field and an optional value in both directions: their word glue marks every value that holds a weak ticket at any depth, so a caller lends and adopts it, an implementation retains and transfers it, and the glue retains, releases and forgets weak tickets while skipping an empty one, proven by `resight` and `relaySighting` with a `Sighting` record in `examples/shelter`, `examples/java` and `examples/python`. C# passes it as `PolyGlueWeakRef<T>` in the same positions, with a static `Weaken()` on each weak target and `Dispose()` for the weak ticket, proven by `Scanner.remember`, `Scanner.recognize`, `Scanner.resight` and `Scanner.relaySighting` with a C# `Spotter` in `examples/csharp`. JavaScript and TypeScript pass it as `PolyGlueWeakRef<T>` in the same positions, with `weaken()` on each weak target and `release()` for the weak ticket, proven by `Darkroom.remember`, `Darkroom.recognize`, `Darkroom.resight` and `Darkroom.relaySighting` with a JavaScript `Retoucher` in `examples/wasm/advanced` on Node and Chromium. Dart passes it as `PolyGlueWeakRef<T>` in the same positions on native platforms and on the Web, with a static `weaken()` on each weak target, which must be an interface Dart calls, proven by `Darkroom.remember`, `Darkroom.recognize`, `Darkroom.resight` and `Darkroom.relaySighting` with a Dart `Retoucher` in `examples/dart/buffers` and by the shared journal checks natively and in Chromium. C and C++ also pass it as a list element, a map value, a `Result` value and a stream item, and through async operations directly and inside records and lists: the async arguments, the completed payload and every stream item retain each weak ticket they hold in place and release it with themselves, proven by `Doorbell.gather`, `Doorbell.rooms`, `Doorbell.find`, `Doorbell.knock`, `Doorbell.plan`, `Doorbell.visitors` and `Doorbell.shifts` in `examples/native-weak-references` under ASan, UBSan and TSan, with async completions and stream items sent from another thread. Every other target also passes it as a list element, a map value and a `Result` value of the arguments and results of synchronous operations in both directions, proven by `Shelter.roster` and `Shelter.occupant` with the `line`, `rooms` and `first` of a Kotlin retoucher in `examples/shelter` on the JVM with CheckJNI and on the Android emulator, by `Darkroom.roster` and `Darkroom.occupant` with a Java retoucher in `examples/java` on the JVM with CheckJNI, and by the same operations with a Python retoucher in `examples/python` and a C# spotter in `examples/csharp`, and by `Checker.roster` and `Downloader.occupant` with a Swift uploader in `examples/apple/callbacks`, and by `Timeline.roster` and `Timeline.occupant` with an Objective-C retoucher in `examples/apple/objc/timeline`, by `Darkroom.roster` and `Darkroom.occupant` with a Dart retoucher in `examples/dart/buffers`, by `Journal.roster` and `Journal.occupant` with a Dart spotter in the journal checks natively and in Chromium, and by `Darkroom.roster` and `Darkroom.occupant` with a JavaScript retoucher in `examples/wasm/advanced` on Node and Chromium. A record field also holds a list, a map value or a `Result` of weak references on every target, proven by `regroup` and `relayCrowd` with a `Crowd` record in each of those examples. Every target also passes weak references through async operations, directly and inside records that hold lists, maps and results of them, as arguments and results in both directions: a delivered result and the arguments lent to an async implementation are retained for the weak references the receiver keeps, proven by `noticeLater`, `regroupLater` and `relayLater`, which hands a `Crowd` to the async `regroupLater` of the managed implementation, in each of those examples, with C++ awaiting the managed operation on a worker thread or, on WebAssembly, in a coroutine. Every target also passes weak references as stream items and inside the records it streams, in both directions: a reader retains each weak ticket of the event it takes before the event is cleared, and a producer lends each one it offers, proven by `members`, `crowds`, `relayMembers` and `relayCrowds`, which return the streams of the managed implementation through C++, in each of those examples, with C++ producing on a worker thread or, on WebAssembly, offering each item as the reader asks for it. A Swift module generates the weak functions of every interface it declares, so a Swift weak reference to an interface of an imported module works, proven by `Users.remember` and `Users.recall` in `examples/apple/modules`.
- `Stream<T>` is an owning capability with a legal non-void owning item. It appears only as a return value, including async returns, never as a field, key or nested element. A reusable producer is modeled as a factory interface.
- Callback parameters, including optional ones, are scoped by default. Callbacks returned or stored in owning values are owning and have an explicit release path.
- A CancellationToken observes cooperative cancellation state. It is not cancellation authority, a boolean or an operation handle (section 13).

### 5.6 Dart integer profile

Dart uses BigInt for int64 and uint64 and int for narrower integers on every platform, and the API never changes with selected platforms. `targets.dart.integer_profile` accepts `portable` (the default) and `native`, an explicit opt-in mapping signed int64 to int for a native-only package. `native` is invalid when Web is selected, and no other profiles exist. Flutter uses the Dart package's profile and cannot change the public types of an imported Dart dependency.

Status: `targets.dart.integer_profile` is implemented. `portable` keeps the generated output unchanged, and `native` maps signed `int64` to `int` in fields, parameters, results, defaults and constants, `array<int64>` to `Int64List` and `list<int64>` to `List<int>`, while `uint64` stays `BigInt`. `native` with `targets.dart.web: true` fails with `CONFIG_VALUE`.

One public Dart declaration graph sits over separate private FFI and JS adapters. Native 64-bit conversion preserves the full bit pattern without building an overflowing int, using validated fixed-width chunks where needed. The Web adapter uses exact BigInt or checked bits. Tests check both extremes and values above 2^53 with the same Dart consumer on native and Web, comparing signatures as well as values.

### 5.7 Lowering rules

For every concrete instantiation the type planner resolves an exact representation, both conversion directions, ownership kind, legal positions, nullability, key semantics, capability needs and any checked wrapper. Missing coverage fails validation. Records and variants are validated snapshots that copy value leaves and retain reference leaves, never a memcpy of host objects. Bytes are independent values, snapshotted or exclusively transferred without an observable alias. Strings never use NUL-terminated-only ABIs or JNI modified UTF-8. JVM enum ordinals are never the IDL value. .NET Guid uses an explicit mixed-endian conversion. External types never pass a foreign pointer as a scalar.

**JVM.** Java signed arrays use byte[], short[], int[], long[], float[], double[] and boolean[]. Unsigned 8, 16 and 32-bit arrays use short[], int[] and long[] with range checks, and uint64 uses BigInteger[] or an explicitly configured exact bit wrapper. Kotlin uses UByteArray, UShortArray, UIntArray and ULongArray with the required opt-in. Shared Java-owned models keep Java field signatures. Java generic arguments and CompletableFuture results use boxed primitives and Void for payload-free success. Legal null elements are preserved, so null-rejecting factories are avoided. Mutable arrays and containers are snapshotted.

**Apple.** Foundation collections and lightweight generics box scalars with checked range and numeric kind, including the NSNumber bool distinction. Variants and Results use tagged wrappers, and optional scalars and elements use boxes. nil never enters a collection, and NSNull is not a second presence state. BOOL converts to a canonical byte, and NSInteger and Swift Int never substitute for int64. Completion APIs distinguish success with absence from NSError failure, using an explicit status or result box when the importer cannot express both.

**Python, Dart, .NET and JS.** Python bool is not integer input, and mutable bytes-like input is snapshotted. Python typing and TypeScript types never replace boundary validation. .NET bool, char, string and platform-sized long are not canonical layouts, so the boundary uses a byte bool, fixed-width integers and length-delimited UTF-8. JS checks BigInt64Array and BigUint64Array support and rejects detached buffers, holes, undefined and coercions, and TypeScript uses the same runtime checks. Mutable typed arrays are snapshotted or transferred only under the value contract.

**Void, failures and lengths.** Payload-free success maps to a C status, C++ void and `Future<void>`, Java void and `CompletableFuture<Void>`, Kotlin Unit, Swift Void, Python None, Dart `Future<void>`, .NET Task and JS `Promise<void>`. Native descriptors use uint64 byte and element lengths, validated against size_t, JS safe indices, JNI jsize and host bounds before narrowing. WASM32 offsets are checked inside the owning instance. Checked multiplication, range, stride, depth, allocation and cumulative element budgets apply before allocation or access (section 12).

### 5.8 Compound values and equality

**Records.** A record has independent value semantics. Mutable leaves are copied, moved or snapshotted at construction, assignment and call capture, with copy-on-write only where proven. A native value struct may mutate its own fields. Reference-based models use immutable fields or protected storage with defensive copies, so no caller mutates another record through an alias. A mutable independent return container is legal, and a writable alias into a protected record is not. There is no mutable-record mode. Interface, retained callback, weak, token and DataRef leaves keep capability identity and independent ownership without deep copies. Releasing a value releases each of its leaves once.

**Structural equality.** Records compare by logical type and ordered fields, variants by type, tag and payload, optionals by presence, Result by tag and payload, sequences and bytes by ordered contents, sets by canonical membership and maps by canonical keys and values regardless of order. Strings compare by scalar sequence and time and uuid values canonically. Floats compare after width conversion with all NaNs equal and +0 distinct from -0, which is an equality policy, not a change to arithmetic. Generated equality and hashing agree, with canonical helpers where host equality cannot match. External types compare only with a proven canonical comparison. Mutable value records compare current snapshots but expose no stable hash. Equality and hashing are not derived across capability leaves. Fixed interface handles in one context get an explicit validated identity comparison, never based on pointers, proxy addresses or registry selection. Records with capabilities may expose documented non-portable host identity and are never portable keys. Hashes are process-local, unlike fingerprints.

Status: C++ records and variants generate `operator==` over `polyglue::ValueEquality`, which applies the float rule through optionals, lists, maps and results, and generate no hash because C++ records are mutable. Swift records, variants, enums and flags are `Hashable` through the package protocol `PolyGlueStructural`, which also compares text by exact scalars. JS/TS records have `equals()` and `hashCode()`, and variants have `equals` and `hashCode` on the object that builds their cases. C# records and variant cases generate `Equals` and `GetHashCode` wherever the equality of the compiler would not follow the rule, which are floats, bytes, arrays, lists, sets, maps and results that hold them. A record or variant that holds an interface, callback, DataRef, weak reference, stream or cancellation token at any depth gets none of them, and in C# it keeps the equality of the C# compiler. Objective-C records, variants and results implement `isEqual:` and `hash` with the float rule at any depth, and compare an interface or a block they hold by object identity, checked by `examples/apple/objc/timeline`. `examples/native-equality` runs the rules in C++ under sanitizers, in Swift and in Node with a strict TypeScript check, and the ledger checks in `examples/csharp` run them in C#.

**Cycles.** Adapters detect cyclic host value graphs on the current conversion path before descending. Shared acyclic subvalues are snapshotted separately each time. Interface reference cycles are legal identity relationships. Depth and aggregate budgets apply to acyclic graphs too.

**Flags.** Declared members are distinct single nonzero bits, plus an optional named zero and named combinations that OR declared bits. Undeclared bits, negative values, duplicate names and duplicate values are rejected, with no implicit aliases, ordinals or signed reading of bit 31. The checks cover defaults, external conversions and dynamic input.

**Payload-free Result.** `Result<void, E>` is a distinct specialization, not an optional result or null T. Its error branch owns exactly one E, its success branch has no value or placeholder, and every target exposes real factories, accessors and a tag.

| Target | Default void-success form |
| --- | --- |
| C and WASM | Tagged value with no active success payload and a separate runtime status |
| C++ | PolyGlue `Result<void, E>` specialization |
| Java | `Result<Void, E>` with `success()` and no active payload |
| Kotlin | PolyGlue `Result<Unit, E>`, with Unit as a host-only marker |
| Objective-C | Generated tagged object with a success constructor and typed error |
| Swift | `Result<Void, E>` when E conforms to Error, otherwise a generated tagged enum |
| Python | Generated `Result[None, E]` with a tagged success |
| Dart | Generated `VoidResult<E>` with a success constructor |
| C# | Generated `VoidResult<E>`, never void as a generic argument |
| JS and TS | Tagged success object without a value property, a discriminated union in TS |

Kotlin's standard Result has one parameter and exception semantics, so it is never the business Result. A host-only Unit, Void or None marker never becomes an ABI payload. Async wrappers carry the exact specialization, such as `Task<VoidResult<E>>`, never a bare Task.

**Bool storage.** C++ `list<bool>` may use `std::vector<bool>` with element-wise conversion. `array<bool>` uses a typed owner with canonical 0 and 1 bytes and checked access, never a pointer from `std::vector<bool>`. JVM boolean arrays promise no byte layout. A C bool buffer is explicit uint8_t values, each validated. Contiguous optimizations for other element types need proven representation, layout, alignment, aliasing and lifetime. Managed objects and packed bits are never reinterpreted as native arrays.

### 5.9 Construction, destruction and execution domains

Every lowering has a construction and destruction plan beside its conversion plan, classifying value or capability semantics, initialization state, ownership, mutability, host affinity, transfer and cleanup. Immutability or ownership alone does not imply thread safety or Swift Sendable. A capability descriptor can cross attachments in one context, but use, retain, release and conversion follow the owner's execution domain (section 13). Host objects, thread-local state, tasks, futures, threads and native pointers are never untyped IDL values.

| Type category | Initialization and destruction | Thread and async contract |
| --- | --- | --- |
| Scalars, enum, flags, time, uuid | Validate width, range and declared values | Snapshot value |
| string and bytes | Validated content with explicit length, destroyed by the matching owner | Independent snapshot, shared immutable storage only with proven lifetime |
| record and collections | Construct children transactionally, publish after success, destroy only initialized children | Snapshot value leaves, retain capability leaves, mutation is not thread-safe |
| optional, Result, variant | Storage, then active branch, then tag, destroy only the active payload | Transfer tag and active child, never inactive memory |
| interface and retained callback | Validate the descriptor, own the host root and code lease before publication | A handle grants no invocation on arbitrary executors, owner admission applies |
| WeakRef | Validated non-owning identity, never retains the object | Atomic strong acquisition only while origin and provider are live |
| CancellationToken | Retains observation state, not source authority | Atomic sticky signal, no implicit cancel on destruction |
| DataRef | Initialized owner, range, deleter and access policy | May cross async, data access needs a storage lease, not implicitly immutable |
| DataView and MutableDataView | Scoped borrow with an initialized range and access lease | Direct sync argument only, never queued or captured |
| Stream | Owning source capability, subscription separate | Async acquisition and bounded delivery, no implicit producer thread |
| External type | Canonical expanded plan with explicit adapter ownership | Conversion only on a permitted domain |

**C aggregate states.** An owning C aggregate distinguishes raw, initialized-empty, constructed, moved-from (initialized-empty) and destroyed storage. Only initialized-empty storage is a valid out slot, and generated init, destroy, clone and move helpers enforce this. Where a zero tag names a real branch, the ABI provides a separate initialization-state mechanism, because zeroed memory is not a valid value. Generated code never reads a tag from uninitialized storage, frees a stale pointer or destroys a moved-from child twice. A failed construction leaves the out slot initialized-empty, tracking initialized children locally until commit. An initialized-empty required value is never consumed as valid.

**No fabricated defaults.** No default constructor fabricates a required provider, callback, token, enum, date or reference, so required-argument constructors and checked factories are generated. Absence, empty values, zero and payload-free success remain valid distinct values. Host finalizers are RAII or backup cleanup, not a substitute for thread-affine drain. These rules cover constants, defaults, callbacks, async results, stream items and external types. Host input mutated concurrently is not read atomically, so the caller synchronizes, snapshots or transfers exclusive ownership.

**Temporal arithmetic.** Epoch conversions avoid intermediate overflow at both int64 extremes, including negating INT64_MIN and multiplying truncated seconds, through checked arithmetic or a proven wider intermediate. C++ chrono, Swift Duration, JVM java.time, .NET ticks and Dart and Python conversions use no unchecked casts, and wrapper convenience operations reject unrepresentable results. A date validates Gregorian components and its range before building a host object. A null or empty descriptor is never a valid uuid, date or reference.

### 5.10 Value model per target

These are default strategies, not configurable mutability profiles, and readonly syntax alone is not proof.

| Target | Default strategy for independent value models |
| --- | --- |
| C | Validated owning descriptor with typed construction and access. Raw struct mutation is trusted native use, and every ingress validates and snapshots |
| C++ | Native value struct with checked construction and independent copy and move |
| Java | Final private fields with defensive copies or immutable owned views. Arrays return as copies |
| Kotlin | val properties with defensive ownership of collections and arrays, including generated copy. Paired Java-owned models keep the Java representation |
| Objective-C | readonly properties, explicit constructors and recursively protected leaves, because immutable Foundation containers are shallow |
| Swift | Native struct with value or COW storage and owned wrappers for reference-backed values. Imported Objective-C models prove the same semantics. No blanket Sendable |
| Python | Frozen model with immutable stored containers or defensive copies, because a frozen dataclass is shallow |
| Dart and Flutter | final fields with copied storage and unmodifiable or copied collections. TypedData never aliases hidden storage |
| C# | readonly or private storage and checked factories. IReadOnly interfaces are not immutability, arrays are copied and default struct state is validated |
| JS and TS | Runtime-protected value fields, because readonly and shallow freeze are insufficient. Typed arrays, Map and Set are copied or wrapped read-only. User capability objects are not frozen |
| WASM | Native owning descriptor, with the host model following JS and TS |

A field may be omitted only when it has a declared default or is optional (section 5.11). The generator never invents zeros, empty containers, an epoch date, a nil uuid, an enum member, a variant, a Result or a provider for a required field. A host that always offers `default(T)` rejects an unconstructed value at ingress or uses a representation without that default. Constructor, copy, equality and accessor tests use mutable nested input and capability leaves.

**Conversion domains.** Each conversion runs on the host that owns its input: caller to canonical before accepted publication, canonical to provider after permitted dispatch, result to canonical before completion and canonical to consumer on its delivery domain. An adapter needing another executor requires explicit preparation there or a proven owning transfer. Inaccessible objects are never queued, borrowed memory never survives suspension and a sync call never becomes dispatch-and-wait. Each conversion has its own rollback, and no partial result becomes visible.

### 5.11 Optional values, nulls and defaults

Every value position is non-null unless its canonical type permits absence, including through an external mapping, which keeps its documented absence semantics without a second untagged null. There is no untyped null or implicit nullable mode. An optional parameter is never omittable: every call supplies every argument, and an optional one accepts explicit absence.

At the ABI each optional has one presence tag, absence carries no payload and inactive payloads are never touched. Defaults apply only when constructing a record with omitted fields. Decoders receive constructed fields and never reapply defaults, and no omission sentinel is transported.

| Input or state | Meaning |
| --- | --- |
| Required field omitted | Error unless it has a declared default |
| Required field explicitly null | Error, even with a default |
| Optional field omitted | Declared default, otherwise absent |
| Optional field explicitly null | Absent, not the default |
| Present empty string, list or bytes, zero or false | A real present value |
| Direct nested optional | Invalid, use a named variant |
| Successful optional return without a value | Success with absence |
| Failed Result, runtime error or cancellation | Distinct from absence |

```text
record Profile {
    name: string;
    nickname: optional<string>;
    biography: optional<string> = "New user";
    scores: list<optional<int32>>;
}

variant UserUpdate {
    Unchanged;
    Clear;
    Value: User;
}
```

A missing biography becomes "New user", an explicit null stays absent and an empty biography stays present. A three-state update is a named variant, and its payload-free cases allocate nothing.

Targets use native nullable types where they preserve presence and box only where a host cannot represent the value, such as Objective-C scalar elements. JVM collections keep legal null elements. Python uses None and JS and TS use explicit null. A nullable field is not an optional property of the constructed TS model, while constructor input types may mark omittable fields optional, distinct from explicit null. TS output requires `strictNullChecks` and `exactOptionalPropertyTypes`. Explicit undefined and sparse holes are rejected in value positions, except the payload-free void result. Missing fields are detected before defaults apply. A missing map key differs from a present key with an absent value.

Conformance covers required-null rejection, default versus explicit absence, nested optional rejection, payload-free variant states, missing keys versus absent values, nullable elements, empty and zero values, absent async results and cleanup of partially converted optional collections.

### 5.12 Date and time

Date and time types are built in, and the catalog stays limited to section 5.1. Colors, vectors, money and coordinates use ordinary IDL or external types. An instant, a calendar date and a duration are distinct, and a date is never a local-midnight timestamp. Dates use the proleptic Gregorian calendar. Timestamps use UTC with POSIX epoch semantics and no leap-second encoding, never local time, locale text or floating-point seconds.

| IDL type | Canonical value | Meaning |
| --- | --- | --- |
| timestamp | int64 microseconds since 1970-01-01T00:00:00Z | Exact UTC instant |
| date | int64 days since 1970-01-01, years 0001 to 9999 | Calendar date without time or timezone |
| duration | int64 nanoseconds | Signed elapsed time |
| uuid | 16 bytes in network order | UUID value |

The mapping tables in section 5.3 give each target's date types. A native type is used directly only when it represents the full contract. Otherwise one small exact wrapper per semantic type offers checked native conversions, with no precision or timezone profiles. The canonical range is never narrowed per target. Out-of-range or finer-precision host values fail conversion, so JS Date is never reduced to milliseconds and nanoseconds are never rounded to Python, Dart or .NET units. Explicit rounding is an application choice.

Instants cross as UTC epoch microseconds. Aware input is normalized to the same instant and produced host values carry UTC. Naive or ambiguous local date-times are rejected unless the application resolves them first, and conversion never reads the host default timezone. A date crosses as epoch days, so a birthday never moves to another day. Time zones and zoned date-times are modeled as records or external types, with no timezone library in core. Negative instants use checked integer arithmetic, and hosts with whole seconds plus non-negative nanoseconds split with floor division, so -1 microsecond is 1969-12-31T23:59:59.999999Z. Android uses java.time only where the configured SDK floor or explicitly declared and tested desugaring supports it, and an unsupported floor fails validation. A narrower public host type uses an external type.

Status: C and C++ generate the three types, and Kotlin maps them to `java.time.LocalDate`, `Instant` and `Duration`, checking the date range, splitting negative instants with floor division and rejecting sub-microsecond instants with `PrecisionLoss` and out-of-range values with `InvalidArgument`. `targets.kotlin.min_sdk`, 26 by default, is checked at generation, so a module with these types fails with `KOTLIN_SDK_FLOOR` below API 26. The Kotlin check runs under the America/Sao_Paulo time zone. Dart maps them to the exact wrappers `PolyGlueDate`, `PolyGlueTimestamp` and `PolyGlueDuration`, which hold a validated day count and `BigInt` microseconds and nanoseconds, reject a date outside the calendar range in both directions and convert to and from `DateTime` and `Duration` only when the value fits without rounding. Swift, Objective-C, Java, JS/TS, Python and C# generate them as well. Every target also generates lists of dates, timestamps, durations, uuid values, sets and maps. A date, timestamp or duration is never a set element or map key. Record fields of the three types take literal defaults on every target except C, whose records have no defaults, and a public constant or a list default of these types is rejected.

Status: `uuid` is generated on every target except C# as 16 bytes in network order: `polyglue_uuid` in C, `polyglue::Uuid` with canonical `parse` and `string` in C++, `java.util.UUID` in Kotlin, `Foundation.UUID` in Swift, `NSUUID` in Objective-C, the `PolyGlueUuid` wrapper in Dart, `uuid.UUID` in Python and the canonical lowercase string in JS/TS. The managed bridges carry it as two words, bytes 0 to 7 and then 8 to 15, each most significant byte first. Each host parses only the canonical text form, so another spelling fails before it crosses, and `uuid` works as a set element and map key everywhere, ordered by its bytes in C and C++.

Tests cover epoch zero, negative and sub-second values, values beyond the JS safe-integer range, signed extremes, invalid ranges, leap years including 1900 and 2000, month and day validation, timezone-stable dates, UTC normalization, naive input rejection, DST ambiguous and nonexistent times, precision loss, invalid Date and NaN, uuid byte order and duration overflow, in records, optionals, collections, results, callbacks, async calls and streams. Canonical values are compared directly, and one fixture runs under a non-UTC host timezone. Dates are not map keys.

### 5.13 External types

Users add reusable types without changing or rebuilding the generator. IDL declarations already define project types. External types additionally expose existing host classes through an explicit canonical representation and handwritten adapters, as ordinary module symbols. They map onto the existing IR through one declarative descriptor schema and one checked two-direction conversion contract, with no plugin system, Python plugin or copied templates. An identity mapping needs no adapter body.

**Representation.** The canonical representation is an existing PolyGlue type: a scalar, record, enum, variant, collection, DataRef or typed interface. An opaque resource maps to an owning interface or supported handle, never a raw pointer in an int64. Borrowed representations obey the scoped borrow rules. Generic external types reuse concrete instantiation, with no open generics at the ABI. External-to-external cycles without legal indirection are rejected. Equality, hashing, ordering, range and validation come from the type's documented contract, and equality, hash and key use are enabled only when every selected target preserves them. There is no JSON fallback, reflection, stringification or hidden copy.

```text
modules/geo/
├── module.yaml
├── idl/
│   └── geo.idl
├── types/
│   └── geo-point.yaml
└── adapters/
```

```yaml
module:
  name: geo
external_types:
  - types/geo-point.yaml
targets:
  cpp:
    namespace: app::geo
  kotlin:
    package: com.app.geo
```

```text
record GeoPointValue {
    latitude: float64;
    longitude: float64;
}

interface LocationService {
    current(): GeoPoint;
    async history(): list<GeoPoint>;
    async update(point: GeoPoint): Result<GeoPoint, string>;
}
```

```yaml
schema_version: 1
name: GeoPoint
version: "1.0.0"
representation: geo.GeoPointValue
semantics: value
ownership: value
targets:
  cpp:
    type: "app::maps::GeoPoint"
    includes: ["app/maps/geo-point.hpp"]
    adapter:
      type: "app::maps::GeoPointAdapter"
      includes: ["geo-point-adapter.hpp"]
      to_representation: toRepresentation
      from_representation: fromRepresentation
  kotlin:
    type: com.app.maps.GeoPoint
    imports: [com.app.maps.GeoPoint, com.app.maps.GeoPointAdapter]
    adapter:
      type: com.app.maps.GeoPointAdapter
      to_representation: toRepresentation
      from_representation: fromRepresentation
```

The descriptor is data declaring types, imports and adapter functions, and it must cover every selected public target. Adapter sources and host classes are user-owned, never overwritten and compiled by the consumer's build. C ABI and bridge representations derive from GeoPointValue. A target without a mapping needs one, or an explicit opt-in to expose the canonical representation as its public type.

**Adapter contract.** Both directions are required, and identity adapters are declared explicitly. Generated code calls adapters through the target's type system, never string reflection. A failure becomes the standard contextual conversion error, never a default value or a business error.

```kotlin
object GeoPointAdapter {
    fun toRepresentation(value: GeoPoint): GeoPointValue {
        validate(value.latitude, value.longitude)

        return GeoPointValue(value.latitude, value.longitude)
    }

    fun fromRepresentation(value: GeoPointValue): GeoPoint {
        validate(value.latitude, value.longitude)

        return GeoPoint(value.latitude, value.longitude)
    }

    private fun validate(latitude: Double, longitude: Double) {
        require(latitude.isFinite() && latitude in -90.0..90.0)
        require(longitude.isFinite() && longitude in -180.0..180.0)
    }
}
```

Adapters are synchronous conversions on their declared executor, not business operations. They perform no irreversible mutation, async work, blocking I/O or implicit cross-thread access. An adapter that creates resources declares ownership and executor, commits temporary owners only on success and unwinds in reverse order on failure. A conversion needing another executor uses the normal async phases (section 13) and never blocks a foreign event loop. DataRef conversions retain the owner without copies, and view conversions obey scoped lifetime. A failure never leaks a partial collection or handle. Adapter forms are native to each target: C function pairs with explicit cleanup, C++ typed static functions, JVM static or object functions, Objective-C class methods, Swift static functions, Python callables, Dart functions per FFI or web adapter, C# static methods and JS ESM exports with runtime validation.

**Discovery and diagnostics.**

- `external_types` in module.yaml lists descriptors. Their symbols resolve before output planning, and dependent modules import them normally, as in `import geo.GeoPoint;`.
- The versioned descriptor schema ships with the generator. Validation covers names, type references, duplicates, target coverage, representation, cycles, ownership, annotations and generic instantiations. Adapter signature mismatches surface as consumer compile failures in conformance tests.
- The generated manifest records the logical identity, version, representation and ABI fingerprints, per-target metadata and descriptor hashes. Changing the representation or semantics is a contract change.
- Adapter imports resolve in the defining module, not from the importer's naming defaults. Descriptors from another module arrive through module dependencies (section 6).
- Descriptors are data. Generation never imports Python from them, accepts unsafe YAML tags, installs dependencies or runs commands.
- A missing mapping reports module, type, target, referencing IDL location and descriptor path before any write.

Generation works from an installed wheel with only user-owned descriptors and adapters. The external types guide documents the schema, adapter signatures and failure cases with scalar-backed, value and resource-owning examples. A new ABI primitive or language backend is a separate compiler feature.

Status: module YAML `external_types` lists descriptors inside the module directory, read with the same safe YAML loader as the configuration. Descriptor schema 1 requires `schema_version`, `name` in PascalCase, `version` as MAJOR.MINOR.PATCH, `representation`, `semantics` (`value` or `resource`), `ownership` (`value` for a value type and `owned` for a resource) and `targets`. The representation of a value type is a scalar or a record, enum, flags or variant without type parameters of the same module, written as `module.Name`, and a resource is an interface of the same module. Each target gives `type`, `includes` on C, C++ and Objective-C or `imports` elsewhere, and an `adapter` with `type`, its own includes or imports, `to_representation` and `from_representation`, or `expose_representation: true` alone. Every declared and generated target needs a mapping, a name appears once among the descriptors and declarations of its module, and the generated manifest records each type's version, representation, semantics, ownership, descriptor path and SHA-256, which also enter the input fingerprint. An external type is a public symbol of its module: the IDL names it like a declaration, other modules import it, also with an alias, or name it qualified, and every use is checked as its representation. A target whose mapping exposes the representation generates the representation in its place. C++ uses the host type of its mapping as a direct argument or result of synchronous and async operations, and inside records, variants, optionals, lists, results and map values, as a type argument of a generic record, in the arguments and results of callbacks and as the elements of streams. A representation may own storage, such as text or a record with a list: the conversion keeps what the adapter returned in the storage of the call, because the C value borrows it, and releases it when the call ends. Optionals, lists, results and maps of an external type have C names of their own, such as `geo_optional_external_geo_geo_point`, so every target uses one C ABI for them. A list converts one element at a time, so a list of an external type over a number or text never packs its elements as a list of plain numbers or text does. A generic record of an external type that an adapter converts on any target is an instance of its own, named after the external type, such as `SpanGeoPoint` beside `SpanGeoPointValue`. Where C++ uses the representation, or where two external types share one C++ type, both instances would be one template instance, which fails with `NATIVE_NAME_COLLISION`. A resource crosses as a reference to its interface: the adapter makes an object of that interface for a host value, which the call lends, and makes a host value from a reference it receives, which the host value keeps, so a call on the host value of any language reaches the object of the language that made it. Every C++ signature, proxy, bridge and record conversion converts through the adapter's typed static functions, including the C++ code that other targets compile. A record converts through the same adapters when another module uses it, at any depth, and a value that the adapter rejects there fails the call in the same way. A record or variant that holds an external type an adapter converts on any target derives no equality, because the host type keeps its own. An adapter that throws fails the call with `ConversionFailed`, and an exhausted allocation with `ResourceExhausted`. The generated header includes the host type headers before its declarations and the adapter headers after the representations. `examples/native-external-types` runs a C consumer of a C++ provider through such an adapter, in arguments, results, an async result, a record, a variant, a list and an optional, in the C workflow, which uses a resource as its interface. Every other target uses the host type of its own mapping in the same positions. The Kotlin and Java codecs call the adapter's functions, an `object` or static methods, through `polyglue.support.ExternalConversion`, which turns an exception the adapter throws into `PolyGlueRuntimeError` with `ConversionFailed` and the adapter's message, in a Kotlin or Java caller and in a Kotlin or Java implementation that native code calls. A module that declares both gives the Java models to Kotlin, so a record field holds the Java mapping's host type. The JVM job of the Kotlin workflow runs `examples/native-external-types/jvm` on Linux and Windows: Kotlin and Java call the C++ provider with the app's GeoPoint, implement a tracker the C++ provider calls, and see each adapter's failure. Swift uses the host type of its mapping in the same positions, including a representation that owns storage. Its adapter is a type with two static functions that take one unlabeled argument and throw, and it compiles into the generated Swift module, because it names the generated representation, so the descriptor's `imports` name the modules of the host type and the generated file imports them. Each conversion goes through a generated helper and `PolyGlueSupport.ExternalConversion`, which turns an error the adapter throws into `PolyGlueRuntimeError` with `.conversionFailed`, and every record, variant and container that holds such a type converts with a throwing function. The Swift workflow builds `examples/native-external-types/swift` with SwiftPM and runs it, in the same positions and failures as the JVM check. A bundle whose module has Swift adapters has no `Package.swift`, because the adapters compile inside the generated module against app modules the package cannot name, so the app declares that target in its own package, as `examples/native-external-types/swift/Package.swift` does. Objective-C uses the host class of its mapping in the same positions, including a representation that owns storage. Its adapter is a class with two class methods, `+ (nullable Representation *)toRepresentation:(Host *)value error:(NSError **)error` and the reverse, named by the descriptor, whose headers the generated conversions import, so the app compiles the adapter and the generated sources together. A number, a boolean, an enum or a flags representation crosses the adapter as an `NSNumber`. An adapter that returns nil fails the call with `PolyGlueStatusConversionFailed`, and the generated code checks that each object in a container is of the host class. The Objective-C workflow runs `examples/native-external-types/objc`, in the same positions and failures as the JVM check. Dart uses the host type of its mapping in the same positions, and as a direct argument or result also when its representation owns storage. Its adapter is a class with two static functions, and every library its descriptor imports is a library of the app package that `targets.dart.implementations` names, because the generated package depends on that package by path, and another package fails with `IMPLEMENTATION_LIBRARY`. A declaration imports only the host type, and a library that converts values also imports the adapter, the representation and `convertExternal` from the support package, which turns an error the adapter throws into `PolyGlueError` with `conversionFailed`. A Dart implementation reports that status to native code like a status up to `providerFailed`. Dart Web converts the value the generated JavaScript module carries through the same Dart adapter, so the `wasm` mapping of its module exposes the representation, and a `wasm` adapter there fails with `NATIVE_UNSUPPORTED`. The WASM workflow runs the Dart checks compiled to JavaScript in Chromium. The Dart workflow runs `examples/native-external-types/dart` on Linux, macOS and Windows, in the same positions and failures as the JVM check. JS/TS uses the host type of its mapping in the same positions, including a representation that owns storage. The mapping names the host type and an adapter with two static functions as exports of one ES module each, which the app keeps next to the generated module or in a package, and any other form fails with `WASM_EXTERNAL_IMPORT`. The generated JavaScript imports the adapter and the TypeScript declarations import the host type. `convertExternal` turns an error the adapter throws into `PolyGlueError` with `conversionFailed`, and a JavaScript implementation reports that status to native code. A record or variant that holds an adapted type has no `equals()` or `hashCode()`. The WASM workflow runs `examples/native-external-types/wasm` in Node and Chromium and type-checks it with strict TypeScript, in the same positions and failures as the JVM check. Python uses the host type of its mapping in the same positions, also when its representation owns storage. The mapping names the host type and an adapter with two static methods as members of one importable module each, and any other form fails with `PYTHON_EXTERNAL_IMPORT`. The module of the host type must not import the generated package. The adapter's module may, because the generated package imports it with the first conversion. An exception the adapter raises becomes `PolyGlueError` with `CONVERSION_FAILED`. The Python bindings workflow runs `examples/native-external-types/python` on Linux and Windows with every supported CPython version. C# uses the host type of its mapping, a class or a struct, in the same positions, also when its representation owns storage. The mapping gives the type and an adapter with two static methods as full dotted names without imports, and any other form fails with `CSHARP_EXTERNAL_TYPE`. An exception the adapter throws becomes `PolyGlueException` with `ConversionFailed`, and a C# implementation reports that status to native code. The CSharp workflow runs `examples/native-external-types/csharp` on Linux and Windows. `examples/native-external-values` runs a C++ caller and a C++ provider over three external types in every C++ position, with an adapter that rejects a value on each side, under AddressSanitizer, UndefinedBehaviorSanitizer and ThreadSanitizer. Five uses of an adapter fail with `NATIVE_UNSUPPORTED` before any write, by design: a constant, because it holds its value before any caller exists that a failed adapter could report to, the key of a set or map, because PolyGlue cannot see how the host type compares, the element of an `array`, which packs plain numbers in one block while a list converts each element, the target of a weak reference, because the reference owns no object an adapter could convert, and any use on C, which has no adapter and uses the representation. A representation is never a collection or a DataRef, which a record representation holds as a field instead. The example converts a record representation, a `float64` one and a resource, in operations, records, a variant, optionals, lists, a generic record, callbacks and streams, on every target with an adapter. The host type of a scalar is held, compared and required as an object. Its marker board places, lists, finds, pins and orders markers that C++ and the other language made, passes them through a callback and a stream, and taps each one through the language that made it. `docs/external-types.md` documents the descriptor, the adapters and the failures in every language, for a value and for a resource.

### 5.14 How values cross languages

Every arrow is a typed conversion, not serialization, and the flow is the same when caller and provider swap roles.

```mermaid
flowchart TD
    A["Caller value: scalar, string, record, enum, flags, variant, collection, optional, date or external"] --> B["Caller adapter encodes the canonical form"]
    B --> C{"Valid canonical value?"}
    C -->|No| X["Release partial values and return conversion error"]
    C -->|Yes| D["Provider adapter builds its native value"]
    D --> E["Provider computes a result"]
    E --> F["Provider adapter validates and encodes the result"]
    F --> G{"Valid canonical result?"}
    G -->|No| X
    G -->|Yes| H["Caller adapter builds its native result"]
```

- A record is a value, not a remote object, and `Page<User>` uses the same field rules as User.
- An enum crosses as its declared integer, such as 1 for UserStatus.Active, never an ordinal or name. Flags cross as a mask of declared bits, with zero meaning none.
- A variant crosses as its tag plus the active payload if declared. The tag names the case, not the payload type, so repeated payload types and several payload-free cases stay distinct. C++ uses named case wrappers or index-based storage, never `std::get<T>` for repeated types or one monostate for all empty cases, and other targets use named cases or tagged factories. Equality checks the tag first, and unknown tags and mismatched payloads are rejected. A payload-free case is not an uninitialized aggregate, an error or null. Optional and Result reuse this plan.
- Optionals cross as a presence tag, never as an omission.
- External types pass through `to_representation` on one side and `from_representation` on the other.

A business error is an expected provider result. A runtime error means the invocation failed.

```mermaid
flowchart TD
    A["Caller invokes provider"] --> B{"Invocation valid?"}
    B -->|No| E["Runtime error status"]
    B -->|Yes| C["Provider executes"]
    C --> D{"Outcome"}
    D -->|Success| F["Success tag and value if any"]
    D -->|Expected failure| G["Error tag and typed error"]
    D -->|Invocation failure| E
    F --> H["Caller receives typed Result"]
    G --> H
    E --> I["Caller receives runtime failure, never absence or business error"]
```

### 5.15 Per-type acceptance

Every built-in and external fixture type crosses every feasible ordered language pair through argument, result, record, collection and async paths where legal and distinct, using the shared conformance inventory (section 17). Representative nested fixtures replace equivalent permutations. A backend never marks a type supported because it generates a declaration.

## 6. Modules and configuration

### 6.1 Modules

A module is the unit of logical generation. It is a directory that holds one `module.yaml` and the IDL files that manifest selects. Each IDL file belongs to the module whose manifest selects it, so IDL files carry no module declaration. Imports stay explicit and name other modules by their YAML module name, for example `import domain.User;`.

```text
my-project/
├── polyglue.yaml
└── modules/
    ├── domain/
    │   ├── module.yaml
    │   └── idl/
    │       ├── user.idl
    │       └── product.idl
    ├── repository/
    │   ├── module.yaml
    │   └── idl/
    │       └── user-repository.idl
    └── network/
        ├── module.yaml
        └── idl/
            └── http-client.idl
```

A module may contain only `module.yaml` and its IDL sources. Handwritten consumer and provider implementations, compiler flags, SDKs and dependency settings stay in the application's own project. The application includes generated sources and the version-matched support through the integration files described in section 9.

### 6.2 Module identity and versions

- `module.name` uses dot-separated ASCII identifier segments (`[A-Za-z_][A-Za-z_0-9]*`). It is case-sensitive and must not be a reserved IDL keyword. Invalid or reserved names fail. They are never normalized.
- When `module.name` is omitted, the name is the manifest directory name with `-` replaced by `_`. If that derived name is invalid, the generator reports it and requires an explicit name.
- A declaration's identity is its fully qualified logical module and symbol name. It is independent of the physical directory, generated names, output paths and version. `User` and `user` are distinct logical declarations and may collide in a target, which is reported.
- IDL imports resolve against the declared module graph, not against file paths. Dependency aliases in YAML never rename logical identities. Target casing and escaping happen only after logical resolution.
- A logical module name is unique across the selected dependency closure. Two manifests that declare the same name fail.
- `module.version` is optional and uses `MAJOR.MINOR.PATCH`. Absence means unversioned. It is never filled with `0.0.0` or the generator version. Version equality alone never proves compatibility.
- The generator version, the logical module version and the runtime ABI profile are separate identities. None of them sets a consumer's own release version or build number.
- Semantic identity, contract fingerprint and target ABI fingerprint are distinct values (section 11). The generator checks the current manifest schema and fingerprints directly. There is no reader for older schemas and no compatibility translation.

### 6.3 Module YAML schema

There is one configuration schema. Every key is optional and has a documented default or a deterministic derivation rule. Only real application choices need configuration.

The complete annotated example below shows every key with its default or an illustrative value.

```yaml
# modules/repository/module.yaml
module:
  name: repository              # Default: directory name with "-" replaced by "_".
  version: "1.0.0"              # Default: unversioned.
  binary: shop_app              # Default: module name in snake_case plus _native. Only in the module YAML that is generated (section 6.9).

sources:                        # Default: [idl/**/*.idl], relative to this file.
  - idl/**/*.idl
excludes: []                    # Default: none.

dependencies:                   # Default: none.
  domain:                       # Local alias. It never renames the logical module.
    path: ../domain/module.yaml # Required for each dependency, relative to this file.
    version: "1.0.0"            # Optional exact constraint on the dependency's module.version.

compiler:
  limits:                       # Defaults in section 10.7.
    max_syntax_depth: 256

naming:                         # Module-wide naming, applied to every target (section 7).
  acronyms: [HTTP, URL, UUID, ID]
  methods: camelCase            # Shorthand for {case: camelCase}.

formatting:                     # Module-wide output text settings (section 7.6).
  line_endings: lf
  final_newline: true

file_header:                    # Module-wide generated file header (section 7.6).
  generated_warning: true
  copyright: "Copyright (c) 2026 Example"
  license: MIT
  include_generator_version: false
  include_source_path: false

targets:                        # Declared targets and their settings (section 6.8).
  c:
    prefix: app_repository      # Default: module segments in snake_case joined by "_".
    include_prefix: app/repository
    output: generated/c         # Default: generated/<target>, relative to this file.
  cpp:
    namespace: app::repository  # Default: module segments in snake_case joined by "::".
    include_prefix: app/repository
    naming:                     # Target naming overrides module-wide naming.
      files: kebab-case
    formatting:
      indent: 4
    templates:                  # Section 10.5.
      directory: templates/cpp
      overrides:
        native/bindings.hpp.jinja: templates/special/repository-header.jinja
      inherit_builtin: true
  objc:
    module: AppRepository       # Default: module name in PascalCase.
    prefix: REP                 # Default: "PolyGlue" followed by the module name in PascalCase. Empty is allowed.
    swift_names:
      enabled: true
      remove_prefix: true
      remove_suffix: true
  swift:
    module: AppRepository       # Default: module name in PascalCase.
    argument_labels:
      policy: parameter_names   # parameter_names, omit_first or omit_all.
  java:
    package: com.app.repository # Default: the module segments in snake_case, joined by `.`.
  kotlin:
    package: com.app.repository.kotlin  # Default in section 6.4.
    model_source: java          # Default: java when java is declared, otherwise kotlin.
    min_sdk: 26                 # Default: 26.
  dart:
    package: app_repository     # Default in section 6.4.
    integer_profile: portable   # Default: portable.
    web: false                  # Default: false.
  flutter:
    package: app_repository_flutter
  python:
    package: app_repository
  csharp:
    namespace: App.Repository
  javascript:
    module: "@app/repository"
  typescript:
    implementation_source: javascript  # Default: javascript when javascript is declared.
  wasm:
    include_prefix: app/repository
```

The minimal useful module manifest is often empty or a single override. An empty document means a mapping without keys.

```yaml
targets:
  cpp:
    namespace: app::repository
  kotlin:
    package: com.app.repository
```

### 6.4 Defaults and implementation status

"Accepted" means the current parser reads and validates the key. "Planned" keys fail today with an unknown-key diagnostic. Each planned key must be implemented with its full semantics before it is accepted.

| Key | Default | Status |
| --- | --- | --- |
| `module.name` | Directory name with `-` replaced by `_` | Accepted |
| `module.version` | Unversioned | Accepted |
| `module.binary` | Module name in snake_case plus `_native` | Accepted, only in the module YAML that is generated (section 6.9) |
| `sources` | `[idl/**/*.idl]` relative to the manifest, sorted by normalized path | Accepted |
| `excludes` | `[]` | Accepted |
| `dependencies.<alias>.path` | No default, required per entry | Accepted |
| `dependencies.<alias>.version` | No constraint | Accepted |
| `targets.<id>` presence | No declared targets | Accepted for `c`, `cpp`, `swift`, `objc`, `java`, `kotlin`, `dart`, `flutter`, `wasm`, `javascript`, `typescript`, `python` and `csharp`. A `flutter` block needs a `dart` block, and a `javascript` or `typescript` block needs a `wasm` block |
| `targets.<id>.output` | `generated/<target>` relative to the manifest. Plain directory names inside the module directory only. The CLI `--output` overrides it | Accepted |
| `targets.c.prefix` | The module segments in snake_case, joined by `_`. It prefixes every C ABI symbol, so it applies to every target of the module. `polyglue` and every prefix that starts with `polyglue_` are reserved for the support library | Accepted |
| `targets.c.include_prefix`, `targets.cpp.include_prefix` | Files at the output root | Accepted. Publishes `include/<prefix>/<module>.h` and `.hpp` umbrella headers, with the declaration headers in `include/<prefix>/<module>/` |
| `targets.cpp.namespace` | Module segments in snake_case joined by `::` | Accepted |
| `targets.objc.module` | Module name in PascalCase | Accepted |
| `targets.objc.prefix` | The module name in PascalCase. An empty string emits unprefixed names | Accepted |
| `targets.objc.swift_names.*` | `enabled`, `remove_prefix` and `remove_suffix` all `true` | Accepted |
| `targets.swift.module` | Module name in PascalCase | Accepted |
| `targets.swift.argument_labels.policy` | `parameter_names` | Accepted |
| `targets.java.package` | The module segments in snake_case, joined by `.` | Accepted |
| `targets.kotlin.package` | The module segments in snake_case, joined by `.`. When Java is also declared, the Java package plus `.kotlin` (section 9.5) | Accepted, including the paired default |
| `targets.kotlin.min_sdk` | `26` | Accepted. At least 21 |
| `targets.kotlin.model_source` | `java` when `java` is also declared, otherwise `kotlin` | Accepted. `java` needs a `java` target |
| `targets.dart.package` | The module segments in snake_case, joined by `_` | Accepted |
| `targets.dart.integer_profile` | `portable`, which maps `int64` and `uint64` to `BigInt` | Accepted. `native` maps `int64` to `int` for a native-only package (section 5.6) |
| `targets.dart.web` | `false` | Accepted. `true` also generates Dart Web over the JavaScript bundle |
| `targets.dart.implementations` | None | Accepted. A Dart library inside the `lib` folder of a package, relative to the module YAML |
| `targets.wasm.implementations` | None | Accepted. An ESM package name or relative path, resolved from the generated JavaScript |
| `targets.flutter.package` | Dart package name plus `_flutter` | A lowercase Dart package name that differs from the Dart package, `polyglue_flutter` and `polyglue_support` |
| `targets.python.package` | Module name in snake_case | Accepted |
| `targets.csharp.namespace` | Module name in PascalCase | Accepted |
| `targets.csharp.assembly` | The name of the consumer's C# project | Accepted. It names the .NET assembly through the generated `polyglue-integration.props`, and it differs from the app binary |
| `targets.wasm.module` | Module name in kebab-case | Accepted without a `javascript` or `typescript` block. The ESM specifier that importing modules write |
| `targets.javascript.module`, `targets.typescript.module` | Module name in kebab-case | Accepted. The npm package name |
| `targets.typescript.implementation_source` | `javascript` when `javascript` is also declared, otherwise `typescript` | Accepted |
| `naming.*`, `targets.<id>.naming.*` | Section 7.2, with the acronyms of section 7.4 | Accepted for C++, Swift, Objective-C, Java, Kotlin, Dart, JS/TS, Python and C#, with module-level naming that each target overrides one property at a time. C names follow only `@c.name` and the C ABI rules, and `naming.files` sets the file names |
| `formatting.*`, `targets.<id>.formatting.*` | Section 7.6 | Accepted: `indent`, `indent_style`, `line_endings`, `final_newline`, `line_length`, `max_blank_lines`, `brace_style`, `quotes` and `sort_imports` |
| `file_header.*`, `targets.<id>.file_header.*` | Generated warning on, other header fields off | Accepted |
| `targets.<id>.templates.*` | Built-in templates, `inherit_builtin: true` | Accepted |
| `compiler.limits.*` | Section 10.7 | Accepted |

A target-specific default is shown only for its target. Unsupported properties fail with the key path and a reason. No advertised setting may be ignored.

### 6.5 Precedence, merging and validation

From lowest to highest priority:

1. Built-in generator defaults for the selected target.
2. Module-wide settings in `module.yaml` (`naming`, `formatting`, `file_header`).
3. The target section `targets.<id>` in the same `module.yaml`.
4. Declaration annotations, only for the properties their catalog entry allows (section 8).

There are no global, workspace or library defaults layers. A project YAML only lists modules (section 6.6). A dependency always keeps its own settings. A consumer module's settings never change a dependency's generated names or paths.

- Shorthand is normalized before merging. `methods: camelCase` means `methods: {case: camelCase}`.
- Mappings merge recursively. Scalars and lists replace the inherited value. Missing values inherit. No option accepts `null`, so leaving a key out is the only way to use its default.
- Unknown keys, conflicting options and invalid types fail. Validation covers every known target block, including targets that are not being generated, so a target filter never hides malformed configuration.
- Relative paths resolve from the manifest that declares them. Source roots and output roots are distinct. A `targets.<id>.output` path is plain directory names inside the module directory, and only the CLI `--output` writes elsewhere. `validate`, and `generate` without `--output`, reject selected modules whose configured output folders are the same or nest, compared without case. Generation never writes through traversal or unintended symlinks.
- The YAML reader requires strict UTF-8 and rejects duplicate keys, non-core tags, alias cycles and unbounded alias expansion before any merge. Current fixed reader limits are 256 KiB per file, nesting depth 32 and 16384 expanded nodes. Only YAML 1.2 core spellings are typed: `true`, `false`, `null` and plain decimal integers of at most 18 digits. Other spellings such as `yes`, `on`, `0x10` and `1_000` fail, so a string that looks like one must be quoted.
- One schema and one resolution model feed `analyze-sources`, `validate`, `generate`, template lookup and integration files. Each resolved value keeps its origin (built-in, module, target or annotation) for diagnostics. Derived identities are computed once.
- The schema is machine-readable and lists, for each key, its path, scope, type, allowed values, default or derivation rule and merge rule. The documentation and the defaults view come from the same definitions as validation. Every default is versioned with the generator, never inferred from the installed environment. There are no environment variable overrides.

Status: `polyglue schema` prints the schema of every accepted key as JSON from `src/polyglue/config_schema.py`, and a test checks that `docs/configuration.md` lists the same keys with the same defaults. `polyglue config --config <file>` prints each effective setting with its origin, the YAML file, line and column that set it or `default`. Configuration diagnostics point at the line and column of the YAML key they are about. Module-wide naming, formatting and file header settings show their origin like every other key.

Some properties are never configurable. C11 and C++20 are fixed baseline contracts, not language-standard switches. Determinism, ABI validation, ownership safety, nullability correctness, required ARC and strict concurrency checks are invariants. Internal proxy, adapter, bridge and private implementation names are not configurable. A setting may select a safe policy. It may never disable required validation, reference checks, type precision or platform restrictions.

```mermaid
flowchart TD
    A["Built-in target defaults"] --> B["Module-wide YAML settings"]
    B --> C["Target section in module.yaml"]
    C --> D["Declaration annotations"]
    D --> E["Validate and resolve names and paths"]
    E --> F["Plan imports, includes and files"]
    F --> G["Render selected templates"]
    E -->|Conflict or invalid key| X["Stop before writing"]
```

### 6.6 Project YAML

A project YAML, by default `polyglue.yaml`, selects several modules for one invocation. It has no defaults of its own.

```yaml
project:
  name: application   # Optional metadata.
  version: "1.0.0"    # Optional MAJOR.MINOR.PATCH metadata.
  binary: application # Optional. Default: project name in snake_case plus _native (section 6.9).

modules:
  - modules/domain/module.yaml
  - modules/repository/module.yaml
  - modules/network/module.yaml

compiler:
  limits:             # Applies to the whole invocation.
    max_total_input_bytes: 268435456
```

`modules` must list at least one manifest, resolved relative to the project file. The generator visits each listed module and its transitive source dependencies, up to 256 manifests. `project`, `modules` and `compiler.limits` are accepted. When `--config` is omitted, the CLI reads `polyglue.yaml` in the current directory. `--module <name>` selects one module of the project, and only with it does `--output` apply to a project.

### 6.7 Dependencies between modules

A module that imports declarations from another module declares it under `dependencies`.

```yaml
dependencies:
  domain:
    path: ../domain/module.yaml
    version: "1.0.0"
```

- A dependency is always a source dependency. `path` names the dependency's `module.yaml`. The generator reads its IDL and resolves it with its own settings.
- An optional `version` is an exact `MAJOR.MINOR.PATCH` constraint checked against the dependency's `module.version`. An unversioned module never matches a requested version. The generator never searches for or downloads another version.
- The logical name comes from the dependency's manifest. The alias is local to the declaring file.
- An IDL import must name the importing module or one of its declared dependencies. Module dependency cycles fail with the cycle path. Identical references to the same manifest are deduplicated. Two manifests that claim one logical name fail.
- Imported declarations are never duplicated. Generated references use the defining module's resolved names and paths, so changing `domain`'s namespace, prefix or package changes the imports generated for `repository`.

```mermaid
flowchart TD
    A["repository IDL imports domain.User"] --> B["Find domain in declared dependencies"]
    B --> C["Load domain module.yaml and IDL"]
    C --> D["Resolve domain.User with domain settings"]
    D --> E["Plan domain public names and paths"]
    E --> F["Generate repository imports and bindings"]
    B -->|Not declared, cycle or duplicate| X["Stop with diagnostic"]
```

Required checks:

- Generate `domain` and `repository` together and separately with the same results for module-owned files.
- Import by explicit symbol, aliased symbol and grouped import. Wildcard imports fail. Ambiguous imports fail.
- Change a dependency's prefix, namespace or package and verify the regenerated consumer imports compile.
- Reject missing dependencies, cycles, duplicate logical names, version mismatches and missing target support.
- Logical identity stays stable regardless of target casing or output path.

### 6.8 Target selection

The `targets` mapping declares the module's targets and holds their settings. An empty block such as `swift: {}` declares a target with all defaults.

- Without `--target`, `validate` and `generate` process every declared target, each into its configured output directory. With no declared targets, `--target` is required.
- `--target` selects one target, declared or not. An undeclared target uses all defaults.
- `--output` overrides the output directory of the selected target. It requires `--target` when several targets are declared.
- Paired-target ownership (section 9.5) is computed from the complete declared set before the CLI filter applies. A filter selects work. It never changes the public API of a shared artifact.
- The CLI chooses only the configuration path, the target and the output directory. Every other setting lives in YAML.
- Internal bridge representations never imply a public target.

Target IDs are `c`, `cpp`, `objc`, `swift`, `java`, `kotlin`, `python`, `dart`, `flutter`, `csharp`, `javascript`, `typescript` and `wasm`. The generator implements all of them. A module that declares only `wasm` gets the JavaScript module and TypeScript declarations in its WebAssembly bundle, and `javascript` and `typescript` move them to an npm package (section 9.5).

### 6.9 The app binary

Every module of an app compiles into one app binary per platform: one native library, or on Python one extension module. Its name is declared once, in snake_case (`[a-z][a-z0-9]*(_[a-z0-9]+)*`): `project.binary` in a project YAML, or `module.binary` in the module YAML that is generated when the app has one module. A listed module or a dependency that sets `module.binary` fails with `CONFIG_VALUE`. Without a declaration, the name is the project name in snake_case plus `_native`, or the first selected module name in snake_case plus `_native`. The suffix keeps the binary apart from the generated API names that loaders find by the same name, such as a Python package.

The binary name is part of the support of every target that loads it, so bundles generated for one app always agree, and the Kotlin Gradle integration rejects bundles generated for another binary. The support opens the binary on the first call that needs it, and the app writes no loading code:

- Kotlin and Java: `PolyGlueBinary` calls `System.loadLibrary` once on the first native entry, and a failure is recorded and reported again without a retry. The JNI support defines `JNI_OnLoad` unless the CMake option `POLYGLUE_JNI_ON_LOAD` is off, and an app with its own `JNI_OnLoad` returns `polyglue_jni_on_load(vm)` from it.
- C#: every `LibraryImport` names `PolyGlueBinary.Name`, and the host opens it with `NativeLibrary.TryLoad` before it binds any entry point.
- Python: the extension module is named after the binary. Its generated `PyInit_<binary>` creates one submodule per module glue, which each glue registers while the binary loads, and `polyglue_support` imports it once.
- Dart native: `polyglue_support` opens the binary lazily per isolate through static fields of `PolyGlue`: `lib<binary>.so` on Android and Linux, `<binary>.dll` on Windows and `<binary>.framework/<binary>` on iOS and macOS, the framework Flutter's FFI plugin template gives a plugin's native code, which dyld finds in the app's Frameworks folder or through `DYLD_FRAMEWORK_PATH`. There is one rule per platform and no fallback. `PolyGlue.library` gives the app the same binary for its own exports. A failure becomes `PolyGlueError(PolyGlueStatus.missingBinary)` whose message names the file and carries the `ArgumentError` text, and it is recorded and never retried. Each module checks its contracts once through a lazy top-level bridge. `PolyGlue.load()` opens the binary eagerly, `PolyGlue.attachment` gives native code the isolate attachment, and `PolyGlue.close()` clears the services the isolate set, drains its callbacks and detaches it. Services are the static `ServiceRegistry` of each module.
- JS/TS: the binary is `<binary>.wasm` with its Emscripten loader `<binary>.mjs` in the same folder, next to the generated module by default. `await PolyGlue.load(wasm?, options?)` imports the loader, checks the bridge ABI and stores the instance under `globalThis[Symbol.for("polyglue.runtime")]`, so the support copy of every module reaches the one instance. Each module checks its own contract and those of its imports on its first call. Loading the same location again returns the same promise, another location fails with `InvalidState`, support of another version fails with `IncompatibleAbi`, a missing loader or binary fails with `MissingBinary` and can be retried, and a call before the load fails with `NotReady`: "PolyGlue is not loaded. Call await PolyGlue.load() before using module <module>". Static operations are called on the interface exports, and services go through `ServiceRegistry`.
- Dart Web: `await PolyGlue.load(wasm: Uri?)` resolves the location against the page, imports the generated JavaScript module of every Dart Web module of the project next to the binary through `dart:js_interop` and calls the JavaScript `PolyGlue.load` with the same rules, so Dart Web and JavaScript share one instance.

A missing binary fails the first call with `MISSING_BINARY` and a message that names the file.

Status: `project.binary`, `module.binary`, the named-once check and the loaders for Kotlin, Java, C#, Python, Dart, JS/TS and Dart Web are implemented. The `java`, `kotlin` desktop, `python-bindings` and `dart` workflows run a missing-binary check, `dart.yml` also rejects a same-named binary built for another ABI, `wasm.yml` covers a call before the load, a double load, a different location, two modules over one load and a missing binary in Node, Chromium and Dart Web, and the Python example compiles two modules into one extension module. `dart.yml` builds the macOS binaries as frameworks.

## 7. Naming and formatting

### 7.1 Case styles and naming categories

The case styles are PascalCase, camelCase, snake_case, SCREAMING_SNAKE_CASE, kebab-case, lowercase and UPPERCASE. UPPERCASE inserts no separators, while SCREAMING_SNAKE_CASE separates words with underscores. Dot-separated segments apply to namespaces and packages where the target allows them.

Each category resolves independently: `types`, `records`, `interfaces`, `classes`, `enums`, `flags`, `variants`, `callbacks`, `methods`, `async_methods`, `static_methods`, `fields`, `parameters`, `constants`, `enum_values`, `factories`, `namespaces`, `packages`, `modules`, `assemblies`, `files`, `directories` and public entry points. Each category accepts `case`, `prefix` and `suffix`.

- A specific category inherits case and affixes from its general category (`records` from `types`, `async_methods` and `static_methods` from `methods`) unless it overrides them.
- An explicit case, prefix or suffix overrides only that property. An async suffix does not discard method casing.
- For a static async operation, `async_methods` settings override the same `static_methods` property. Declaration annotations apply last.
- `fields` governs record field names whether a target renders fields, properties or accessors. There is no second setting for the same declaration.
- A category that a target does not support fails validation. It is never a silent no-op.
- Private fields, temporary names, proxy and adapter names, and internal generic parameter spellings are not configurable. They are allocated privately and deterministically.
- Naming defaults never force a user to rename IDL declarations.

### 7.2 Default public names

These are PolyGlue's defaults, not claims that every language enforces them. Variables, parameters, fields and members are camelCase in every language except Python, including C struct fields and hand-written C and C++ code. C types, functions and macros keep their prefixed snake_case and SCREAMING_SNAKE_CASE names.

| Target | Types, records, interfaces, enums | Methods, async methods | Fields, parameters, locals | Constants | Enum cases |
| --- | --- | --- | --- | --- | --- |
| C | snake_case | snake_case, and camelCase for function table members | camelCase | SCREAMING_SNAKE_CASE | SCREAMING_SNAKE_CASE |
| C++ | PascalCase | camelCase | camelCase | SCREAMING_SNAKE_CASE | PascalCase |
| Objective-C | PascalCase with prefix | camelCase | camelCase | PascalCase with prefix | PascalCase with enum prefix |
| Swift | PascalCase | camelCase | camelCase | camelCase | camelCase |
| Java | PascalCase | camelCase | camelCase | SCREAMING_SNAKE_CASE | SCREAMING_SNAKE_CASE |
| Kotlin | PascalCase | camelCase | camelCase | SCREAMING_SNAKE_CASE | SCREAMING_SNAKE_CASE |
| Dart, Flutter | PascalCase | camelCase | camelCase | camelCase | camelCase |
| Python | PascalCase | snake_case | snake_case | SCREAMING_SNAKE_CASE | SCREAMING_SNAKE_CASE |
| C# | PascalCase | PascalCase, Async suffix only for async declarations | Public properties PascalCase, parameters and locals camelCase | PascalCase | PascalCase |
| JavaScript, TypeScript | PascalCase | camelCase | camelCase | SCREAMING_SNAKE_CASE | PascalCase |
| WASM | Internal C ABI names. The JS/TS facade uses its own defaults | Internal | Canonical boundary layout | Facade defaults | Facade defaults |

| Target | Source files | Default public scope for a module |
| --- | --- | --- |
| C | kebab-case `.h` named after the module and its declarations, such as `shop.h` and `shop/cart.h` | Symbol prefix `<module>_` with snake_case segments, such as `shop_book` |
| C++ | kebab-case `.hpp`, `.cpp` named after the module and its declarations, such as `shop.hpp` and `shop/cart.hpp` | Module-derived snake_case namespace |
| Objective-C | PascalCase `.h`, `.mm` | PascalCase Clang module and prefix, both `<Module>` |
| Swift | One `.swift` source named after the module, such as `shop.swift` | Module-derived PascalCase Swift module |
| Java, Kotlin | PascalCase `.java`, `.kt` | Package `<module>` in snake_case |
| Python | snake_case `.py` | Module-derived snake_case package |
| Dart, Flutter | snake_case `.dart` | Pub package `<module>` in snake_case |
| C# | PascalCase `.cs` | Module-derived PascalCase namespace and assembly |
| JS, TS | kebab-case `.js`, `.ts`, `.d.ts` | Module-derived kebab-case package |
| WASM | kebab-case `.wasm` and adapter sources | Module ID |

C++ uses camelCase for methods, async methods, fields, parameters, locals and private member base names, for example `repository.findAll()` and `repository.findById(id)`. The effective C++ profile is the following. It is built in and needs no YAML.

```yaml
naming:
  types: PascalCase
  methods: camelCase
  fields: camelCase
  parameters: camelCase
  constants: SCREAMING_SNAKE_CASE
  enum_values: PascalCase
  namespaces: snake_case
  files: kebab-case
  directories: kebab-case
```

Status: Swift, Python and JS/TS emit a fixed set of files per module, named after the module, for example `shop.swift` for the module `shop`. C and C++ emit the umbrella headers `shop.h` and `shop.hpp`, which include one self-contained header per declaration in dependency order, such as `shop/cart.h` and `shop/cart.hpp`, and `shop/constants.h` and `.hpp` with every public constant. Each header includes the headers it needs and the umbrella header of another module only when it names a declaration of that module. Declarations that need each other's complete definition, such as two interfaces that name each other or an interface and the ones that extend it, share the header of one of them, and the headers of the others forward to it. The folder keeps a declaration such as `Time` from hiding a system header, so it is never an include path itself. Two declarations that give one file name, and a module named `polyglue` or `sys` without an include prefix, fail with `NATIVE_NAME`. Every other target except Swift writes the same C headers byte for byte, so the copies that several bundles bring into one app agree through their include guards. A Swift bundle keeps the C declarations in one header that only the Swift importer reads. Objective-C, Kotlin, Java, Dart and C# emit one file per declaration, such as `objc-timeline-agenda.h`, `HttpReply.kt` and `transport_http_reply.dart`. `naming.files` and `targets.<target>.naming.files` set the case, prefix and suffix of generated file names, and includes, imports and build files follow. C headers follow only `naming.files` and `targets.c.naming.files`, so every bundle names them alike. Java and Python fix their own file names and reject the target setting with `CONFIG_VALUE`. Files that tools read by a fixed name keep it, and two declarations that get one file name fail with `NATIVE_NAME`.

Rules for scopes:

- A defining module owns its names. A consumer never derives a dependency's names from its own settings.
- Never derive a reverse-DNS organization, registry owner or abbreviation from an arbitrary name. Where an ecosystem needs a real identity, the user sets it.
- C and Objective-C keep configurable global-symbol prefixes because they prevent real link-time and runtime collisions. Internal stable ABI symbols use the ABI identity plan, not naming heuristics.
- Names generated from a user's IDL never carry `polyglue`. The C prefix defaults to the module name, and C names carry no category words: a record is `shop_book`, an enum value is `SHOP_GENRE_NOVEL`, an interface table is `shop_cart_table`, an operation is `shop_cart_add`, and a composite type keeps its kind word, such as `shop_list_book` or `shop_optional_string`. Only the support library and private glue use `polyglue_` and `POLYGLUE_`, so a C prefix that is `polyglue` or starts with `polyglue_` is rejected.
- Without category words, two declarations, or a declaration and a composite type, can derive one C name or one file name. Generation then fails with `NATIVE_NAME`, naming both owners, across every module that one header includes.
- A bundle folder is an include path, so a header named after a module such as `limits` or `time` would hide the C standard header of that name. Generation fails with `NATIVE_NAME` unless the target publishes the header under `include_prefix`.
- Objective-C and Swift generate separate frameworks, and both default to the module name in PascalCase (section 9.5).
- Java and Kotlin use distinct real packages only when independent callable artifacts must coexist (section 9.5).
- There is no default interface `I` prefix, language-name prefix or static-helper suffix. Only C# adds `Async`, and only to genuinely async operations.
- Required platform symbols, reserved filenames and language syntax take precedence over cosmetic preferences.

### 7.3 Prefixes and suffixes

A category prefix replaces the target-wide prefix. It is never concatenated twice. A suffix is applied once to the resolved stem, and generated affixes are tracked structurally rather than by trimming strings. An explicitly named declaration may intentionally contain the same word. An empty affix removes an inherited one. An imported type always uses its defining module's resolved name.

```yaml
targets:
  objc:
    prefix: DOM
    naming:
      interfaces:
        suffix: Protocol
```

The Swift import flags `swift_names.enabled`, `remove_prefix` and `remove_suffix` default to `true`. They remove only the affixes introduced by Objective-C naming, never characters that happen to match the logical IDL name. With the configuration above in `domain` and `REP` with the same suffix in `repository`:

| IDL | Objective-C | Swift public name |
| --- | --- | --- |
| `domain.User` | `DOMUser` | `User` |
| `domain.UserStatus` | `DOMUserStatus` | `UserStatus` |
| `repository.UserRepository` | `REPUserRepositoryProtocol` | `UserRepository` |

C# naming with the opt-in `I` interface prefix:

```yaml
targets:
  csharp:
    naming:
      interfaces:
        prefix: I
      parameters: camelCase
      async_methods:
        suffix: Async   # Built-in default for C#. Other targets default to an empty async suffix.
```

An async-specific affix never applies to a synchronous operation. A synchronous method never carries `Async` because it calls native code, runs on a worker, uses a callback internally or returns a completed wrapper around blocking work. `Async` is not appended twice when the stem already ends with that token. A configured affix that would produce a misleading synchronous name fails.

### 7.4 Acronyms, reserved words and collisions

```yaml
naming:
  acronyms: [HTTP, URL, UUID, ID, GPU, XML, JSON, API, RGBA, IPv6]
```

- One casing resolver segments words with the acronym dictionary, choosing the longest match at a valid word boundary in stable order. Unknown words are preserved, never dropped. The acronym list replaces the inherited list.
- Expected results: `HTTPClient` to `httpClient` and `http_client`, `getUserID` to `getUserId` and `get_user_id`, `GPUTexture2D` to `gpuTexture2D` and `gpu_texture_2d`. Tests also cover `XMLParser`, `URLRequest` and `IPv6Address`.
- The resolver never infers semantic abbreviations or drops words it considers redundant.
- Reserved words use legal escaping (Swift and Kotlin backticks, C# `@identifier`) or a configured suffix. Escaping is tracked as syntax, not as part of the name.
- Collisions are checked after every conversion, including `user_id` versus `userId`, case-folded and Unicode-normalized filenames, duplicate JVM types and reserved Windows filenames.
- A genuine public collision fails with both source locations. The generator never renames a public symbol, appends numbers or picks a winner by generation order.

Status: one resolver in `src/polyglue/name_words.py` splits every generated name at underscores, case changes, digit runs and the default acronyms HTTP, URL, UUID, ID, GPU, XML, JSON, API, RGBA and IPv6, and resolving a resolved name changes nothing. `naming.acronyms` replaces that list for the public names of a module, and `targets.<target>.naming.acronyms` for one target. C names always use the default list, so the setting never changes the ABI. Swift and Kotlin escape reserved words with backticks, C, C++, Objective-C, Dart and JS/TS reject the names they cannot emit with a target diagnostic, and a collision between two declarations reports both locations. Swift reserves only its public support API, such as `ServiceRegistry`, `PolyGlueRuntimeError`, `PolyGlueStatus` and `PolyGlueTextKey`, plus the `Foundation`, `Swift` and `PolyGlueNativeABI` module names: the helpers only generated code uses live in the internal `PolyGlueSupport` namespace, and generated and support code write standard library types as `Swift.X`, so a record named `Error`, `PolyGlueValue` or `Unmanaged` compiles. Kotlin writes support and standard types by their full names, reserves only `PolyGlueRuntimeError` and, when the module has constants, its constants facade such as `ShopConstants`, and gives an interface's internal binding object the first free name, such as `StorePolyGlueBinding` when the module declares `StoreBinding`. In Dart, a type may share its name with a type of Dart or of the support package, such as `List`, `Set`, `Map`, `Future`, `Object` or `PolyGlueError`: the generated files of such a module read the Dart or support type through a prefix, and the package entry exports the type of the module in place of the support type. A module that declares no such type reads them directly. Dart reserves only `PolyGlue` and `ServiceRegistry`, which every package exports, its lowercase types, `Function` and the class of a variant case that would take one of the shared names. JS/TS reaches every JavaScript global through `globalThis` in generated JavaScript and TypeScript and imports its private support classes under private names, so it reserves only the names the module exports itself: `PolyGlue`, `ServiceRegistry`, `ServiceType`, `ImplementableServiceType`, `ServiceObservation`, `PolyGlueError`, `PolyGlueStatus`, `PolyGlueDate` and `PolyGlueTimestamp`. Objective-C prefixes every generated type, so it reserves only names that are ambiguous for Swift's importer in the same module: Swift keywords, the `Foundation`, `Swift` and `ObjectiveC` modules, `NSObject`, `ObjcStatus`, `ServiceObservation` when the module has a service slot and `ObjcDate`, `ObjcTimestamp` and `ObjcDuration` when it uses dates or times. A record named `Error`, `FieldValue` or `PolyGlueValue` compiles.

### 7.5 Filenames

Repository-owned and default generated multiword filenames and directories use hyphens wherever the language and toolchain allow. Narrow exceptions are Python importable modules and `__init__.py`, the enforced Dart `file_names` convention, symbol-named Java, Kotlin and Swift files, and exact tool filenames such as `CMakeLists.txt` and `Package.swift`. This is a filename policy. It never renames identifiers, ABI symbols, configuration keys, package names or environment variables. Consumers may override generated file naming. After any filename change, generated imports and includes must compile.

### 7.6 Formatting and file headers

```yaml
targets:
  cpp:
    formatting:
      indent: 4
      indent_style: spaces
      line_length: 0
      brace_style: allman
      line_endings: lf
      final_newline: true
    file_header:
      copyright: "Copyright (c) 2026 Example"
      license: MIT
      generated_warning: true
      include_generator_version: true
      include_source_path: true
```

| Setting | Default |
| --- | --- |
| Encoding and line endings | UTF-8 and LF |
| Final newline | `true` |
| Indentation | Four spaces for C, C++, Objective-C, Python, Swift, Kotlin, Java, C# and Dart. Two for JS, TS, JSON and YAML |
| Trailing whitespace | Removed unless syntactically significant |
| Line length | 320 where a width applies. C++ uses a column limit of 0 |
| Calls, signatures and string literals | One line, except structural syntax and language-required layout |
| Imports and includes | Deterministic, deduplicated, target-appropriate order |
| Generated warning | `true` |
| Copyright and license | Unset unless configured |
| Generator version and source path in the header | `false` |
| External formatter | Off |
| Timestamps in generated source | Never |

- IDL and YAML inputs are strict UTF-8. Output encoding is UTF-8.
- Header options live only under `file_header`. A selected source path is a normalized module-relative logical path, never an absolute machine path.
- A backend advertises only formatting options it honors. Valid overrides include indentation, line length, brace style, blank-line rules, quote style, line endings, final newline, import ordering and header text.
- Built-in templates produce readable output without external tools and follow the owner conventions in AGENTS.md.
- An explicitly enabled external formatter (clang-format, google-java-format, ktlint, swift-format, Ruff, dart format, dotnet format or Prettier) runs only on staged output. It runs from the folder of the module YAML, its staged sources are below that folder so it finds its own style files, and a command with a folder is relative to the module YAML. Its executable, version and options are fingerprint inputs. The style files it reads are unknown to the generator, so a target with a formatter always renders again. If it is unavailable or fails, generation fails. Formatters never touch user files. Default generation and `validate` need no SDK.
- Tests cover custom formatting, byte reproducibility and preservation of unchanged files.

Status: `file_header` and `targets.<target>.file_header` are implemented with `generated_warning`, `copyright`, `license`, `include_generator_version` and `include_source_path`, which writes the configured `sources` patterns. Every generated source except JSON starts with the header in its own comment syntax. `formatting` and `targets.<target>.formatting` accept `indent`, `indent_style`, `line_endings` and `final_newline` and apply them to every generated source of every target, rescaling indentation level by level from each template family's own step, while JSON and YAML keep their indentation and unset formatting leaves the output byte-identical. `targets.<target>.formatter` runs an explicit command, given as an argument list with a timeout and an allowlisted environment, on the staged sources before publication. A missing, failing or slow formatter fails generation with `FORMATTER_MISSING` or `FORMATTER_FAILED` and publishes nothing, and the executable, its reported version and its arguments are fingerprint inputs. `line_length`, `max_blank_lines`, `brace_style`, `quotes` and `sort_imports` change the layout through one token-aware pass that never changes a comment or a preprocessor line, and only `quotes` changes how a text literal is written. Each target accepts only the options its language can follow, as `docs/configuration.md` lists, and any other fails with `CONFIG_VALUE`. A line without a safe place to break stays longer than `line_length`, and a source that cannot be read fails with `FORMATTING_SOURCE`.

### 7.7 Public signature resolution

A consumer or provider must never need to know another language's spelling or the bridge's representation. Public names come from the IDL declaration and the target naming policy before any bridge name is computed. They are never parsed from a C symbol, JNI export or Objective-C selector. Defaults preserve the IDL words. A deliberate short name such as `findAll` for `findAllByCatalogIdOrderBySequence` is an explicit annotation, and the ordering behavior stays part of the contract.

| Layer | Content |
| --- | --- |
| Canonical identity | Defining module, declaration ID, canonical signature, static or instance kind, generic specialization identity |
| Public source identity | Owning module, package or namespace, enclosing type, member name, argument labels or keyword names, local parameter names, mapped types, visibility, async and error form |
| Public binary identity | Objective-C runtime names and selectors, JVM descriptors, .NET metadata, Swift symbols and exported C or C++ symbols |
| Internal linkage | Canonical ABI descriptors, operation IDs, thunks and adapter symbols. Never derived from public names |
| Presentation | File paths, documentation and import spelling. Cannot change ownership or runtime meaning |

Resolution order:

1. Resolve the canonical declaration graph, including inherited operations, concrete generic owners and dependencies.
2. Normalize naming settings, segment acronyms and derive each target's scope and symbols.
3. Apply explicit names, labels and other annotations, then map host types, callable forms, generated helpers and synthetic bridge parameters.
4. Plan public ownership, paired targets and the Apple representation before computing imports.
5. Check every collision domain across the selected dependency closure.
6. Compute linkage independently and produce the validated render model and manifests. Fail before changing any file.

The generator builds a target-independent resolved signature model, not template string replacement. It records the canonical operation ID, source span, setting origins, owner, public qualified name, member kind, ordered parameter IDs, labels, local identifiers, mapped types, async and error form, availability, visibility and linkage. Generated constructors, accessors, callback adapters, protocol requirements and helpers are in the same inventory. Providers, consumers, proxies, registry helpers, documentation, imports, manifests and tests read this one plan. Templates never recompute spelling. Parameter conversion is by canonical position, never by public name.

- A naming-only change leaves operation identity, ABI fingerprints, dispatch, parameter order and marshalling unchanged. It can change source or binary compatibility, so a separate public API fingerprint records it.
- An explicit complete public name replaces automatic case and affixes for that identifier. An explicit empty name fails. Module names, type names, parameter identifiers and external labels are separate properties.
- Identifiers, escaped identifiers, string literals, comments, metadata strings and paths are emitted in their own syntax contexts. Raw IDL or YAML strings are never interpolated as source syntax.
- Collision analysis uses each language's real rules: keywords, namespaces, package exports, inherited and generated members, overloads after type mapping and erasure, host runtime names and normalized paths. Operations shared through inheritance may share one implementation. Unrelated operations never merge.
- Diagnostics name the target, logical IDs, source locations, conflicting final signatures, configuration origins, collision domain and a legal resolution.

### 7.8 Swift names, labels and Apple exposure

Swift distinguishes type names, base names, external argument labels and internal parameter names. The native Swift facade owns its public names. Objective-C owns its selectors and runtime names. The same logical operation has the same Swift call shape whether it is exposed natively or through the importer. Defaults follow the Swift [API design guidelines](https://www.swift.org/documentation/api-design-guidelines/) deterministically and are verified by the compiler.

| Form | Meaning |
| --- | --- |
| `@swift.name("Product")` on a type | Unqualified Swift type name |
| `@swift.name("find")` on a method | Base name only. Labels resolve separately |
| `@swift.name("find(id:)")` | Base name and one external label |
| `@swift.name("find(_:)")` | One omitted label |
| `@swift.name("index(of:in:)")` | Two ordered labels. Internal names stay independent |
| `@swift.name("reset()")` | Zero-argument method |
| `@swift.name("identifier")` on a parameter | Local parameter identifier |
| `@swift.label("of")` or `@swift.label("_")` on a parameter | External label. `_` omits it |

- The callable grammar is an identifier, optionally followed by parentheses containing identifier-or-underscore tokens each ending in a colon. Whitespace, dots, qualification, operators, generics, types, defaults, arrows, `async`, `throws`, expressions and backticks are rejected. `_` is only the no-label marker.
- `init` is rejected because the IDL has no initializer declaration. Record initializers derive from fields. A method or factory is never renamed into an initializer. A callback type annotation names the type, not its invocation.
- A full signature covers only the declaration's logical parameters, excluding `self`, context, continuation, completion, `NSError` out parameters and buffer counts. Order, count, types and the async and error contract never change. All arguments stay mandatory.
- `targets.swift.argument_labels.policy` is `parameter_names` (default), `omit_first` or `omit_all`. Local identifiers resolve first, then the policy, then `@swift.label`. A full `@swift.name` is authoritative for labels, and an explicit `@swift.label` on the same slot must agree or fail with both spans. Duplicate or conflicting name annotations fail. Closures use Swift's unlabeled invocation syntax.
- Validation covers grammar, label count, reserved identifiers, static context and overload conflicts before emission. Objective-C selector collisions are checked separately.

```text
interface ProductChapterRepository {
    @swift.name("findAll(catalogId:ascending:)")
    async findAllByCatalogIdOrderBySequence(catalogId: int64, ascending: bool): list<ProductChapter>;
}

interface ProductChapterHelper {
    @swift.name("index(of:in:)")
    getIndexByChapterIdAndList(chapterId: int64, chapters: list<ProductChapter>): int32;
}
```

```swift
let chapters = try await repository.findAll(catalogId: product.catalogId, ascending: true)
let index = try helper.index(of: chapter.chapterId, in: chapters)
```

Where a local name differs from its label the generator emits forms such as `index(of chapterId: Int64, in chapters: [ProductChapter])` and `find(_ id: Int64)`. Naming never makes a cross-executor synchronous call legal (section 13).

**Exposure ownership.** Each canonical Apple declaration has one exposure owner per public Swift scope.

- When Swift is declared, native Swift owns callable contracts (interfaces, static operations, callbacks and streams). Imported Objective-C declarations may own representable shared value models.
- Objective-C emits `NS_SWIFT_NAME`, and `NS_SWIFT_ASYNC_NAME` where faithful, from the planned Swift signature. The Objective-C prefix is never part of the Swift type name. An explicit `@swift.name` wins over the `swift_names` flags.
- Setting `remove_prefix` or `remove_suffix` to `false` keeps the affix on the imported surface, and a native facade must then agree or the plan fails. `swift_names.enabled: false` disables importer metadata only, not native Swift naming.
- When a shape cannot be imported faithfully, such as an error out-parameter with a scalar result, the public Swift API is a native facade. The Objective-C type is then imported under a distinct technical name or made unavailable to Swift. The facade calls an accessible private thunk, never an unavailable symbol. `NS_REFINED_FOR_SWIFT` alone does not prove there is no conflicting public symbol. Underscored spelling does not make a declaration private.
- Objective-C selector arity includes synthetic error and completion parameters. Swift label arity counts logical parameters only. Each is computed from its own lowering plan.
- Async imports use Clang attributes only when completion, error, optional and ownership shapes agree. Otherwise the generator emits a native `async throws` wrapper with the same labels, exactly-once completion and cancellation.
- Swift-only types are not exposed through `@objc` without need. `@objcMembers` is not applied indiscriminately. Invalid `Sendable` metadata is never attached. A second native model is never introduced just to hide an imported one.

Status: `targets.objc.swift_names` is implemented. Type names in `NS_SWIFT_NAME` drop the Objective-C class prefix and the naming prefix and suffix only when the name came from the naming policy, so an explicit `@objc.name` or a logical name that already ends with the suffix stays whole. `remove_prefix: false` and `remove_suffix: false` keep the affix, and `enabled: false` removes `NS_SWIFT_NAME` and `NS_SWIFT_ASYNC_NAME` from the headers and nothing else. The Objective-C workflow type-checks Swift against both configurations with the real Clang importer.

**Modules and overloads.** Swift and Objective-C each generate their own module (section 9.5). In one module, duplicate short public type names must be explicitly renamed. A fictitious submodule qualifier is not a solution. Swift collisions are checked by scope, declaration kind, base name, ordered labels, mapped types, generic constraints, static or instance kind and compiler overload rules, including defaults on generated constructors, inherited requirements, extensions, accessors and imported categories. Local parameter names, return types or `async` and `throws` alone never disambiguate overloads. Objective-C method families (`init`, `new`, `copy`, `mutableCopy`, `alloc`), ARC ownership and availability are checked so a name cannot change ownership semantics. A distinct Swift name never repairs a conflicting selector.

### 7.9 Callable surfaces per target

All targets use names derived independently from the IDL and registered target annotations. The language profile owns syntax, not semantics. Swift labels are never translated to other languages. Presentation never changes parameter order, argument count, ownership, execution or errors.

| Target | Public shape and naming checks |
| --- | --- |
| C | Module-prefixed snake_case functions and typed receiver or static handles. Stable signature-derived overload symbols (section 4). Checks globals, typedefs, tags, macros and reserved prefixes. Typed status and out parameters |
| C++ | Namespaced PascalCase types, camelCase methods, real overloads, RAII and static methods on the declared class. Checks mapped signatures, inherited members and reserved identifiers. No raw ABI names in normal API |
| Objective-C | Prefixed types, complete selectors through `@objc.selector`, distinct instance and class methods, method families, accessors, nullability and synthetic arity. Swift annotations never change selectors |
| Swift | PascalCase types, camelCase methods, configurable labels and local names, native protocols, `async throws` where required (section 7.8) |
| Java | Positional arguments, real packages, `CompletableFuture` for async. Checks descriptors after erasure, default and static methods and accessors |
| Kotlin | Named arguments on Kotlin declarations, `suspend` for async, companion exposure. Checks erasure, suspend lowering, property accessor collisions and Java-visible synthetic methods. Shares the JVM owner |
| Python | snake_case methods with positional-or-keyword names, async provider and consumer forms. Checks `self`, `cls`, reserved names and package exports. No runtime overload guessing |
| Dart | camelCase methods, `Future` for async, mandatory positional arguments by default. No type overloads or implicit optionality. Checks library privacy and accessors |
| Flutter | Same Dart API on native and web platforms. Platform adapters never enter public signatures |
| C# | PascalCase members, camelCase parameters, `Task` and `Async` only for async operations. Checks CLR overloads, inherited members and accessors |
| JavaScript | camelCase methods, `Promise` for async, positional arguments. Checks exports, prototype and static members and dangerous property names |
| TypeScript | Same runtime exports as the paired JavaScript, with typed declarations. Type-only overloads only over a real unambiguous runtime implementation |
| WASM | Internal typed exports, imports and layout. Consumers use the JS, TS or Dart facade. No raw pointer or offset API |

Python keyword names, Kotlin named arguments and C# named arguments are source compatibility surfaces recorded in the public manifest. A target without a label feature rejects label metadata rather than ignoring it. Two targets that share one physical artifact keep one owner (section 9.5).

A provider implements the same resolved native contract and dispatches to the same canonical operation ID.

### 7.10 Public API without generator artifacts

The generator owns interoperability complexity. Ordinary application code uses domain names, native syntax and explicit lifetime or context controls only where they are real application responsibilities. It never needs an internal proxy, adapter, bridge, thunk, raw handle, extra static invocation type, language prefix or synthetic descriptor name to call, implement, inject, register or retrieve a service. When a host restriction prevents a faithful representation, generation fails. Typing, errors, async, ownership and execution guarantees are never weakened. C global function names, Objective-C runtime names, JVM binary identity and explicit executor selection are real constraints, not artifacts.

**Parameter names.** C declarations and provider table members, Swift methods, Swift record initializers and Objective-C method declarations and callback block types name their parameters after the IDL. A parameter name is local and never part of a symbol. When a public C function already uses the name for one of its own parameters or locals, such as `owner`, `status`, `result` or `operation`, the C name takes a `Value` suffix until it is unique, such as `statusValue`. An Objective-C declaration does the same for the parameters it adds, `result`, `error` and `completion`, and for the words Objective-C gives meaning, such as `self` and `id`. An Objective-C method definition may name its parameters differently, so the generated definitions keep private names. A Swift method copies each parameter to a private local before its body declares any, so a Swift parameter keeps its name. A mutable buffer is an `inout` Swift parameter, which cannot be copied, so it keeps a private local name behind its label.

**Static and instance methods share the declared type.** Static operations stay out of the instance contract (section 4.8). A factory returns the ordinary owning instance type. An all-static interface has no empty instance provider.

```text
import domain.ProductChapter;

interface ProductChapterRepository {
    static async create(catalogId: int64): ProductChapterRepository;
    async findAll(): list<ProductChapter>;
}
```

| Target | Factory and instance call |
| --- | --- |
| C | `product_chapter_repository_create(bound, catalog_id, ...)` then `product_chapter_repository_find_all(repo, ...)` |
| C++ | `auto repo = co_await ProductChapterRepository::create(catalogId);` then `co_await repo->findAll();` |
| Objective-C | `[UBProductChapterRepository create:catalogId completion:...]` |
| Swift | `let repository = try await ProductChapterRepository.create(catalogId: catalogId)` |
| Java | `ProductChapterRepository.create(catalogId).thenCompose(repository -> repository.findAll())` |
| Kotlin | `val repository = ProductChapterRepository.create(catalogId = catalogId)` |
| Python | `repository = await ProductChapterRepository.create(catalog_id=catalog_id)` |
| Dart, Flutter | `final repository = await ProductChapterRepository.create(catalogId);` |
| C# | `var repository = await ProductChapterRepository.CreateAsync(catalogId);` |
| JS, TS | `const repository = await ProductChapterRepository.create(catalogId);` |

In C#, `static async create` becomes `CreateAsync` returning `Task<ProductChapterRepository>`, and a synchronous `create` becomes `Create`. A genuinely async operation has real asynchronous admission, completion and cancellation (section 13). Immediate completion is legal. Blocking the caller and returning a completed `Task` is not an async adapter. No duplicate aliases are generated.

| Target | Native public strategy |
| --- | --- |
| C | Typed prefixed functions and bound handles. Adapter tables and dispatch IDs stay internal |
| C++ | Abstract class with static methods and virtual instance requirements, or a typed facade. RAII |
| Objective-C | Prefixed class owns class methods and conforms to the same-name instance protocol where needed |
| Swift | Instance-only native protocol. Mixed interfaces use an owning class with static and instance methods and a nested `Provider` protocol. All-static interfaces use a native namespace type |
| Java | Interface static methods plus instance requirements where legal, or a typed class |
| Kotlin | Interface or class with companion methods called on the type itself, no `Companion` qualifier |
| Python | Class with class or static methods and ordinary instance implementation |
| Dart, Flutter | Abstract interface class with static methods. `implements` providers need not supply static members |
| C# | Abstract class with static and abstract instance methods where legal, or a typed facade and provider contract. No static-abstract generic dispatch for ordinary calls |
| JS, TS | Real same-name ESM class with runtime static members. The TypeScript interface and value share the name |
| WASM | Internal exports and imports. The public facade uses the host-native API |

- A facade is used only when a native interface cannot express the surface. It wraps the existing owning capability, never a second business object, registry key or provider. It preserves weak references, base views, callbacks, identity and lifetime, and valid wrappers are reused.
- Inheritance a host cannot express uses validated typed base-view conversion that preserves provider identity. No fake abstract methods with trap bodies, unsafe casts or untyped reflection.
- A separate provider role exists only for a real separate implementation responsibility and is scoped under the domain type where legal, for example `ProductChapterRepository.Provider`.
- A static operation calls the C or C++ function the application defines for a `+cpp` or `+c` interface (section 4.8). A language that no marker names gets a call-only proxy and no provider API.

**Swift mixed interface.** A mixed interface becomes an owning class under the original name with a nested native `Provider` protocol (allowed in nongeneric types since Swift 5.10, SE-0404).

```swift
public final class ProductChapterRepository {
    public protocol Provider {
        func findAll() async throws -> [ProductChapter]
    }

    public static func create(catalogId: Int64) async throws -> ProductChapterRepository

    public func findAll() async throws -> [ProductChapter]
}
```

A handwritten provider conforms to `ProductChapterRepository.Provider`. A service set accepts the provider with `ProductChapterRepository.self`, creates its typed adapter once and uses the same descriptor as service get and factory results. Direct injection uses a generated typed `wrap(provider, in: attachment)` that validates ownership and executor and returns the ordinary public type. A factory result is an ordinary owning reference and never sets a service.

**Static calls and type tokens.** A static call goes straight to the C or C++ definition of section 4.8, with no binding, lease or lookup. Interface results it returns belong to the process runtime of section 14.3.

Typed service resolution uses real native identity: Java `Class<T>`, Kotlin `KClass` or reified `T`, Swift metatypes, C++ and C# typed generics, Python classes, Dart reified `T` limited to generated types in the selected integration, and a real same-name JS or TS runtime value. C and Objective-C may expose typed descriptor accessors. Unrelated types are never matched by spelling. Aliases of one public type resolve to one descriptor.

**Internal names.** Technical symbols live in private implementation scopes with deterministic names from canonical identity. A user symbol that matches a private proxy name never requires a user override. The internal artifact is renamed instead. Only genuine public collisions, such as erased overloads or conflicting JVM identities, produce diagnostics. Generated documentation, imports, manifests and tests show the clean native surface.

Status: C++ public declarations, generated and in the support library, name only C++ types, such as `polyglue::Status`, `std::span`, `std::string`, the RAII wrappers and the generated classes. Tickets and views stay in `polyglue::detail`, in private members and in `extern "C"` glue. A generated stream codec is a private class named from the stream identity. Each C ABI header also names its types and constants for C++: C++ sees `polyglue_status` as the scoped enum `polyglue::Status`, `polyglue_token` as `polyglue::abi::Token` and `POLYGLUE_LIST_I32` as `polyglue::abi::listI32`, with the same layout and values. The support library, the generated glue, the examples and the native tests use only these names in C++, and a C name stays only on an `extern "C"` line and in the definition of an opaque C type. `tests/test_cpp_source_names.py` checks every C++ source and template, and checks that each header names all of its types and constants. JavaScript exports each interface as a real class of the same name whose static members are its static operations, `cast` and `weaken`. Every reference a call returns is an instance of it and of each base class, a JavaScript implementation may extend the class of an interface it implements, and the TypeScript interface merges with the abstract class declaration. The module exports only its declarations and the support API. The codecs and the contract that other modules sharing the WebAssembly instance need stay private, and each declaration carries them under a symbol key.

## 8. Annotations

### 8.1 Annotation catalog

Annotations are typed metadata from one registered catalog. Each entry defines its exact spelling, argument names and types, legal declaration kinds, repetition, inheritance, conflicts, effective semantics and diagnostics. Annotations may appear on records, interfaces, enums, enum members, fields, methods, parameters, callbacks and constants where their entry allows.

- An unknown or misplaced annotation fails, even when its namespace belongs to a target that is not being generated. Known annotations for other targets are validated and then ignored for rendering.
- Argument count and types, duplicates, placement, conflicts and target availability are validated. Registered annotations are not repeatable unless their entry says otherwise.
- A semantic annotation changes real behavior, such as dispatch or lifetime, never just comments. A target annotation changes names or supported metadata, never safety rules. Availability and ownership constraints cannot be overridden by a target annotation.
- There is no raw compiler attribute passthrough, vendor namespace, host expression or code injection. `public`, `private`, `async` and `static` are modifiers, not annotations.
- A new public annotation needs a concrete interoperability need, semantic validation and tests.

Status: source analysis validates every annotation against this catalog, including its placement, arguments and repetition, for every target. Generation renders `@ownership`, `@c.name`, each target's own name annotation (`@cpp.name`, `@swift.name` with the callable grammar of section 7.8, `@objc.name`, `@kotlin.name`, `@dart.name`, and `@javascript.name` with `@typescript.name`, which must agree), `@swift.label`, `@objc.selector`, validated against the full lowered arity, and `@deprecated`. A deprecation becomes `[[deprecated]]` in C++, `@available(*, deprecated)` in Swift, `@Deprecated` in Kotlin and Dart and a JSDoc `@deprecated` tag in TypeScript, and generated C++, Kotlin and Dart code suppresses the warnings its own uses would raise. Swift cannot silence one file, so the generated Swift module reports its own uses as warnings. C and Objective-C build on the C header that every target's glue includes, so they record the deprecation as a documentation tag instead of an attribute. `///` documentation is copied as Doxygen, DocC, KDoc, dartdoc and JSDoc onto declarations, fields, enum members and operations. `@swift.main_actor` on an interface that names its Swift class creates that class on the main actor, as section 14.8 states. Everywhere else it is still rejected for Swift, and `@thread` is still rejected for every target.

### 8.2 Universal annotations

| Annotation | Placement | Meaning |
| --- | --- | --- |
| `@deprecated(message)` | Public declarations | Emits each target's deprecation marker with the message |
| `@ownership(mode)` | Callback parameters, including optional ones | `scoped`, `retained` or `one-shot` lifetime (section 13). It does not change the callback's sync or async signature |
| `@thread(executor)` | Interfaces, operations and callbacks | Execution affinity that dispatch enforces (section 13) |
| `@platform.apple(...)` | Public types and operations | Apple minimum versions (section 8.3) |

```text
@deprecated("Use UserProfile instead")
record User {
    id: int64;
    name: string;
}

interface Camera {
    @thread("main")
    async start(): void;
}
```

Record value semantics need no `readonly` annotation. There is no interface property mapping or mutability annotation.

### 8.3 Target annotations

```text
@objc.name("DOMUser")
@swift.name("User")
@csharp.name("UserModel")
record User {
    @swift.name("userID")
    @kotlin.name("userId")
    id: int64;
}

@platform.apple(ios: "17.0", macos: "14.0", visionos: "1.0")
interface SpatialRenderer {
    @thread("main")
    @swift.main_actor
    @objc.selector("initializeWithCompletion:")
    async initialize(): void;
}
```

- `@<target>.name("...")` takes one string on the public declaration kinds that target supports. The target namespaces are `c`, `cpp`, `java`, `kotlin`, `objc`, `swift`, `python`, `dart`, `csharp`, `javascript` and `typescript`. Flutter reuses Dart names. WASM identifiers are internal and derived. Swift callable names follow the grammar in section 7.8.
- `@swift.label("...")` takes one string on a logical parameter.
- `@objc.selector("...")` takes one complete selector, including the real synthetic error and completion parameters, validated against the lowering.
- `@<language>.implementation("...")` names the class that implements an interface in one language. Section 14.8 states the contract.
- `@swift.main_actor` is a zero-argument marker on a Swift-exposed interface or operation. On an interface with `@swift.implementation` it states that the named class is created on the main actor. For the calls of an interface or operation it is valid only when the effective thread policy is `main`. It cannot turn another executor into the main executor or weaken an inherited restriction.
- `@platform.apple` takes a nonempty subset of `ios`, `macos`, `tvos`, `watchos`, `visionos` and `catalyst` minimum-version strings. iPadOS shares `ios`. Unknown keys, duplicates and malformed versions fail. A missing version component counts as zero, so `18` equals `18.0`. Omitting a platform does not make it unavailable. Effective availability is never wider than the containing type, inherited requirement or signature dependencies. An explicit wider claim fails, and omitted metadata takes the intersection. Availability constrains emission and admission, not canonical identity.

Status: `@platform.apple` is implemented for Swift and Objective-C. A record takes the intersection with the records, enums and interfaces of its fields, an interface with its base, and an operation with its interface and the declarations of its arguments and result. A platform it omits takes the needed version, and a lower version fails with `PLATFORM_AVAILABILITY`. Swift emits `@available` on records, enums, protocols, classes and operations, and Objective-C emits `API_AVAILABLE` on records, interfaces and methods. A Swift or Objective-C implementation of a member narrower than its interface checks `#available` or `@available` before entering it, so a caller in another language gets `UNAVAILABLE_PLATFORM` on an older system, as the Swift and Objective-C workflows prove with a C++ caller. Every generated declaration that names a restricted type, such as an enum, a constant, a variant, a result, a callback, a service slot or a private conversion, carries the same availability, including the types of imported modules. A declaration that names iOS also names the omitted platforms that the compiler would restrict with it, visionOS in Swift and tvOS, visionOS and watchOS in Objective-C, with their first versions. An omitted Mac Catalyst follows iOS, which is the rule of both compilers.

The generated Swift, Objective-C, C and C++ build for macOS 12, iOS 15, tvOS 15, watchOS 8, visionOS 1 and Mac Catalyst 15. Swift concurrency sets this floor, because these are the first systems that ship its runtime. Only the conversion between `PolyGlueDuration` and `Swift.Duration` needs more: macOS 13, iOS 16, tvOS 16, watchOS 9 and Mac Catalyst 16. The Swift and Objective-C workflows compile every kind of declaration for each of these systems with newer APIs as errors, and `oldest-ios.yml`, started by hand, runs the checks on iOS 15.5.

### 8.4 Generated Apple attributes

The Apple backends derive these attributes from the canonical plan. They are not user annotations.

| Mechanism | Purpose |
| --- | --- |
| `@objc`, `@objcMembers`, `@nonobjc` | Objective-C exposure from Swift |
| `NS_SWIFT_NAME`, `CF_SWIFT_NAME` | Explicit names imported into Swift |
| `NS_REFINED_FOR_SWIFT`, `NS_SWIFT_UNAVAILABLE` | Refinement and import suppression |
| `NS_SWIFT_ASYNC`, `NS_SWIFT_ASYNC_NAME` | Async import customization |
| `NS_SWIFT_SENDABLE`, `@MainActor` | Concurrency metadata, only when valid |
| `@available` | OS and SDK availability, including visionOS |
| `NS_ASSUME_NONNULL_BEGIN`, `_Nullable`, `_Nonnull` | Nullability |
| `NS_ENUM`, `NS_OPTIONS` | Swift-friendly enums and flags |
| `NS_DESIGNATED_INITIALIZER`, `NS_UNAVAILABLE` | Initialization contract |
| `@discardableResult` | Intentional result discard |

An async repository method gets a compatible Objective-C completion API. In Objective-C-only output, `NS_SWIFT_ASYNC_NAME` is emitted when faithful. When Swift is declared, its native async contract owns the call and the imported name is hidden or refined (section 7.8). A failed importer mapping is never a reason to expose two Swift APIs. Name attributes are verified with the real Clang importer and Swift compiler, not by macro text. Tests cover nullability, a valid absent optional result versus a runtime failure, selector conflicts and types that cannot be represented in Objective-C.

### 8.5 Other generated attributes

| Target | Examples |
| --- | --- |
| Kotlin | `@JvmName`, `@JvmStatic`, `@JvmOverloads` where valid |
| Java | `@Nullable`, `@NonNull`, `@Deprecated` |
| C, C++ | Symbol visibility, calling convention, `[[nodiscard]]`, `[[deprecated]]`, `noexcept` when guaranteed |
| C# | `StructLayout`, `LibraryImport`, `MarshalAs` |
| Python | Typing, `property`, `staticmethod` |
| Dart | `Native`, `pragma` where appropriate, `immutable` |
| TypeScript | `readonly`, JSDoc `@deprecated` |
| WASM | Export and visibility controls |

These are emitted by backends from the canonical plan. They are not part of the IDL annotation catalog.

## 9. Output layout and imports

### 9.1 Logical and physical identity

| Concept | Example |
| --- | --- |
| IDL symbol | `domain.User` |
| C++ symbol and include | `app::domain::User`, `app/domain/user.hpp` |
| Java and Kotlin type | `com.app.domain.User` |
| Objective-C type | `DOMUser` |
| Swift module and type | `AppDomain.User` |
| Dart import | `package:app_domain/app_domain.dart` |
| Python import | `app_domain.user.User`, re-exported by `app_domain.api` |
| C# type | `App.Domain.User` |

All generated symbols are planned before any file is rendered. A reference uses the defining module's resolved physical identity, never the consumer's naming settings or a guessed path. No import is generated from a logical name after rendering.

Each reference is classified by use: public signature, implementation, type-only, runtime value or native link requirement. The target picks a legal include, import, forward declaration or re-export for each reference, including generic arguments, default values, helpers and external adapters. The plan avoids self-imports, incomplete by-value native types, runtime initialization cycles and ambiguous aliases. Mutually recursive types never justify a module dependency cycle. They use forward declarations or type-only or deferred imports only where the host permits.

### 9.2 Cross-module output

Reduced excerpts for the repository contract from section 4, using the explicit names in section 6.3. They show public contract shape only. Proxies, C ABI declarations, converters, initialization and remaining methods are generated separately.

```cpp
#include <app/domain/user.hpp>
#include <polyglue/future.hpp>
#include <cstdint>
#include <optional>
#include <vector>

namespace app::repository {
class UserRepository {
public:
    virtual ~UserRepository() = default;
    virtual polyglue::Future<std::vector<app::domain::User>> findAll() = 0;
    virtual polyglue::Future<std::optional<app::domain::User>> findById(std::int64_t id) = 0;
};
}
```

```java
package com.app.repository;

import com.app.domain.User;
import java.util.List;
import java.util.concurrent.CompletableFuture;

public interface UserRepository {
    CompletableFuture<List<User>> findAll();
}
```

```kotlin
package com.app.repository.kotlin

import com.app.domain.User

interface UserRepository {
    suspend fun findAll(): List<User>
    suspend fun findById(id: Long): User?
}
```

The Java and Kotlin excerpts are the paired JVM profile. The callable contracts live in distinct packages so the same simple name can coexist, and both share the Java-owned `User` model. In Kotlin-only output the package is `com.app.repository`.

```swift
import AppDomain

public protocol UserRepository {
    func findAll() async throws -> [User]
    func findById(id: Int64) async throws -> User?
}
```

In a mixed Apple module this native protocol owns `UserRepository`. The Objective-C bridge protocol keeps its prefixed name and is imported under a technical Swift name or hidden (section 7.8). No consumer needs that name.

```typescript
import type { User } from "@app/domain";

export interface UserRepository {
    findAll(): Promise<ReadonlyArray<User>>;
    findById(id: bigint): Promise<User | null>;
}
```

Status: C, C++ and Kotlin generate references to declarations of another module. An importing Kotlin module names the dependency's types, codecs and bindings by the dependency's own Kotlin package, carries its own native codecs for the dependency's values, and includes the dependency's C header through `targets.kotlin.include_prefix`. Both modules compile into one Gradle module, because the codecs and bindings are internal. `examples/linked-modules` checks a record, enum, flags and interface of one module crossing through another on Android.

Status: Swift generates references to declarations of another module too. The importing module writes `import` with the dependency's Swift module, `targets.swift.module`, and names its types through it, such as `AppDomain.User`. Each Swift bundle keeps its C header in `native-abi` as `<Module>NativeABI.h`, with a Clang module named `<Module>NativeABI`, and the C support headers are one shared Clang module, `polyglue`, so every module sees the same C types. The Swift support is one shared module, `PolyGlue`, that every generated module re-exports through public type aliases, so an app imports only generated modules. Generated helpers have `package` access, so generated modules compiled with the same `-package-name` reach each other's conversions while app code sees only the public API. `examples/apple/modules` checks a record, an enum and a Swift implementation of an interface of one module crossing through another to C++.

Status: Objective-C generates references to declarations of another module. A dependency sets `targets.objc.include_prefix`, and keeps its own prefix and Clang module. The importing module's public headers import the umbrella header of the dependency, such as `pantry-objc.h`, which Clang turns into a module import. The importing module's private conversions reach the dependency's through a private header named after its module, such as `pantry-bindings-private.h`.

Status: JS/TS generates references to declarations of another module. A dependency sets `targets.wasm.include_prefix` and is imported under the name of its npm package, or without one under `targets.wasm.module`, an ESM package name or a path relative to the importing bundle that defaults to the module name in kebab-case. The importing JavaScript imports only the dependency's declarations from that specifier and binds their private codecs, which each declaration carries under a symbol key the module never exports, so the public exports hold only declarations and the support API. The importing TypeScript imports its types, and the importing glue includes the dependency's published header and carries the codecs of its values. Both modules link into one WebAssembly instance, each glue exports its contract check under its own module name, and each module checks its own glue and that of every imported module on its first call after one `PolyGlue.load`.

### 9.3 Output directories and integration files

The target output directory (`targets.<id>.output`, overridden by the CLI `--output`) holds one generated bundle per module and target. Illustrative public files:

```text
generated/cpp/
├── include/app/domain/user.hpp
├── src/user.cpp
└── polyglue-manifest.json

generated/dart/
├── pubspec.yaml
└── lib/
    ├── app_domain.dart
    └── src/user.dart
```

| Target | Layout, imports and integration files |
| --- | --- |
| C | Public `.h` and sources, include guards, C names and calling convention |
| C++ | `include/` and `src/`, namespaces, includes and forward declarations, CMake snippet |
| Java, Kotlin, JNI | Package directory tree, JVM type ownership, JNI names, Gradle snippet |
| Swift | Swift sources, imports only between distinct modules, `Package.swift` where applicable |
| Objective-C | Prefixed public headers, umbrella header, `module.modulemap`, `.mm` sources |
| Python | Package tree, empty `__init__.py`, explicit public modules, `pyproject.toml` |
| Dart | `lib/src`, public library exports, `pubspec.yaml` |
| Flutter | Plugin metadata, Dart package and platform adapters |
| C# | Namespace, project references, `.csproj` |
| JS, TS | ES module exports and imports, `package.json`, `.d.ts` |
| WASM | Exports, JS loader and Emscripten CMake snippet |

- Integration files are ordinary metadata that the consumer includes in its own build. The generator never compiles, packages, signs or uploads anything.
- Generated bundles carry the version-matched support sources they need.
- The generator never overwrites consumer-owned build files.
- Paths, filenames, extensions and import strings are configured through the target settings and naming rules in sections 6 and 7.
- Tests cover separate source roots, imports between generated modules, Python import cycles, C++ forward declarations and valid package exports.

Status: each current profile writes a fixed set of files with a `polyglue-manifest.json` into the target output directory, for example `shop.h` for C in the module `shop`.

Status: a Swift bundle of a module without Swift dependencies is one Swift package. Its `Package.swift` declares a library product named after `targets.swift.module` and compiles the generated Swift, the `PolyGlue` support module and the PolyGlue runtime, which publishes the C headers as the `polyglue` Clang module, so a clean consumer depends on the folder, imports the module and links only its own C++ implementation, as `examples/greetings/swift` does in CI. A module that imports another Swift module gets no package yet, because both modules must share one `PolyGlue` support module, and a module with Swift adapters for external types gets none, because they compile inside it against the app's modules. A Kotlin bundle carries `polyglue-integration.gradle`, a Gradle snippet that adds its Kotlin sources and, once per build, the Kotlin support sources of the same generator version, and the Android and desktop JVM examples apply it. A Dart package names its entry file after the package and takes its pubspec version from `module.version`, with no version for an unversioned module, while the `polyglue_support` package takes the generator version. A JavaScript or TypeScript bundle is one npm package whose `package.json` has the package name, `module.version`, `type: module`, an export map with the module entry and its `types`, and the packages of imported modules as `peerDependencies`.

### 9.4 Module public entry points

Each module has one public entry point per target. It exposes the module's public declarations without requiring the consumer to know the IDL directory layout. Module names stay in manifests, the dependency graph, logical IDs and internal paths.

| Target | Public consumption | Mechanism |
| --- | --- | --- |
| C | `#include <app/domain/domain.h>` | Umbrella header with the typed API and prefixed symbols |
| C++ | `#include <app/domain/domain.hpp>` | Self-contained umbrella header |
| Objective-C | `@import AppDomain;` | Real Clang module and umbrella header |
| Swift | `import AppDomain` | Real Swift module with native public declarations |
| Java | `import com.app.domain.User;` | Real classes in the package. Java has no re-export |
| Kotlin | `import com.app.domain.User` | Real package declarations |
| Dart | `import 'package:app_domain/app_domain.dart';` | Library entry exporting selected `src` declarations |
| Flutter | `import 'package:app_domain_flutter/app_domain_flutter.dart';` | Plugin entry exporting the shared Dart API |
| Python | `from app_domain.api import User` | Explicit `api.py` re-exports. `__init__.py` stays empty |
| C# | `using App.Domain;` | Real namespace types |
| JS, TS | `import { User } from "@app/domain";` | ESM export map, implementation and declarations |
| WASM | Through the JS, TS or Dart entry point | One WASM instance behind generated host adapters |

- An entry point is a real language mechanism. A plain Swift `import` is not a re-export, and underscored re-export attributes are not a required strategy. A SwiftPM product name alone is not a module.
- An entry point exports only the module's public declarations. Types from a dependency are reached through the dependency's own entry point. Models are never duplicated to simulate a re-export, and there is no wildcard export based on filesystem order.
- Internal C ABI functions, bridge envelopes, native handles, vtables, support-only adapters and private fields are never exposed. In C, the typed ABI and opaque handles are the intended application API.
- A private or inaccessible signature type is an error. A re-export or alias never creates a new logical identity, interface key or registry entry.
- Tests import each entry point from a clean consumer and type-check values crossing module boundaries, async calls and errors.

Status: Dart generates references to declarations of another module. The Dart runtime is the generated `polyglue_support` package, published as `dart-support` by one owner module, and every other package depends on that same package and on its dependency packages with path dependencies computed from the configured Dart outputs. When one invocation generates every module it reaches, such as a project, the owner is the first module by name without dependencies, so the packages of independent modules share one support package and an app needs no `dependency_overrides`. A module generated on its own uses the support package of its dependencies' root, and dependencies that reach different support packages fail with `DART_SUPPORT`. Each module checks its own contract entry, `polyglue_dart_check_contract_<module>`, so the glue of several modules links into one library, and an importing module checks every module it imports on its first call. `examples/dart/linked` runs three modules, two of them independent, through one library and one support package.

### 9.5 Shared target artifact ownership

When paired targets are declared together, the plan assigns exactly one owner to every model, interface, adapter, runtime file and integration file. Ownership is computed from the complete declared target set and configuration before CLI filtering. Internal adapter and file ownership is a deterministic compiler responsibility, not a configuration surface. Incompatible ownership fails rather than producing duplicate classes or runtimes.

| Combination | Default | Explicit alternative |
| --- | --- | --- |
| Java and Kotlin | Java owns shared models and the `CompletableFuture` interface. Kotlin owns a `suspend` interface with the same simple name in its own package | Another explicit Kotlin package, or `targets.kotlin.model_source: kotlin`, which gives each target its own models for bindings that run in separate apps |
| Objective-C and Swift | Two separate frameworks with the same default module name. Each one owns all of its models and callables | `targets.objc.module` or `targets.swift.module` gives either framework another name |
| JavaScript and TypeScript | JavaScript owns the ESM implementation and package metadata. TypeScript contributes declarations | Separate packages with an explicit implementation source |
| Dart and Flutter | Dart owns models and API. Flutter owns plugin metadata and re-exports the Dart API | A separate Dart package dependency |

**JVM.** A Kotlin-only module owns its models and uses short names in its own package. In a paired module, `CompletableFuture` and `suspend` contracts cannot share one JVM binary name. Java keeps its package and the Kotlin callable package defaults to the Java package plus `.kotlin`. This scope applies to every callable in the module, so adding an async method or filtering a target never moves a type. Kotlin imports the Java-owned models directly. Equal Java and Kotlin packages fail with `JVM_PACKAGE_CONFLICT`, and generating either target checks the names of both. A language prefix is never added silently. Java methods never pretend to support Kotlin named arguments. Kotlin reads and writes the Java-owned models through the public Java codecs, each target keeps its JNI glue in its own C++ namespace, and both glues link into one app binary over the one JVM runtime in `support/jvm`. Tests cover erasure, mangling, mixed consumers and filter-independent naming.

**Apple.** Swift and Objective-C generate separate frameworks, and each one owns all of its models, interfaces and adapters. Both default to the module name in PascalCase, because an app uses one of them. Swift code imports the Swift framework and Objective-C code imports the Objective-C framework. `targets.objc.module` or `targets.swift.module` gives either one another name, for example when one app links both.

```swift
import AppDomain

let product = Product(id: 10)
```

```objc
@import AppDomain;

DOMProduct *product = [[DOMProduct alloc] initWithId:10];
```

**JS and TS.** One ESM runtime, package metadata and loader exist per shared artifact. The `.d.ts` matches real exports and descriptor values. TypeScript-only output still supplies executable JavaScript. A declaration file alone is not a provider.

Status: `targets.javascript` generates the package with the JavaScript module and the support modules it imports, and the WebAssembly bundle then keeps only native sources, so each file has one owner. With `targets.typescript` the package also holds the declarations, and TypeScript writes no bundle of its own: selecting it fails with `TARGET_UNSUPPORTED`, and a setting in its block that the shared package would ignore fails with `CONFIG_VALUE`. A module that declares only TypeScript, or sets `implementation_source: typescript`, gets a TypeScript package with the declarations and their JavaScript. Two packages of one module need different names. `examples/wasm/modules` installs two generated packages with npm, imports them by name in Node and Chromium and checks their types.

**Dart and Flutter.** One canonical Dart API serves native FFI and web adapters. Adapter selection never duplicates models.

Tests generate with a target filter, then with the full declared set, and verify that ownership and names do not drift and that no stale duplicate files remain.

## 10. Compiler and templates

### 10.1 Pipeline

The CLI and the Python API call the same compiler. It resolves the whole selected artifact closure before rendering anything. There is one canonical semantic model and one resolved target plan per physical artifact.

| Stage | Input, output and invariant |
| --- | --- |
| 1. Discover | Selected project or module YAML, strict YAML parsing, source dependencies and external descriptors produce a deterministic source inventory, dependency graph and validated configuration with origins. No SDK or build execution |
| 2. Parse | UTF-8 IDL produces a syntax tree with spans and documentation. Syntax only, no target names or layouts |
| 3. Resolve | Symbols, file-local imports, dependencies, types, constants, annotations, visibility, inheritance, overloads and concrete generics produce one canonical typed model with declaration and operation IDs. Cycles, illegal value positions and unresolved or ambiguous references fail |
| 4. Plan | Canonical model, configuration and declared targets produce artifact ownership, public signatures, type and ABI lowerings, helpers, paths, imports, exports and required support. Every consumer and provider path and every collision domain is validated |
| 5. Render | The validated plan and selected templates produce complete staged UTF-8 output. Templates render only planned files and never resolve names or types |
| 6. Verify and commit | Paths, ownership, inventory and bytes are verified, optional formatting runs on staged output, hashes are recorded and the generation is committed (section 10.4). Success metadata is written last |

```mermaid
flowchart LR
    A["module.yaml and IDL"] --> B["Discover"]
    B --> C["Parse"]
    C --> D["Resolve"]
    D --> E["Plan"]
    E --> F["Render"]
    F --> G["Verify and commit"]
    B -->|Invalid input| X["Diagnostic, no writes"]
    D -->|Semantic error| X
    E -->|Collision or unsupported mapping| X
    F -->|Template error| X
```

- `analyze-sources` runs discovery, parsing and resolution.
- `validate` runs stages 1 to 4 without rendering, formatting, SDK probes or writes.
- `generate` runs all stages.
- A failed stage never lets a later stage invent a fallback. Diagnostics point to the original IDL, YAML or template source. Only real compilation and tests prove compiler, importer, linker and runtime compatibility.
- Canonical identities and ABI plans are derived once. Target projections reference them rather than rebuilding types. Independent declarations, imports and files use stable ordering, while meaningful field, parameter, tag and table order is preserved.
- There is no parallel compiler per language, naming system, ABI planner or command.

### 10.2 Responsibilities and backends

| Owner | Responsibility |
| --- | --- |
| Configuration and discovery | Schema, precedence, path origins, source inventory and dependency closure (section 6) |
| Parser and resolver | Syntax tree, symbol table, canonical typed model, generics, constants, defaults, semantic annotations and legality (sections 4, 5 and 8) |
| Target planner | Public signatures and helpers, owners, names, capabilities, value and ABI lowering, imports, exports and file plan (sections 7, 9, 11 and 15) |
| Renderer | Template selection and rendering of validated models. Presentation only |
| Output writer | Deterministic bytes, manifests, incremental reuse, ownership and safe publication |

These are responsibilities, not mandatory classes or factories. The compiler never implements business logic or runs the target runtime.

Backends form a fixed built-in catalog keyed by target ID. They share canonical validation, naming, artifact planning and diagnostics. A backend supplies native syntax and types, host capabilities, conversion and adapter rules and templates. Host families share bridge planning (JVM, Apple, Dart and Flutter, JS, TS and WASM). A backend never mutates the canonical model or resolves another module with consumer settings. An unknown target, a missing lowering or an unsupported capability is an error, never an empty template or substitute type. The extension surfaces are built-in backends, template overrides and declarative external types (section 5).

For each emitted declaration and operation, the plan records the canonical ID, span, defining artifact, public and internal signatures, mapped type, ABI layout reference, conversions in both directions, ownership, initialization and cleanup, availability and execution restrictions. One concrete type plan is reused through records, collections, generics, callbacks and async paths. Proxies and providers use the same operation slot, parameter order, status and completion contract. Each planned file records its owner, relative path, kind, visibility, template ID and render model. Integration snippets and required support come from the same file plan.

The generator never emits an undeclared source, placeholder provider, stub, hardcoded sample value or empty successful operation. It never claims that a provider is installed or running.

### 10.3 Determinism and incremental reuse

Generated output is reproducible from the same input bytes, configuration, generator build and templates. It is independent of the working directory, timestamps, discovery order, parallelism, locale and machine paths.

The generation input fingerprint covers the generator and schema version, the content of the generator's own code and grammar, the selected artifact and declared target set, effective settings, the ordered relative source inventory with content hashes, external descriptor metadata, dependency contract and public identities, transitive template bytes, support resource identity and any enabled formatter identity and options. It excludes consumer build settings and transient command metadata. Semantic, ABI, public API and file-content fingerprints stay distinct (section 11). Dependency fingerprints are computed in dependency order and never depend on the manifest being produced. A dependency's changed names, imports or relevant content invalidates affected plans even when its ABI is unchanged.

- Before reuse, the generator rediscovers sources and re-resolves template lookup for every required template and partial, including newly added overrides. When a template dependency cannot be proven unchanged, it renders again in staging.
- Reuse requires a current successful manifest with the same input fingerprint and matching hashes for all files. Missing owned files are regenerated.
- Identical output and an identical manifest are not rewritten, so bytes and timestamps are preserved.
- A target filter generates or verifies a shared artifact only as a whole. It never marks unselected plans complete or erases their ownership.

Status: `generate` records an input fingerprint over the generator version and format, the target and declared target set, the module's effective settings, the effective settings, relative place, source inventory with content hashes and external descriptor hashes of every module in its transitive dependency closure, or of every module of the project and the selected modules for Dart and Flutter, whose modules share one support package, the Dart package of each implementations library, the support resource identity, the identity of an enabled formatter and the source and hash of every loaded template. The source hashes are those of the text that was parsed, so a file that changes during generation makes the next run render again. Before rendering, it re-resolves every template the previous manifest recorded, and it reuses the output without rendering or writing when the fingerprint matches and every owned file is intact, with no unowned entry or pending backup. A target with a formatter always renders again.

### 10.4 Output ownership and publication

Each output path has exactly one owning manifest. The generated manifest records the module, target, generator version and the SHA-256 of every owned file, the generation input fingerprint, the declared target set, the source and hash of every loaded template, the support identity, the public API digest of the target's generated names, the ABI fingerprint, each generic instance the module owns with its definition, owner, arguments, C name and specialize names with their visibility, the capabilities the generated code contains and the retired file inventory. Capabilities list the type categories and call directions present, never verified cases, which come only from test evidence. It contains only relative paths and no timestamps.

```json
{
  "format": 1,
  "generator_version": "0.0.1",
  "module": ["domain"],
  "target": "cpp",
  "declared_targets": ["c", "cpp"],
  "input_fingerprint": "<sha256>",
  "files": {
    "include/app/domain/user.hpp": "<sha256>"
  },
  "retired": {},
  "templates": {
    "native/bindings.hpp.jinja": {"source": "builtin/native/bindings.hpp.jinja", "sha256": "<sha256>"}
  },
  "support": {"files": 120, "sha256": "<sha256>"},
  "public_api": "<sha256>",
  "abi": "<sha256>",
  "generic_owners": {
    "domain.Page<domain.User>": {"definition": "domain.Page", "owner": "domain", "arguments": ["domain.User"], "c_name": "domain_page_user", "specializations": {"UserPage": "public"}}
  },
  "capabilities": {"calls": ["sync"], "types": ["records"]}
}
```

- Existing output without a PolyGlue manifest is unowned and is never overwritten, even when byte-identical.
- A manually modified owned file fails generation unless `generate --overwrite-owned` explicitly authorizes replacement.
- A bundle cannot be nested inside another generated bundle. Paths are checked for traversal, symlink components, case-folded duplicates and reserved names.
- The writer takes a nonblocking interprocess lock per output root. A busy lock fails rather than waiting or stealing it. It never guesses a stale process ID or deletes another process's lock. Overlapping roots are locked in deterministic order.
- Complete output and its manifest are staged in the destination filesystem, verified and published by atomic rename. The previous bundle is kept as a recoverable backup until the new one is in place. An interrupted publication leaves no successful current manifest, and the next run recovers or reconciles only known owned files.
- Inputs are snapshotted or revalidated before publication.
- Transaction metadata stays outside generated source discovery. There is no daemon, distributed lock or database.
- A file that is no longer emitted becomes retired. It stays owned but leaves the active source, import and integration plans. It is deleted only on an explicit cleanup request, after its hash is verified and no live plan owns it. Modified retired files are preserved. If a consumer build glob would still find a retired file, generation fails with a clean-up instruction.
- Protection does not extend to an adversary with the same local write permissions.

Tests cover killed writers, overlapping roots, sources changing during generation, stale manifests, edited owned files and path escapes.

Status: lock, staging, backup recovery, unowned-output protection and `--overwrite-owned` are implemented. `validate` plans the complete output inventory without rendering or writing and reports case-folded duplicates and reserved names. A file the new plan no longer emits stays owned under `retired`, including an edited one, which never needs `--overwrite-owned` while it is retired. A plan that emits an edited retired file again needs it like any other edited file, and `generate --cleanup-retired` deletes a retired file only when its content still matches the recorded hash. The Kotlin, Java and C# builds compile whole source folders, so a retired source in one of them fails with `OUTPUT_RETIRED`, which names the file, before anything is written. An edited one fails also with `--cleanup-retired`, because cleanup never deletes it. The other targets list their files or load them by name.

### 10.5 Template overrides

Template overrides are a first-class feature. Every template-generated file has a stable, documented template ID independent of target filenames, prefixes and output directories. This covers models, enums, variants, interfaces, callbacks, proxies, provider adapters, ABI glue, marshallers, module exports and integration metadata. The handwritten support files ship with the generator and are never replaced through templates.

The built-in catalog is packaged in the wheel. A template ID is the template's path inside the packaged `templates` folder, such as `native/bindings.hpp.jinja`, `swift/bindings.swift.jinja` or the partial `native/enums.h.jinja`. Templates shared by several targets, such as the C ABI header and the C++ glue, live under `native/`. The catalog in [docs/templates.md](docs/templates.md) lists each ID with its targets, output kind and render variables. Reusable macros and partials are allowed when they simplify rendering. Redundant placeholder templates are not created.

```text
templates/
├── native/
│   ├── bindings.h.jinja
│   ├── bindings.hpp.jinja
│   ├── declarations.h.jinja
│   └── enums.h.jinja
├── swift/
│   └── bindings.swift.jinja
└── kotlin/
    └── record.kt.jinja
```

Overrides are configured per target in `module.yaml`:

```yaml
targets:
  cpp:
    templates:
      directory: templates/cpp         # Default: none.
      overrides:                       # Default: none. Template ID to file.
        native/bindings.hpp.jinja: templates/special/header.jinja
      inherit_builtin: true            # Default: true.
```

- Lookup per template ID is an explicit `overrides` mapping, then a matching file in `directory`, then the built-in catalog when `inherit_builtin` is true. Only matching IDs are overridden, so a directory never needs a full copy of the built-in tree.
- Included, imported and extended partials resolve with the same order. A template may name a built-in template through the `builtin/` namespace, such as `builtin/native/bindings.hpp.jinja`, only when `inherit_builtin` is true. Otherwise the reference fails with its source.
- `inherit_builtin: false` disables every built-in lookup for that target, including partials.
- A missing required template, a missing mapped file, an unknown ID or conflicting overrides fail before any output is written. A selected template that fails to parse or render is an error, and no other template is tried.
- The effective template source and content hash, including transitive dependencies, are recorded in the manifest. Changes invalidate reuse.
- Paths resolve relative to the declaring `module.yaml` and must stay inside its directory, without `..` components or symlinks that leave it. A template file found in `directory` must resolve inside that directory. Templates are explicit trusted developer input and are never loaded from IDL.

```mermaid
flowchart TD
    A["Required template ID"] --> B{"Explicit override mapping?"}
    B -->|Yes| F["Select declared file"]
    B -->|No| C{"Matching file in directory?"}
    C -->|Yes| F
    C -->|No| D{"inherit_builtin true?"}
    D -->|Yes| E["Select built-in template"]
    D -->|No| X["Missing template error"]
    E --> H["Render validated model"]
    F --> H
    H --> I["Verify output and commit manifest"]
    H -->|Invalid| X
```

Tests cover single-file and nested partial overrides, disabled inheritance, missing, duplicate and unknown IDs, syntax and undefined-variable errors, schema mismatch, traversal, recursive inclusion, deterministic rerendering and fingerprint invalidation. Output from customized templates must compile and run in each target, and the installed wheel must ship the same catalog as a source checkout.

Status: `targets.<target>.templates` is implemented with `directory`, `overrides`, `inherit_builtin` and the `builtin/` namespace, settings are validated before any output is written, and the manifest records the source and SHA-256 hash of every template the generation loaded, custom or built-in and including partials. A customized template compiles and runs in every target workflow: C, C++, Swift and Objective-C on their hosts, Kotlin on the Android emulator, Dart on Linux, macOS and Windows, and JS/TS in Node with a strict `tsc` check. Every template family has a render-model version, and a custom template must start with `{# polyglue render-model N #}` for its family or generation fails with `TEMPLATE_CONTRACT`. The recorded hashes are part of the input fingerprint that decides reuse (section 10.3). Includes, imports and extends of a partial resolve through the same lookup, an override can include, import or extend a built-in partial through `builtin/`, and a cycle among templates fails with `TEMPLATE_RECURSION` naming its full chain before anything renders.

### 10.6 Render context and safety

Each public template has a versioned render-model contract with examples. Backend code supplies names, includes, imports, type declarations, annotations, ownership and ABI metadata. Jinja2 is presentation, not a second semantic compiler.

- Rendering uses `StrictUndefined`, deterministic output, documented filters and macros, and no environment or timestamp access.
- One Jinja2 environment uses a restricted filesystem loader with explicit roots, normalized relative IDs and no traversal or symlink escape.
- Recursive inclusion fails with its chain.
- Render models expose no environment, tool execution or filesystem API.
- A template cannot declare a new output path, change the file plan, bypass capability or ABI validation, invent imports or type identities, or replace the runtime.
- Custom templates are trusted input, not a sandbox. A template that emits invalid or ABI-visible code must pass the downstream compiler and conformance gates. Rendering alone never certifies an override.

Status: rendering uses `StrictUndefined` and one environment with a loader restricted to the built-in catalog and the configured template paths. `docs/templates.md` documents every template ID with its targets, output and render variables, and the render-model version of each family, which a custom template must declare.

### 10.7 Input limits and trust

Malformed or hostile input must fail without uncontrolled recursion, memory use or filesystem access. `compiler.limits` is separate from runtime resource limits.

| Key | Default | Scope |
| --- | --- | --- |
| `compiler.limits.max_text_input_bytes` | 16777216 | Each decoded text input |
| `compiler.limits.max_total_input_bytes` | 268435456 | One invocation |
| `compiler.limits.max_syntax_depth` | 256 | Parser nesting |
| `compiler.limits.max_declarations` | 100000 | Resolved graph |
| `compiler.limits.max_specializations` | 10000 | Concrete generic graph |
| `compiler.limits.max_specialization_depth` | 128 | One expansion path |

- Values are positive integers, not booleans, floats or coercible strings. Inputs are never silently truncated.
- Kotlin, Dart, C# and JS/TS move each record, argument list and result across their bridge as call words, at most 256 scalar words each. A wider value fails generation with `KOTLIN_BRIDGE_LIMIT`, `DART_BRIDGE_LIMIT`, `CSHARP_BRIDGE_LIMIT` or `WASM_BRIDGE_LIMIT` at its declaration. This limit is fixed, not a `compiler.limits` key.
- A type nests at most 16 levels and names at most 256 types after its aliases and type arguments are expanded, because its shape becomes part of generated names. A larger type fails with `TYPE_LIMIT` before any name is built. A generated file or folder name holds at most 255 bytes. These limits are fixed too.
- The project YAML and every module YAML in the invocation may set limits, and each limit takes the smallest declared value, so no manifest can loosen another's limit.
- Transitive imports, manifest definitions and expansions are counted before allocation. Cycles and duplicate identities are detected independently of numeric limits.
- Nesting is checked before recursive descent. Diagnostics and error recovery are bounded too.
- Diagnostics report source spans and the import or expansion chain.
- IDL and YAML never evaluate host expressions. Names and paths are never shell input.
- An explicitly configured formatter runs through an argument array, a validated executable path, a timeout and an allowlisted environment.
- Templates, formatters and external adapter sources are trusted developer configuration, not a sandbox for third-party code.

Runtime resource limits are typed options passed when a context, attachment or subscription is created (section 12). They are not YAML settings, and generation never changes the policy of an existing context. Their built-in defaults:

| Option | Default | Scope |
| --- | --- | --- |
| `max_value_depth` | 64 | Value conversion |
| `max_container_elements` | 1048576 | One list, set or map. A scalar array is one payload |
| `max_value_bytes` | 67108864 | One payload |
| `max_conversion_bytes` | 268435456 | One invocation |
| `max_owned_buffer_bytes` | 268435456 | One DataRef allocation or adoption |
| `max_context_owned_bytes`, `max_context_temporary_bytes`, `max_context_operations`, `max_context_access_leases` | Unset | Context aggregates |
| `max_attachment_queued_bytes`, `max_attachment_roots` | Unset | Each attachment of the context |
| `max_stream_queued_bytes` | Unset | Each stream of the context |
| `stream_capacity` | 16 | Default lossless subscription capacity |
| `max_pending_dispatch` | 64 | One bound executor |
| `trace_enabled` | false | Context diagnostics |

Sizes and counts are positive integers in bytes, elements, depth or count. An unset aggregate is distinct from zero, and an explicit null may clear an optional aggregate but never a mandatory finite limit. A latest-frame stream has one fixed pending slot and never inherits lossless capacity. Executor bindings, provider execution profiles, ownership and stream policy are typed per-resource options, never a name that creates a thread or grants affinity. Independently initialized integrations that disagree on a shared context's policy require the context owner to choose one explicitly. There is no last-loaded-wins rule.

### 10.8 Diagnostics

Diagnostics carry a stable symbolic code, severity, message, source path, line, column and span, related locations, module and target context, and actionable guidance. Example codes are `CONFIG_UNKNOWN_KEY`, `IDL_UNRESOLVED_SYMBOL`, `NAME_COLLISION`, `ABI_INCOMPATIBLE`, `OUTPUT_UNOWNED` and `DEPENDENCY_CYCLE`.

- One typed code registry defines every code. Diagnostics are sorted by location and code.
- With `--json`, the CLI writes structured records to standard error, separate from ordinary results.
- Secrets and sensitive arguments are redacted. Generated files never contain machine paths, although local diagnostics may.
- Errors are never downgraded to hide a missing target capability or failure.
- Exit status is 0 on success and 1 on any failure.

Status: `src/polyglue/diagnostic_catalog.py` is the one registry of every code, with its severity, summary and guidance, and raising an unregistered code fails. Configuration problems have specific `CONFIG_*` codes. With `--json` the CLI writes a record with sorted keys: `code`, `severity`, `message`, `guidance`, `module`, `target`, `span` and `related`, with related spans sorted by location. [docs/diagnostics.md](docs/diagnostics.md) lists every code, and a test keeps it equal to the registry. `UNUSED_IMPORT` is a warning, and every other code is an error. A warning goes to standard error in the text and JSON forms, is reported only for the selected modules and never changes the exit status, and `--warnings-as-errors` turns it into an error before anything is written.

## 11. Native runtime and ABI

The handwritten support library is shared by all generated bindings. Its C++20 core exposes a C11 ABI, and host helpers integrate foreign runtimes. It does not depend on IDL, generated headers, application code, managed SDKs, the Python generator, a transport or a serialization format. The generated CMake source integration selects only the native support components the chosen bindings need.

### 11.1 Responsibilities and ABI rules

| Owner | Responsibility |
| --- | --- |
| core | The process runtime, contexts, attachments, validated handles, ownership and allocation, status, buffer leases, admission, async and cancellation, streams and service slots |
| c | ABI declarations, bootstrap and entry points forwarding to the core. Headers compile as C11 |
| cpp | Typed RAII, conversion and async helpers. No separate runtime |
| Host helpers | Host entry and exit, rooting, conversion primitives, scheduler dispatch, error translation and release on the required domain |
| Generated code | Concrete types, descriptors, typed tables, schema-specific conversion, consumer proxies and provider adapters |
| Application | Business logic, native dependencies, executor selection and explicit initialization and teardown |

- The C ABI is versioned and fixed-width, with explicit alignment, size and version headers and calling conventions.
- Origin, kind, generation and ABI are validated before a live owner is obtained. Allocators and deleters are paired, arithmetic is checked and every ownership transfer is defined.
- No STL layout, foreign object layout, managed pointer or exception crosses the ABI. Exceptions are translated at the owning boundary, including cleanup failures.
- One compatible core per context. Unintended duplicate instances are rejected.
- A garbage-collected host releases a native reference through its collector, and `release()` or `Dispose()` releases it at once (section 12.7). Contexts, operations, subscriptions and observations close explicitly.
- Foreign code, callbacks, schedulers and destructors never run under internal locks. Runtime state is pinned under the lock, the lock is released, then foreign code runs.
- Allocation and release go through the owner's function table. Memory of another DLL, CRT, Python allocator or WASM instance is never freed locally.

Validation, admission, owner retention, value cleanup and retirement mechanics are shared wherever semantics agree. There is no second handle store, registry, allocator authority or cancellation engine, no universal invocation API and no plugin system. Use the simplest locking that proves correctness and optimize only with evidence. Handle validation is an in-process interop contract, not a sandbox against hostile native code.

### 11.2 Typed function tables

A generated adapter holds a typed function table, an opaque context and lifetime operations. Foreign objects are never interpreted directly by another language. Illustrative shape:

```c
typedef struct {
    uint32_t abiVersion;
    uint32_t structSize;
    void *context;
    void (*retain)(void *context);
    void (*release)(void *context);
    polyglue_status (*request)(void *context, const polyglue_http_request *input, polyglue_completion_token completion_token);
} polyglue_http_client_vtable;
```

- Tables use common types from the one installed support header set and never redefine them per module.
- The context field is a private provider cookie obtained only from a validated, retained provider control record. It is accessed only under its lifetime and executor contract.
- This is the provider entry table. A separate generated consumer start entry returns acceptance and the owning operation handle. The core owns acceptance, terminal commitment and delivery.
- The request status reports provider entry after acceptance. An entry failure becomes a typed canonical failure if no outcome was claimed. A provider never both rejects entry and submits success.
- The input descriptor is borrowed for the start call and never stored. Values needed later are captured before acceptance.
- A retained completion token stays valid for the provider's documented lifetime, including late completion after cancellation. Duplicate completions are rejected and their payloads released once, without dereferencing a freed context.

Per-host state belongs to the attachment or provider, never a static singleton. A JNI provider owns its Java roots, an Apple provider its ARC roots and a Dart provider its isolate registrations.

### 11.3 Contexts, attachments and admission

An attachment is one independently closable host execution domain with its bound executors. It is not a language and not necessarily one thread. A JVM attachment can serve Java and Kotlin, an Apple attachment Swift and Objective-C, and two Dart isolates need two attachments. A native attachment can outlive a Flutter engine. A browser context is tied to its WASM instance.

A context belongs to one loaded core. A core may own several isolated contexts, and sharing a core does not share a context or registry. Two independently loaded runtimes are not a shared context, and handles never pass between them.

| Resource | Identity and creation | Close responsibility |
| --- | --- | --- |
| Context | Unique identity, created by an explicit owner that validates ABI profile and options | Control revokes all work and drains every attachment before releasing the core. Ordinary references cannot shut down |
| Executor binding | Host scheduler with affinity test, enqueue, abandonment and cleanup contract | Borrowed stays host-owned. Owned stops after dependent work drains |
| Attachment | Context plus attachment generation. Roots and leases are acquired and Open published atomically | Closes only its own domain |
| Service slot | One per interface in the process runtime (section 14) | Detach clears the slots whose implementation lives in the closing host |
| Interface or callback handle | Context, kind, slot, generation and contract. Root and code lease acquired before publication | Release drops one reference. Attachment close blocks new calls |
| Operation | Captured arguments and reservations, accepted once | Cancel revokes its own delivery. Execution is tracked separately |
| Cancellation source | Independent observation state | Dispose is not cancellation |
| Stream, subscription, service observation | Distinct control identity | Removal ends new delivery or discovery. Admitted work keeps resources |
| Value, buffer, external resource | Transactional init with matching allocator | Only initialized ownership is destroyed, after the last owner and lease |

The runtime never calls a business start, stop, close or dispose method inferred from its name.

```mermaid
stateDiagram-v2
    [*] --> Opening
    Opening --> Open: Initialization succeeds
    Opening --> Closing: Failed with cleanup pending
    Opening --> Closed: Rollback complete
    Open --> Closing: Close requested
    Closing --> Closing: Drain incomplete or resumed
    Closing --> Closed: Execution and releases drained
    Closed --> [*]
```

- Opening admits no business work, registration or lookup. A failure with cleanup pending moves to Closing and gives the owner a rollback control.
- Closing is irreversible. It rejects new work, allows idempotent cleanup and drains execution and releases. A timed-out drain stays Closing, can be resumed and is never reported closed.
- Closed keeps only metadata needed for safe late release. A restart uses a new generation, and a surviving wrapper never resurrects its adapter.

Status: the core implements attachments with `polyglue_context_attach`, `polyglue_attachment_close`, `polyglue_attachment_await_closed` and `polyglue_attachment_release`, context shutdown through `polyglue_context_close` and `polyglue_context_await_closed`, provider membership and pin admission. Owner, `main` and named executor bindings with submit, rejection and abandonment ownership are implemented in the core. `polyglue_context_attach` takes an entry mode: `POLYGLUE_ENTRY_OWNER_THREAD` admits a synchronous call into the attachment's providers only on the owner executor and fails any other thread with `WRONG_EXECUTOR`, and `POLYGLUE_ENTRY_ANY_THREAD` admits it on any thread because those providers reach their owner thread themselves, as the Dart attachment does. Each Dart isolate, the JVM, the Python interpreter, .NET, Swift, Objective-C, JavaScript, and C and C++ together hold one attachment each, opened by the first use, and every provider and service observation of the host is bound in it. Closing it clears the host's services, closes its observations and waits for a bounded time until its providers drain, and a later use opens a new attachment. An attachment drains after its providers are gone, after each admitted call, executor use and execution watch returned, and after each running service signal of its observers returned, so closing it from inside one of them gives `DRAIN_PENDING`. Its release destroys its executors outside the runtime lock, before it returns and before the context counts the attachment as gone. A close that runs out of memory fails with `RESOURCE_EXHAUSTED` before it changes anything. The adapters take affinity from the host and never from a thread identity: Dart asks its VM for the isolate the calling thread runs and for the isolate pinned to that thread, the JVM asks `GetEnv`, Python asks for the thread state of the calling thread, and Apple and .NET code belongs to every thread. Dart closes with `PolyGlue.close()`, the JVM, Python and Swift with `ServiceRegistry.close`, C# with `ServiceRegistry.Close` and Objective-C with `PolyGlueObjcHost`. C and C++ share the attachment that `polyglue_runtime_attachment` opens and `polyglue_runtime_attachment_close` or `polyglue::ServiceRegistry::close` closes. JavaScript closes with `PolyGlue.close()`, which never waits because the instance has one thread. Dart Web reaches the binary through JavaScript, so its `PolyGlue.close()` refuses later calls in both directions with `CLOSED_CONTEXT`, and closing JavaScript also ends its references. A host holds each ticket it keeps with `polyglue_attachment_hold`: a provider owner, a service reference, a lease, a weak reference, a stream source or a subscription. A new or retained ticket has no holder, so it can travel. Once the holder closes, every use fails with `CLOSED_ATTACHMENT` under the admission lock, before a provider is entered, while releases and stream cancels still work. Holding a ticket that another open attachment holds fails with `INVALID_ORIGIN`, except for a stream source, which moves to its last holder. Generated and support code holds its own tickets, and C code calls the function itself. A later use opens a new attachment and never revives a ticket of a closed one, and a Dart isolate never opens a second one.

**Admission.** Admission atomically acquires execution references while caller and target attachments are Open. Service slot resolution and provider acquisition are one transaction. Replacing or clearing a service lets admitted work complete. Closing an attachment denies the prepare and the start of an asynchronous operation of its providers with `CLOSED_ATTACHMENT`. An operation that already runs keeps running, and the close drains it. The host dispatch gate rechecks generation without resolving again. Dispatch denied after acceptance completes the consumer with a cancellation or lifetime status and releases the envelope once. A close racing with dispatch prevents entry or counts it in the drain. No check-then-call gap.

**Publication.** Foreign roots are owned before publication, and a failure after unlocking never leaves a partial registration. Lock ordering is documented with the implementation. Reservation or scheduler failure before acceptance rejects the start with no completion. Dispatch is enqueued only after acceptance, and a later enqueue failure terminates through the delivery protocol (section 13). A scheduler that may run inline and then report failure must distinguish admitted execution from a rejected envelope. Execution, pending dispatch and affine release counters are separate from reference counts.

**External host termination.** Cooperative close is the supported path. If a host is revoked unexpectedly, the runtime revokes its admission, rejects stale envelopes without entering it, releases independent native resources when safe and reports incomplete cleanup. It never claims the host drained, never frees memory or unloads code still reachable by native execution, and never retries or fabricates success.

### 11.4 Initialization, construction and teardown

Loading code, creating a core, attaching a host, binding an executor, constructing a provider, setting a service, starting an operation and starting an application service are separate steps. Import or library load may set up language metadata and constants only. The process runtime of section 14.3 is created by the first call that needs it. Loading never creates a context, launches workers, registers providers, opens sockets or guesses a UI executor. Teardown never runs from loader callbacks, static destructors, interpreter finalization or GC finalizers.

**Attachment preparation.** Verify the core descriptor and host capability, resolve executors, acquire leases, allocate control and release records, install callbacks, then publish Open. Parent admission is reserved first, so a concurrent context close either drains the published attachment or denies publication and tracks rollback. Rollback runs in reverse order and never closes a borrowed scheduler or existing core. Pending rollback cleanup is returned to the owner as a failed outcome with a cleanup control. Retries use new identities after prior resources are safe.

**Construction.** User objects come from generated constructors or IDL factories (section 4), never from a host class name. An async factory publishes only a fully constructed result, and cancellation or failed conversion releases an unclaimed owner. Services with files, sockets, sensors or pools expose their own explicit lifecycle methods and states. Runtime generations never reopen, so a restart uses a new generation or an explicitly restartable business contract.

**Teardown order.**

1. Stop application intake and request service stop.
2. Revoke admission and discovery.
3. Cancel operations and subscriptions.
4. Drain execution and host-affine cleanup.
5. Close callback entry points.
6. Release the attachment and owned executors and loaders.
7. Destroy the host or core only if the application owns it and all peers drained.

Control stays with an external owner that does not depend on the drain. Awaiting a drain from work that must itself drain cannot succeed. The core does not detect it, so the wait ends with `DRAIN_PENDING` at its time limit, and a caller inside such work closes without waiting. A time limit beyond the range of the clock waits without a deadline. No executor is blocked on work that needs it, and owned threads, including implicit std::jthread joins, are joined only from a safe external domain. Success, timeout with pending cleanup and irrecoverable destruction are reported distinctly. Destructors are never guaranteed on forced process exit.

A normal integration attaches once and then makes typed calls, with no per-method lookup or repeated rooting. Extra contexts exist only for really different lifetimes. One lifecycle implementation serves attach, service slots and shutdown.

### 11.5 Call and return across the ABI

The proxy validates and pins the provider, converts arguments, invokes the table and decodes the result, releasing temporaries on every path. Both directions use the same declared types. A return is not a reverse call, and each role can start its own call.

```mermaid
sequenceDiagram
    participant D as Dart consumer or provider
    participant F as Dart adapter
    participant R as Shared C ABI
    participant J as JNI adapter
    participant K as Kotlin consumer or provider
    D->>F: findById(BigInt.from(10))
    F->>R: Validate, pin and start typed call
    R->>J: Invoke Kotlin provider
    J->>K: Execute lookup
    K-->>J: User or absence
    J-->>R: Complete with owning result
    R-->>F: Deliver completion
    F-->>D: Resolve Future
    Note over F,J: Invalid handle, conversion or provider failure completes with a typed status and releases temporaries
    K->>J: findById(20)
    J->>R: Start call in the opposite direction
    R->>F: Dispatch to Dart provider
    F->>D: Execute on owning isolate
    D-->>F: User or absence
    F-->>R: Complete with owning result
    R-->>J: Deliver completion
    J-->>K: Resume suspend call
```

Runtime errors and cancellation complete with their own status, never as an absent value.

### 11.6 Lifecycle operations and runtime errors

Context control, attachment close authority and interface ownership are separate authorities. Releasing a facade never closes an unrelated context or attachment, and facades need no raw pointers.

| Operation | Contract |
| --- | --- |
| createContext(options) | New isolated context with owning control |
| attach(context, executor) | Attach the current host domain to an Open context with explicit executors |
| acquireStatic(attachment, contract) | Context-bound static facade without changing the default |
| closeAttachment(control) | Revoke admission and start the attachment drain |
| shutdownContext(control) | Revoke all admission and start full shutdown |
| release(reference) | Release only that reference |
| awaitClosed(control) | Await the drain. Timeout reports it incomplete and can be resumed |

Concurrent close requests converge on one transition. Names and layouts are frozen with the physical ABI after representative foreign-host proofs (section 20).

**Status.** Every fallible ABI operation returns its own uint32 status and optional owned error details, never a thread-local last error. 0 means only success or acceptance. Each call initializes its outputs, publishes only the valid outcome and keeps its status across nested calls. Required symbolic families:

`INVALID_ARGUMENT`, `INVALID_DESCRIPTOR`, `INVALID_ORIGIN`, `STALE_HANDLE`, `WRONG_HANDLE_KIND`, `INCOMPATIBLE_CONTRACT`, `INCOMPATIBLE_ABI`, `CLOSED_CONTEXT`, `CLOSED_ATTACHMENT`, `INVALID_STATE`, `MISSING_SERVICE`, `MISSING_STATIC_BINDING`, `DUPLICATE_STATIC_BINDING`, `UNSUPPORTED_CAPABILITY`, `UNAVAILABLE_PLATFORM`, `WRONG_EXECUTOR`, `UNSUPPORTED_SYNC`, `REENTRANT_WAIT`, `CONVERSION_FAILED`, `PRECISION_LOSS`, `RESOURCE_EXHAUSTED`, `SCHEDULER_REJECTED`, `PROVIDER_FAILED`, `CANCELLED`, `DEADLINE_EXCEEDED`, `DRAIN_PENDING`, `HOST_LOST`, `NOT_READY`, `MISSING_BINARY`, `INTERNAL_ERROR`.

- Status names the failing stage. Numeric values are frozen with the ABI header. A runtime status never becomes a business Result error.
- A drain timeout is `DRAIN_PENDING`, not proof that execution ended. Deadline and explicit cancellation stay distinct.
- `MISSING_BINARY` reports that the support could not open the app binary (section 6.9). Its message names the file.
- `NOT_READY` reports that a polled operation has no outcome yet. It is never terminal, never a failure outcome of a provider and never a business error.
- Status never needs allocation. On OOM no details are allocated. Completion and cleanup state is reserved before acceptance, so failing to build detail text never strands a caller.
- Details carry a symbolic code, logical operation identity, phase and safe message, never foreign exception objects or sensitive arguments, and are destroyed once.
- The primary error is preserved and cleanup failure recorded separately with bounded fallback diagnostics. No throwing destructor or swallowed release error.
- Managed APIs map statuses to native exceptions or typed results matching their signatures. Each language names the status in its own style, and only C uses the `POLYGLUE_` constants: `polyglue::Status::MissingService` in C++, `PolyGlueStatus.missingService` in Swift and Dart, `PolyGlueStatusMissingService` in an Objective-C `NSError` code, `PolyGlueStatus.MissingService` in Kotlin and in JS/TS, where the value is the string `"missingService"`. A code outside the ABI range reaches every language except C as the internal error status.

Status: the C ABI defines every family above with `polyglue_status_name`, and `polyglue/error-details.h` creates, reads and destroys owned details with a code, operation, phase and UTF-8 message of at most 4096 bytes each. The C++, Swift, Objective-C, Kotlin, Java, Dart and JavaScript error types carry that language's typed status. Every generated synchronous operation and every synchronous provider table entry take an optional `polyglue_error_details **` output: a failure publishes the operation's IDL identity, the phase and a safe message through `polyglue_error_details_publish`, which keeps details a nested call already published, bounds and repairs the text and leaves the output empty on allocation failure. Every target publishes its implementation's failure message and exposes the details on its error type in both directions. An async completion carries details too: `polyglue_async_fail` publishes them with the failure, the delivery exposes them until it is released, a C provider fails with details through the generated `_fail_details` and C++ through `Completion::fail(status, message)`, and every target raises the message. A stream end carries details too: `polyglue_stream_fail` ends a stream with owned details whose code is the failure status, the end event owns them until it is cleared, C++ fails a stream through `StreamProducer::fail(status, message)`, and every target passes its producer's failure message to the reader in both directions. Every fallible function of the support runtime, such as `polyglue_context_open`, takes the same optional output as its last parameter: the exported functions are generated from the frozen function table, so each one publishes its own name as the operation, the `runtime` phase and a fixed message for its status, and C++ raises them on `RuntimeError`. `polyglue_error_details_create` and `polyglue_error_details_code` return only a status, because they build and read the details, and so do `polyglue_bootstrap` and `polyglue_borrow`, because a library that has borrowed no core yet cannot read details. `NOT_READY` publishes nothing, because it is not a failure. The generated C helpers that bind a provider, start an async operation, complete it or move a stream element return a status only.

### 11.7 Handles and ownership tickets

Handles are opaque, runtime-owned, nonreused identity and generation tokens encoding origin, kind, slot and generation. They are never caller addresses to dereference.

- The encoding defines reserved bits, invalid zero, limits and 32-bit, 64-bit and WASM forms, and is frozen with the ABI.
- Generations and reference counts never wrap into valid identities. Exhaustion is a typed resource error.
- Validation and acquisition of a strong pin are one transaction. Weak acquisition uses the same path, yielding absence when expired and an error for wrong origin or kind.
- A runtime-instance handshake with nonreused identities makes independent runtime copies reject each other's tokens. Version strings never establish compatibility.

Object identity, ownership tickets and execution pins are distinct. Each owning acquisition carries one release obligation, and a copied raw token is not a retain, so a double release never consumes another owner's right. After a control ticket is released its raw token is stale even if the object lives. Safe wrappers close by atomically exchanging their ticket for empty, so a concurrent use either pins first or fails. Weak, control, operation and transfer tickets have their own kinds. Retired ticket metadata is reclaimed through slot and generation validation without unbounded tombstones.

Code and cleanup metadata stay loaded while any owning release or admitted execution can reach them. After cooperative close, inert wrappers release their metadata without re-entering the host. A library with live callbacks, handles or executing code must not be force-unloaded.

### 11.8 Contract fingerprints

All identities use one versioned canonical descriptor encoding and SHA-256 with domain separation. The full digest is stored. A compact runtime identifier needs collision detection against the full descriptor.

| Identity | Contents |
| --- | --- |
| Logical declaration ID | Fully qualified case-sensitive name and kind, with canonical generic arguments or ordered overload parameter types and static discriminator |
| Semantic fingerprint | Canonical types, ordered members, defaults, value rules, ownership, execution and cancellation semantics |
| ABI fingerprint | Semantic closure plus profile, lowering, layouts, tags, calling conventions and table order |
| Public API fingerprint | Generated names, signatures with externally significant parameter names and labels, package or module and ownership plan |
| Artifact hash | Per-file SHA-256 in the manifest, never hashing the manifest itself |

- Hash a canonical graph of the reachable closure, not nested neighbor hashes. Nodes are sorted by logical ID in UTF-8 byte order, references are length-delimited IDs, ordered declarations keep contract order and unordered sets sort by encoding.
- Integers are exact, strings UTF-8, floats in declared width with one canonical NaN and signed zero kept. No host JSON coercion or source spelling.
- Names, paths, comments, timestamps and file order never enter logical, semantic or ABI digests. A local parameter name never enters the public digest.
- Each node is visited once, so reference cycles terminate and a dependency change reaches every root that includes it. No fixed-point iteration or language hashCode. Recursive expansion without finite identity is rejected.

Presentation-only changes never alter logical, semantic or ABI digests, and a changed linker symbol is caught by the public artifact contract. Field order, ownership, signature and layout changes are always caught. A required mismatch fails before any adapter is invoked, without translation. Native and WASM profiles of one interface may differ and never exchange handles. Golden digests are traversal-order independent and tested with recursive interfaces, nested generics, renamed symbols and changed dependencies.

Status: native lowering computes the logical, semantic, ABI and C/C++ public API digests for every record, enum, flags and interface with the `polyglue.canonical.1` encoding over the sorted reachable closure, including declarations of dependency modules. Each interface contract and async operation contract embedded in the generated sources is derived from the ABI digest, and the runtime rejects a mismatched contract before entering a provider. The manifest of every bundle records the ABI digest of its module as `abi`, which is the same for every target, and as `public_api` the digest of its own target: the package or module a consumer imports, the generated names and types with everything they reach, the aliases, and the parameter names and labels in Swift, Objective-C, Kotlin, Python and C#, whose calls write them. A name annotation changes only the public digest of its language. Golden recursive and generic cases protect the encoding.

### 11.9 Physical ABI baseline

There is one versioned C11-compatible profile per architecture and calling convention and a separate WASM32 profile. This is local in-process interop, not IPC or a wire format.

| Element | Representation |
| --- | --- |
| Bool | uint8_t |
| Integers | intN_t and uintN_t |
| Floats | IEEE binary32 and binary64. Incompatible hosts are rejected |
| Status and tags | uint32_t |
| Lengths | uint64_t |
| WASM offsets and indices | uint32_t, bounds-checked, little endian |
| UUID | Network-order bytes |
| Optional tag | 0 absent, 1 present |
| Result tag | 0 success, 1 business error |
| Variant tag | Assigned ordinals, including payload-free cases |

- No packed structs, compiler-sized enums, native bool, long, size_t, wchar_t, references, STL or managed layouts. Pointers only for trusted native payloads and functions. Raw buffers are never endian-converted.
- Every descriptor starts with uint32_t abi_version and uint32_t struct_size. A machine-readable ABI inventory from the lowering plan defines width, alignment, offset, size, ownership and legal tags.
- Without a target SDK, the generator emits declarations and planned assertions. Literal offsets appear only for frozen profiles. Static assertions compile in real C and C++, and FFI layouts are checked with host tooling. Planned layouts are never labeled verified.
- Padding is never data. Unknown tags are rejected and inactive payloads never read.
- Outputs start in a documented empty state, and success status is required before reading them. Empty storage for a required value is not a valid value.
- Only initialized ownership is destroyed. No memcpy of owning descriptors or copying of uninitialized bytes.
- Typed arrays give count, representation, alignment and stride, with checked length times stride.
- All function pointers use one declared call convention macro, cdecl on Windows unless another versioned profile is chosen. Exceptions never unwind across C.

Status: every C entry point uses `POLYGLUE_API` and `POLYGLUE_CALL`. `POLYGLUE_SHARED` builds the runtime as a shared library that exports only the `polyglue_` entry points and hides private symbols. CI links the generated C calculator against the runtime DLL with MSVC.

The freeze gate is a checked-in header, a layout inventory, compiled C and C++ and a real foreign FFI round trip. Other targets use the frozen or a separately proven profile.

Status: ABI version 3 is frozen. The checked-in header `polyglue/abi-layout.h` asserts the size, alignment and every field offset of each support struct for two profiles, and the core and the borrowed forwarders include it, so a host whose layout differs fails to compile. The `p64` profile covers 64-bit hosts, such as x86_64 and arm64 on Linux, Android, Apple platforms and Windows. The `p32` profile covers 32-bit hosts whose 64-bit integers are 8-byte aligned: armv7, wasm32 and Windows x86. The 32-bit x86 System V ABI of Linux and Android aligns 64-bit integers to 4 bytes, so it is rejected. Clang checked the header for all of these targets. A token is 32 bytes: two 64-bit origin words, the context and the ticket, with zero meaning empty. Status values are 0 to 30 as listed in section 11.6, and C++ sees them as `polyglue::Status`. Every generated bundle writes `polyglue-abi.json` with `"status": "frozen"`, the ABI version and the `p64` and `p32` layouts of each generated C type, its C header asserts the same values at compile time, a Python `ctypes` test checks the inventory against the host C ABI, and another test checks the support types in the inventory against `abi-layout.h`.

| Support struct | p64 size | p64 alignment | p32 size | p32 alignment |
| --- | --- | --- | --- | --- |
| `polyglue_abi_header` | 8 | 4 | 8 | 4 |
| `polyglue_array_view` | 16 | 8 | 16 | 8 |
| `polyglue_async_delivery` | 48 | 8 | 40 | 8 |
| `polyglue_async_invocation` | 88 | 8 | 80 | 8 |
| `polyglue_async_payload` | 24 | 8 | 16 | 8 |
| `polyglue_bootstrap_table` | 1024 | 8 | 516 | 4 |
| `polyglue_bytes_view` | 16 | 8 | 16 | 8 |
| `polyglue_context_options` | 240 | 8 | 240 | 8 |
| `polyglue_contract_id` | 32 | 1 | 32 | 1 |
| `polyglue_executor` | 40 | 8 | 24 | 4 |
| `polyglue_limit` | 16 | 8 | 16 | 8 |
| `polyglue_list_view` | 16 | 8 | 16 | 8 |
| `polyglue_mutable_bytes_view` | 16 | 8 | 16 | 8 |
| `polyglue_notification` | 24 | 8 | 12 | 4 |
| `polyglue_provider_call` | 48 | 8 | 40 | 8 |
| `polyglue_provider_descriptor` | 80 | 8 | 60 | 4 |
| `polyglue_provider_view` | 40 | 8 | 36 | 4 |
| `polyglue_service_key` | 56 | 8 | 56 | 8 |
| `polyglue_stream_event` | 32 | 8 | 24 | 8 |
| `polyglue_task` | 24 | 8 | 12 | 4 |
| `polyglue_token` | 32 | 8 | 32 | 8 |
| `polyglue_uuid` | 16 | 1 | 16 | 1 |

### 11.10 Operational ABI inventory

All adapters share one typed operational contract. The table lists semantic operations, not final symbols.

- Output slots are initialized-empty, writable, aligned and nonoverlapping. A nonempty slot is rejected unmodified, and the caller releases old outputs before reuse. Owning input and output overlap is rejected unless an operation defines it.
- Inputs are borrowed unless explicitly consumed on success. Failure consumes nothing except under the completion convention below. Success transfers exactly the documented owner and failure leaves outputs empty.
- Owning C descriptors are move-only. Bitwise copying is not cloning, and moved-from state is cleared.
- Cleanup of a valid owner stays available during Closing and for inert wrappers after Closed.

| Family | Behavior |
| --- | --- |
| Context create, acquire, release | Create returns unique shutdown authority and an ordinary reference. Releasing the reference never closes |
| Context shutdown and drain | Revoke admission atomically and return an owning drain observer. Self-wait is rejected |
| Attachment attach, close, drain | Acquire roots transactionally and return owning control. Parent close orders publication or rollback |
| Executor bind and release | Borrow or transfer the scheduler owner. Owned executors stop after dependents drain |
| Interface create, retain, release, view | Root and code lease before publication. Views keep identity. Pin and final release are atomic |
| Sync invoke | Borrow arguments, validate affinity, pin, convert and call outside locks |
| Operation prepare and start | Prepare owns the snapshot and reservations. The first start consumes the single start right, accepted or rejected. Only acceptance returns an operation owner |
| Operation cancel, observe, release | Cancel needs operation authority. Releasing an observer does not cancel |
| Provider complete, execution end | The token claims one outcome. A valid token with a valid payload consumes the payload even when late or duplicate. An invalid token consumes nothing. Execution end is independent and idempotent |
| Completion token retain, release | Retained before scheduling work. Final release waits for code dependencies |
| Delivery claim and commit | Pin the live consumer, admit one materializer and commit one result while the cancellation gate is live |
| Notify and acknowledge | Settle completion once on the consumer executor and keep roots until notification ends |
| Drain and release | Release remaining owners on permitted domains and acknowledge actual cleanup, not enqueue |
| Callback acquire, invoke, revoke, release | Keep scoped, retained or one-shot identity and validate the owner executor |
| Weak create, acquire, release | Atomic promotion or absence. No resurrection |
| Service set, clear and static bind | Validate and publish atomically. A call selects the current implementation at admission. Replacement never cancels work |
| Stream acquire, subscribe, request, cancel | Separate stream and subscription owners. Demand follows section 13 |
| Cancellation source, token, observer | Atomic registration and check. Dispose does not cancel |
| DataRef allocate, copy, adopt, slice | Initialized owner. Adopt transfers only on success. Slice pins the same storage |
| Borrow acquire, access, close | Atomic lease acquisition. Direct sync only |
| Transfer create, claim, abandon | Same core, compatible attachments, one claim or abandonment |
| Error detail and diagnostics | Matching destroy. No authority |

**Start and completion invariants.**

- A rejected start exposes no operation or completion. Provider or dispatch rejection after acceptance is a completion failure.
- Inline completion still returns acceptance and a valid operation handle. Independent start-call, execution and token references keep in-use state alive.
- A provider return after cancellation does not prove scheduled work ended. The execution lease ends only at the documented boundary.
- If entry fails after acceptance, the runtime claims a typed failure. If a provider ends without completing, the adapter synthesizes a provider-protocol failure while the completion right is live. Host loss never becomes invented success.

The final inventory specifies per function the layout, consumption on every status, permitted caller and release domain, linearization point and failure codes. Headers, table sizes, token encoding, status values and layout fixtures are frozen before backends expand. Tests cover detail ownership, reentrant error isolation, duplicate raw release, completion without execution end and the reverse, invalid-token nonconsumption and cancellation during materialization.

### 11.11 Shared core across independently built libraries

Linking does not share a runtime by itself. Shared mode has one core owner exporting a versioned C bootstrap entry point, or the application passes its validated bootstrap descriptor. Bootstrap returns the ABI profile, schema version, required features, immutable function table and an owning runtime-instance reference. The consumer compares the full fingerprint and core identity before attaching.

- The context comes from the embedding application, never from library name, global address, symbol interposition, load order or version string.
- Loader entry points such as JNI_OnLoad, PyInit functions, DLL entry and WASM start only set up required metadata or exports. Each required loader symbol is consolidated per binary, and generated modules contribute registration tables.
- An adapter acquires a loader lease for the core and its own library and verifies ABI and dependency manifests before attaching.
- Isolated copies may coexist but never exchange handles. Static archives in several shared objects form independent cores when isolated, and symbol preemption is never relied on.
- Shared mode links one owner, and borrowers use its bootstrap table without a private core, or every product links one shared runtime. Conflicting link profiles are rejected.
- Private symbols are hidden. Only the C ABI, bootstrap, generated public symbols and loader entries are exported.
- Table, provider and deleter code stays leased until its last owner retires. A dependency's detach never closes unrelated attachments.

| Environment | Verification |
| --- | --- |
| Linux and Windows | Library identity, exported bootstrap, loader lease, CRT pairing, rejection between isolated copies |
| Apple | Explicit framework ownership, real mixed module import, no duplicate runtime across frameworks |
| Android and JVM | Native library, JavaVM and class-loader ownership, separate attachments over one core |
| Python | Extension loader and interpreter identity |
| Dart, Flutter, .NET | Explicit library resolver and attachment binding |
| JS and WASM | Exact WASM instance and memory profile. No sharing by name or pointer |

Conformance proves shared and isolated ownership, direct and service slot calls, partial detach and outstanding code leases (section 17).

Status: two shared libraries in one process that attach the support in the embedded mode each get their own core with hidden symbols, so a ticket from one is rejected by the other with `INVALID_ORIGIN`. In the shared mode both use the one shared core and accept each other's tickets. Every core exports `polyglue_bootstrap(abiVersion, &table)` from `polyglue/bootstrap.h`, which returns its immutable `polyglue_bootstrap_table`: an ABI header and one function pointer for each of the 118 C ABI functions, in the frozen order of `polyglue/bootstrap-functions.h`. Another ABI version fails with `INCOMPATIBLE_ABI`. In the borrowed mode `polyglue-runtime` is a static library of forwarders with no core: the library hands its forwarders the owner's table through `polyglue_borrow(table)`, which checks the ABI version and table size and accepts one table, and a call before it fails with `INVALID_STATE`. A core that owns its implementation answers `polyglue_borrow` with `INVALID_STATE`, so every mode exports the same C ABI. `tests/native/core-modes` proves all three modes on Linux in the C workflow and on Windows and macOS in the support workflow, and checks that a borrowed library holds no core code and exports no `polyglue_` symbol. An attachment leases the library of each executor bound to it: the core takes its own reference from the system loader and returns it after the destroy callback of the executor, outside the runtime lock. An application that unloads the library early therefore leaves its tables, objects and deleters working until the attachment is released, and releasing one attachment leaves the others alone. A core stays loaded until the process ends once it handed its table out or opened an attachment, because its runtime is never destroyed and it cannot unmap the code it runs, so an embedded library that attached stays loaded too. The adapter's library stops its own threads before the attachment is released, and a caller inside that library holds its own reference. A provider created directly in a context, without an attachment, holds no lease, and its library must outlive it. The `library-leases` test of the same project unloads two libraries early in every mode on Linux with glibc, on Windows with MSVC and on macOS, where each one is a framework.

## 12. Memory and buffers

### 12.1 Buffer contracts

| Type | Ownership | Copy policy | Allowed lifetime |
| --- | --- | --- | --- |
| bytes | Independent value | Snapshot by default. Exclusive transfer may avoid a physical copy | Independent |
| DataView | Borrowed read-only | No implicit copy | Scoped synchronous access |
| MutableDataView | Exclusive borrowed write | No implicit copy | Scoped synchronous access |
| DataRef | Shared owned buffer | No implicit copy | Until the last owner and lease end, then the deleter runs |

```text
interface ImageProcessor {
    process(data: DataView): DataRef;
    processInPlace(data: MutableDataView): void;
    async processAsync(data: DataRef): DataRef;
}
```

- Views are allowed only as direct synchronous parameters, including synchronous callback parameters. Borrowed returns, fields, collection elements, async parameters and escaping captures are rejected. Async work retains a DataRef or copies.
- A view alone never becomes an owning buffer. A DataRef over borrowed storage needs a retainable owner with a legal independent lifetime. An explicit copy creates a new owner. A mutable view cannot become a shared reference while its borrow is active.
- DataRef retains the true owner, including for slices. It is read-only by default, and a reference count of one never grants write access.
- Conversion to bytes copies explicitly. An unsupported shared-memory conversion fails or asks for an explicit copy.

One storage, range and lease implementation serves all three capabilities, and DataRef adds owning lifetime. bytes uses ordinary value conversion, where move or copy-on-write optimizations keep value semantics. There is no second buffer engine or per-language allocator.

### 12.2 Ownership matrix

The ABI names the owner of every allocation, reference, lease and queued envelope. Inputs are borrowed unless their semantics acquire an owner. Async operations capture before publication (section 13). Success transfers exactly one owning result, and failure transfers none. Conversions commit only after full construction. Reference leaves inside records, variants, optionals, collections and external types are retained recursively, never copied into new providers. Copying a value and retaining a capability are distinct.

| Resource | Owner and release |
| --- | --- |
| C string, bytes, record or collection | Allocator provenance with generated init and destroy. Only the creator's destroy frees it. Destroy accepts empty values |
| C++ object | One shared control block per interface identity. Never a second shared_ptr from get() |
| Host proxy | One native reference, released by the host collector or at once by idempotent `release()`, invocation pin for admitted work |
| Foreign provider | Strong host root, released once on its host domain after final ownership and execution |
| Weak reference | Nonowning identity, atomic upgrade or absence |
| Scoped callback or view | Scope generation plus lease. Scope end blocks new access |
| Retained callback | Independent callable root, released by the host collector |
| Operation | Independent result, start, execution and token owners |
| Stream and subscription | Separate controls, independently owned queued items |
| Service slot | Runtime-owned entry |
| DataRef or slice | Storage owner and range. Deleter once after last owner and lease |
| External resource | Its descriptor defines ownership, release, affinity and rollback |

No allocator mismatch or freeing of foreign-library memory. Deleter code stays loaded until its resources are released. Cleanup works during Closing and never needs a live registry. Wrapper close is idempotent, which never makes a duplicated raw token releasable twice.

### 12.3 Host representations and rules

| Host | Views and owners | Required implementation |
| --- | --- | --- |
| C | Pointer and length view, opaque owning handle | Checked layouts, explicit init and destroy, no unvalidated dereference |
| C++ | span-like view, RAII reference | Correct shared_ptr control block, atomic weak promotion, nonthrowing destructors |
| Java and Kotlin JNI | Checked scoped view, no ByteBuffer escape | Per-thread JNIEnv, bounded local refs, global refs only for owning roots, weak globals promoted with NewLocalRef or NewGlobalRef, deleted once on an attached JVM thread |
| Objective-C | Checked scoped wrapper, retained owner | ARC, copied escaping blocks, paired bridge transfers, autorelease pools on foreign threads |
| Swift | Checked scoped access, raw pointers only through an unsafe API | Balanced Unmanaged retains, withUnsafeBytes pointers never escape, explicit Sendable checks |
| Python | Checked wrapper, owning buffer exporter | New, borrowed and stolen refs distinct, paired GetBuffer and Release, correct interpreter state |
| Dart and Flutter | Checked native view, owned FFI reference | Native owner independent of the wrapper, native-only finalizer, optional immediate `release()` |
| C# | Scoped access under a SafeHandle lease | DangerousAddRef lease for raw access, rooted delegates and GCHandles until drain, no Span in async |
| JS and TS | Leased linear-memory access, no unrestricted TypedArray | FinalizationRegistry release of reference tokens, optional immediate `release()` and runtime roots |
| WASM | Instance-scoped identity, checked range and generation | Views reacquired after growth, explicit shared-memory synchronization |

Host rules the table does not capture:

- **JNI.** Metadata is resolved in the correct class loader and cleared on shutdown. Identity uses IsSameObject or provider identity, never jobject addresses. No global root per scalar, value or repeated crossing. Pending exceptions are checked after every throwing call. Only PolyGlue-attached threads are detached. Critical array access never spans dispatch, blocking or other JNI calls. NewDirectByteBuffer neither owns nor frees memory.
- **Apple.** __bridge alone transfers nothing. Sendable is never inferred from reference counting or actor names. ARC destruction never runs under locks. NSData bytes are valid only under the owner's mutation contract.
- **Python.** Buffer exports validate format, shape, strides, readonly flag and range. Plain memoryview cannot be revoked and is not exposed by default. PyGILState_Ensure is not a subinterpreter strategy, the GIL never protects native state and free-threaded builds need proof. Never DECREF under core locks or after interpreter destruction.
- **Dart.** NativeFinalizer runs native code and never enters Dart: it queues the release for the support's releaser thread. NativeCallable.listener retains queued arguments until consumed or denied and closes only when no call can enter. A TypedData view over native memory proves no ownership.
- **JS and WASM.** Memory growth can detach old views, so views are revalidated under the lease. FinalizationRegistry releases reference tokens but never provides the correctness of views, leases or drains. Workers, realms, instances and GPU buffers need explicitly proven adapters.

Status: C and C++ generate every buffer form. Swift, Objective-C and Kotlin call operations with buffers. Swift passes its own `Data` to a `DataView` and `inout Data` to a `MutableDataView` without copying the bytes, through `withUnsafeBytes` scopes that end with the call. A `DataRef` is `PolyGlueData`, an owner that releases its reference in `deinit` and reads or writes in place only inside a leased closure. Objective-C passes the bytes of `NSData` and `NSMutableData` for the call, and a `DataRef` is `PolyGlueObjcData`. Kotlin passes a `PolyGlueData` owner for every form, and the JNI glue lends its storage to the call under a scoped read or write lease through `polyglue_data_read` and `polyglue_data_write`, so no `ByteBuffer` or array pin escapes. A `ByteArray` enters and leaves only through an explicit copy that the runtime counts. A `DataRef` field of a record crosses in all three, and Swift may also hold and call interfaces with async operations it only calls, such as the HTTP client. `examples/camera` checks the grayscale with exact copy counts from Swift, Objective-C and Kotlin on a desktop JVM with CheckJNI, and `examples/http` checks a Swift `DataRef` request body with one counted copy. Swift and Objective-C also carry a `DataRef` inside optionals, lists and results in both directions, proven by `Timeline.collect`, `bundle` and `pick` in the Swift timeline and `collect`, `bundlePhotos` and `choosePhoto` in the Objective-C timeline. Kotlin and Java carry a `DataRef` inside optionals, lists and results in both directions too, proven by `Shelter.collect`, `bundle` and `choosePhoto` in `examples/shelter` and `Darkroom.collect`, `bundle` and `choosePhoto` in `examples/java`. Every managed target also carries a `DataRef` as a map value in both directions, proven by the `shelve` and `albumOf` operations of the Swift, Objective-C, Kotlin, Java, Python, Dart, JS/TS and C# samples. A JavaScript implementation borrows each view for its dispatch through a loan the runtime revokes when the call returns, retains a `DataRef` it receives and transfers a new reference for one it returns, proven by the `Retoucher` of `examples/wasm/advanced`, and a JavaScript function passed as a callback receives them the same way, proven by its `Tint` callback. A synchronous Swift implementation receives a view as its own `Data`, a mutable view as `inout Data` copied back into the caller's bytes when it returns, and a `DataRef` as a retained `PolyGlueData`, and lends the `DataRef` it returns for the caller to retain during submit, proven by the `Retoucher` of `examples/apple/timeline`, and a closure passed as a callback receives them the same way, proven by its `Tint` callback. A synchronous Objective-C implementation receives a view as its own `NSData`, a mutable view as its own `NSMutableData` copied back on return and a `DataRef` as a retained `PolyGlueObjcData`, proven by the `Retoucher` of `examples/apple/objc/timeline`, and a block passed as a callback receives them the same way, proven by its `Tint` callback. A synchronous Kotlin or Java implementation borrows each view for its call through a loan the runtime revokes when the call returns, retains a `DataRef` it receives and transfers a new reference for one it returns, proven by the `Retoucher` of `examples/shelter` on the desktop JVM and Android and of `examples/java`. A Kotlin or Java lambda passed as a callback receives buffers the same way, proven by the `Tint` callback of both samples. JS/TS passes a `PolyGlueData` to `DataView`, `MutableDataView` and `DataRef` parameters of synchronous native operations and adopts a returned `DataRef`. A `PolyGlueData` owns one `DataRef` in the process runtime, whose bytes live in linear memory and never in the JavaScript heap, the glue leases a view of it for one call, and the garbage collector or an idempotent `release()` releases it. `examples/wasm/advanced` checks reads, in-place writes, kept slices, zero-filled results and stale handles with exact copy counts. Dart, Python and C# call operations with buffers in synchronous calls. A C# implementation also receives them: the generated glue lends each view with `polyglue_data_lend` and revokes it with `polyglue_data_revoke` when the call returns, so the `PolyGlueData` the implementation sees reports `StaleHandle` after its call, even through an owner it derived. Revoking waits for access in progress on other threads, and the lending owner cannot be released without revoking it. `tests/native/data-ref.c` and `tests/native/data-loan.cpp` check the loan, and `examples/csharp` checks a C# auditor that reads, writes, keeps and returns buffers C++ lends it. C# also passes a `DataRef` inside records, optionals, lists and results in both directions, and the glue releases every owner a C# implementation transferred in its result after the caller retained what it keeps, which `examples/csharp` proves by writing to a buffer that C# owns alone again. Python async operations take and return a `DataRef` in both directions, checked by `Gallery.develop` and `Courier.develop` in `examples/python`. Dart Native async operations take and return a `DataRef` in both directions, checked by `Darkroom.develop` and the `Lab` service in `examples/dart/buffers`. A `DataRef` inside a JavaScript record, optional, list or `Result` crosses in both directions through the call's exchange, which a caller uses to lend and adopt and an implementation to retain and transfer, proven by `Darkroom.frame`, `Darkroom.bundle` and `Darkroom.pick` in `examples/wasm/advanced`. JavaScript async operations take and return a `DataRef` in both directions, checked by `Lab.develop` and `PostOffice.develop` in `examples/wasm/tasks`. A `DataRef` field of a record reaches Swift and Objective-C implementations, closures and blocks, which retain it, and the record they return lends its `DataRef` until the caller retains it, checked by `Timeline.frame` in both Apple timelines. A `DataRef` field of a record reaches Kotlin and Java implementations and lambdas, which retain it, and the record they return transfers its `DataRef`, which the JNI glue releases after the caller retains it, checked by `Shelter.frame` in `examples/shelter` and `Darkroom.frame` in `examples/java`. Swift and Objective-C async operations take and return a `DataRef` in both directions, checked by `Planner.develop` and `Retoucher.develop` in `examples/apple/timeline` and by `Timeline.develop` and `Retoucher.develop` in `examples/apple/objc/timeline`. Kotlin and Java async operations take and return a `DataRef` in both directions, and the JNI async glue retains a result for the JVM caller and releases the owner an async JVM implementation transferred once the completion retained it, checked by `Clinic.develop` and `Groomer.rinse` in `examples/shelter` and by `Bank.develop` and `Clock.develop` in `examples/java`. C# async operations take and return a `DataRef` in both directions, and the async glue releases the owner an async C# implementation transferred once the completion retained it. C and C++ async operations also pass `DataRef` values inside records, optionals, lists, maps, results and variants: the start retains every owner in place until execution ends, and a completed value holds its own until it is taken, checked by `Loader.keep` and `Loader.stack` in `examples/native-data-values`. Every other target passes them too in both directions, and each managed glue releases the owners an async managed implementation transferred inside its result once the completion retained them, which every managed sample proves by writing the photo its implementation returned as the only owner left, checked by `Retoucher.mount` and `album` in both Apple timelines, `Groomer.mount` and `Clinic.album` in `examples/shelter`, `Clock.mount` and `Bank.album` in `examples/java`, `Lab.mount` and `Darkroom.album` in `examples/dart/buffers`, `Lab.mount` and `PostOffice.album` in `examples/wasm/tasks`, `Courier.mount` and `Gallery.album` in `examples/python` and `Exchange.mount` and `Ticker.album` in `examples/csharp`.

Status (Dart buffers): `DataView`, `MutableDataView` and `DataRef` map to the support package's `PolyGlueData`, which owns one shared buffer reference with a native finalizer and an optional `release()`. A Dart caller lends its owner token in synchronous calls, the glue opens a scoped read or write lease for each view, and a returned `DataRef` is adopted without a copy. A Dart implementation borrows each view through a loan the runtime revokes when its call returns, retains a `DataRef` it receives and transfers a new reference for one it returns, proven by the `Retoucher` of `examples/dart/buffers`. A Dart function passed as a callback receives buffers the same way, proven by the `Tint` callback of `examples/dart/buffers`. Async operations take and return a `DataRef` in both directions. A `DataRef` inside a record, an optional, a list or a `Result` crosses in both directions through the call's exchange, which a caller uses to lend and adopt and an implementation to retain and transfer, proven by `Darkroom.frame`, `Darkroom.bundle` and `Darkroom.pick` in `examples/dart/buffers`. In Dart Web, `PolyGlueData` wraps the JavaScript `PolyGlueData` of the generated bundle, so a buffer crosses in both directions without a copy and the JavaScript collector releases its reference.

Status (Python buffers): `DataView`, `MutableDataView` and `DataRef` map to `polyglue_support.data.PolyGlueData`, which owns one shared buffer reference that the collector or `release()` releases. A Python caller lends its owner token in synchronous calls, the extension opens a scoped read or write lease for each view around the native call, and a returned `DataRef` is adopted without a copy. `copy()`, `to_bytes()` and `write()` are explicit copies the runtime counts, and a write needs the only owner. A Python implementation borrows each view through a loan the runtime revokes when its call returns, so a later use fails with `STALE_HANDLE`, retains a `DataRef` it receives and transfers a new reference for one it returns, proven by the `Retoucher` of `examples/python`, and a Python function passed as a callback receives them the same way, proven by its `Tint` callback. Async operations take and return a `DataRef` in both directions. A `DataRef` inside a record, an optional, a list or a `Result` crosses in both directions with the same ownership as the call that carries it, proven by `Darkroom.frame`, `Darkroom.bundle` and `Darkroom.pick` in `examples/python`.

Status (C# buffers): `DataView`, `MutableDataView` and `DataRef` map to `PolyGlue.PolyGlueData`, a public `IDisposable` over a `SafeHandle` that owns one shared buffer reference, which the finalizer or `Dispose()` releases. A C# caller lends its owner token in synchronous calls under a `DangerousAddRef` lease, the glue opens a scoped read or write lease for each view around the native call, and a returned `DataRef` is adopted without a copy. `Copy()`, `ToArray()` and `Write()` are explicit copies the runtime counts, and a write needs the only owner. A C# delegate passed as a callback receives buffers the same way, checked by the `Tint` callback of `examples/csharp` in the C# workflow.

### 12.4 Borrow scopes and aliasing

A borrow carries scope identity, storage identity, a checked range, permission and a lease that pins the owner.

- Range, mutability, typed alignment, host accessibility and overlap with active borrows are validated. Overlapping reads coexist. An overlapping write excludes all other leases. Overlap uses allocation identity across slices, never wrapper addresses. Untracked external aliases are excluded only by the trusted owner's contract.
- Access holds the lease throughout use. A check followed by a reusable raw pointer is not safe. Managed safe APIs never hand out unrevocable views such as ByteBuffer, memoryview, Uint8List, UnsafeRawBufferPointer or TypedArray. A named unsafe escape documents its obligations and never counts as safe support.
- Trusted C and C++ access is limited to the synchronous scope, and copied raw pointers cannot be revoked.
- Scope close revokes new access atomically and drains active access before storage is freed or mutated, never waiting on its own lease. `polyglue_data_revoke` from inside a read or write of the same storage, on the thread that reads or writes, changes nothing and fails with `REENTRANT_WAIT`.
- MutableDataView writes are immediate and never rolled back on failure or cancellation. Callers needing atomic updates work on a copy.

```mermaid
flowchart TD
    A["Owner holds storage"] --> B{"Borrow or DataRef?"}
    B -->|Borrow| C["Acquire read or exclusive write lease"]
    C --> D{"Scope, range and alias rules valid?"}
    D -->|No| X["Release lease and report error"]
    D -->|Yes| E["Provider uses the same memory during the call"]
    E --> F["End lease and invalidate view on every return path"]
    B -->|DataRef| H["Retain actual owner"]
    H --> I["Keep or return across async"]
    I --> K{"Last owner and lease ended?"}
    K -->|No| L["Storage stays valid"]
    K -->|Yes| M["Matching deleter runs once on its domain"]
    H -->|Explicit conversion to bytes| N["Independent copy"]
```

### 12.5 DataRef storage and retirement

A DataRef control record holds storage identity, capacity, range, allocator and deleter, owner or host attachment, memory domain, alignment and mutability.

- Slices keep the same owner with an overflow-checked subrange. Empty views never dereference null, but zero-length owners and accesses still need live metadata, permission and a lease.
- A read-only wrapper does not stop the original owner from mutating, so sharing needs immutable storage, exclusive transfer or an explicit synchronized contract. An explicit no-copy request never gets a hidden copy.
- Writes need explicit mutable capability and proven exclusivity, exposed only as a synchronous MutableDataView. There is no mutable async borrow.
- Retained native storage never reallocates. A vector or string move avoids copying only when representation and allocator allow it.
- DataRef holds bytes. Typed interpretation states its byte order.

| Helper | Contract |
| --- | --- |
| allocate(size) | Zero-initialized. No uninitialized safe allocation |
| copyFrom(bytes) | Snapshot |
| adoptOwned(storage, deleter, owner) | Trusted, initialized contents with provenance. Transfers only on success |
| slice(offset, length) | Same owner, checked range |
| retain, release | Independent owning right |
| withReadAccess, withWriteAccess | Scoped leased access |

Any future unsafe allocation must block reads until all bytes are initialized. Unsafe native access needs caller-guaranteed bounds and lifetime and never disables ownership checks.

| State | Meaning |
| --- | --- |
| Alive | New owners and leases allowed under admission |
| Retiring | Last strong owner gone or admission revoked. No resurrection. Leases protected |
| Releasing | One cleanup owner claimed the deleter and code lease. A rejected release waits here with a retryable reason |
| Released | Cleanup acknowledged |

- Weak upgrade pins only an Alive resource with a live strong count. A last release racing with access waits for the last lease.
- Weakening a service reference names the implementation its slot holds at that moment, created first when the IDL names one, so a later set or clear never moves the weak reference, and an empty slot fails like a call through it.
- A closing host's resource keeps inert wrappers with access revoked. A destroyed host can make cleanup irrecoverable, reported distinctly, never as Released. Native memory with an independent deleter may survive.
- Library code, function tables, deleters and trampolines stay leased through every dependent owner and execution. No unload while dependent code can run. External forced unload is unsupported.

### 12.6 Memory domains and zero-copy

| Domain | Behavior |
| --- | --- |
| Native memory in one process | Shared DataRef with proven owner, alignment and lease |
| Movable managed heap | Explicit copy or bounded pin or exporter. No permanent pin |
| Java direct buffer, Foundation data | Shared only with the real backing owner |
| Dart FFI, .NET unmanaged, Python exporter | Shared only with the true owner and its lifetime |
| WASM linear memory | Same instance, valid range and generation |
| JS heap, other instances, processes | Explicit copy or separately approved transport |
| Camera, GPU, device memory | Explicit adapter with synchronization and owner release |

Zero-copy means zero payload-byte copies on a specified path, not zero allocations or wrappers. Unsupported zero-copy is a typed capability failure. Ordinary bytes and collections keep value semantics. A JS typed array is never shared with WASM implicitly.

**JavaScript through the WASM core.** Plain JS and TS values need no WASM instance, and the core may load only at explicit initialization. Every interoperability capability, including references, registry, DataRef and controls, uses the one selected WASM core, even between two JavaScript sides. There is no second JS resource table, refcount or lifecycle. DataRef defaults to WASM storage, and copying from an ArrayBuffer is explicit. Detached, resized and cross-instance references are rejected.

### 12.7 Proxy identity and cycles

Provider identity belongs to the validated control record, never a language address, jobject, hashCode or JS equality, and survives crossings in both directions. A weak attachment-scoped proxy cache keyed by provider and interface view may be used. It never owns the provider, and losing concurrent creation releases its roots. Several wrappers may represent one provider. No proxy-of-proxy chains or unbounded rooting from repeated crossings. Entries are purged and the cache closes on detach.

A native reference held by a garbage-collected language is released when the collector finds its owner unreachable, so application code never has to release it. Kotlin and Java register every owned provider token with the support's own phantom references, because `java.lang.ref.Cleaner` needs Android API 33. One daemon thread waits on the reference queue and releases each token once. It starts with a registration and ends when no owner is left, because a running thread would keep the class loader of the app loaded. It watches the token words rather than the proxy, because every native call receives them as an argument, and a caller's exchange holds the references it lends until the call returns, so the collector never releases a reference during a call that uses it. Dart attaches every owned token to a `NativeFinalizer` that calls `polyglue_dart_owner_finalize`, and the exchange holds lent owners until the call returns. Releasing a native object can run destructors that drop Dart implementations and post to their isolates, and the VM forbids every callback, a listener included, while a finalizer runs, so the finalizers of owners, streams, buffers and cancellation handles only queue their token for one process-wide releaser thread, started by the first finalizer, which releases each once after the finalizer returns. JS/TS registers every owned token with a `FinalizationRegistry`, so a cast that shares the token keeps it alive. Python releases in `__del__`, and C# in its `SafeHandle`. Swift and Objective-C release with ARC and C++ with `shared_ptr`. A collector release has no caller, so it reports no status. `release()` releases at once in Kotlin, Java, Dart, JS/TS and Python, and `Dispose()` in C#. It detaches the collector cleanup, a second call does nothing and a later call through the reference fails with `STALE_HANDLE`. A release on the collector's thread destroys a native object there, as when any other thread drops its last reference. A Dart provider's destroy only posts to its isolate, and a JVM provider's only drops its global reference on that attached thread. Python's context manager and C#'s `using` remain the scoped forms those languages define. Kotlin `PolyGlueData`, `CancellationSource` and `CancellationToken` follow the same model over one shared handle: the cleaner watches their owner words, `release()` is idempotent and detaches the cleanup, and a caller's exchange holds each data, token or record holding data it passes until the call returns, because the call receives only a copy of the words. A lent token that a Kotlin implementation receives is never registered. Releasing a cancellation source never cancels. The native release of data and cancellation tickets is safe on the cleaner thread: it removes the ticket under the runtime lock and runs a data deleter or discards an observer notification only after the lock is released.

Reference counting cannot collect cross-language cycles, such as a provider retaining a callback that retains it. Control records avoid owning back-edges. Application relationships use explicit cancel, unregister or dispose with a documented owner. Strong references are never broken silently, and there is no cycle collector.

### 12.8 Resource limits and accounting

ResourceLimits is a typed context option with snake_case keys whose finite defaults live in the configuration schema (section 6). Optional aggregate limits are unset by default. Explicit limits are positive integers within the platform size range, with no magic zero.

| Optional limit key | Accounting |
| --- | --- |
| max_context_owned_bytes | The bytes of each DataRef storage once, not its slices, retained owners or lent memory |
| max_context_temporary_bytes | The bytes of the live value buffers |
| max_stream_queued_bytes | The items that wait in one stream until the consumer takes them |
| max_attachment_queued_bytes | The arguments of the async operations of one attachment until their execution ends |
| max_context_operations | Operations until execution and completion drain |
| max_attachment_roots | The live providers of one attachment, including pending release |
| max_context_access_leases | Pinned calls, leases and the reads and writes of a DataRef |

- The per-invocation conversion limit counts all charged temporaries cumulatively. The temporary-bytes limit tracks outstanding reservations.
- Reserve atomically before allocating, retaining or posting. Roll back on failure, transfer to the real owner on commit and release when use ends, without double counting.
- Reserve the size of the allocation, not the length in use. Adopted external storage is charged its full size. The control records of each object have a fixed size, so the limits on live objects bound them.
- An envelope counts the bytes of its own allocation. A shared buffer it names counts once as owned, and queueing it adds no bytes.
- Queue budgets never bypass context budgets. Exhaustion is a typed error or backpressure, never a drop. A completion result is never refused, because its operation already has a place. Limits never bypass overflow checks.
- Counters are overflow-checked and thread-safe.

Limits are protective accounting, not a process memory guarantee.

Status: `polyglue_context_open` takes `polyglue_context_options` with an optional positive limit on the live providers, operations, cancellation sources, value buffers, context references, attachments, streams and data owners of the context, where an unset limit leaves the kind unbounded and a set limit of zero is rejected. Each kind is reserved atomically before its object is published, a refused creation returns `RESOURCE_EXHAUSTED` without side effects, and releasing an object returns its place, proven by a threaded native test under the sanitizers. `polyglue_context_counts_read` reads the live count of each kind, and the Flutter audio test uses it to prove that every C++, platform and Dart provider of the shared slot returns to its baseline. The same options take the limits `ownedBytes`, `temporaryBytes` and `accessLeases` of the context, `attachmentRoots` and `attachmentQueuedBytes` of each attachment and `streamQueuedBytes` of each stream. Bytes are reserved before the allocation or the post. An offer that finds no space for its bytes returns `NOT_READY` and the producer watch fires once the item fits, while an item larger than the limit fails with `RESOURCE_EXHAUSTED`. `polyglue_context_counts_read` also reads the owned, temporary and queued bytes and the accesses in use. `tests/native/context-budgets.cpp` proves exact limits, refusals without side effects and the return to the baseline, with threads and under the sanitizers.

**Quiescence.** Shutdown is quiescent when no admitted or starting execution, prepared capture, materializer, notification, mandatory release or rollback remains. Inert metadata and independent native owners may remain and are reported separately. Admission is blocked first. Quiescence is tested through an atomic predicate on counter transitions, never by polling. Unrelated attachments and application threads are not awaited.

### 12.9 Race invariants and diagnostics

| Competing actions | Invariant |
| --- | --- |
| Retain and last release, weak promotion and retirement | Owner acquired first, or typed rejection or absence |
| Slice and dispose, read and overlapping write | Owner and lease acquired atomically |
| Clone and context close | Owner published or rejected |
| Callback admission and revoke | Execution pinned or rejected before entry |
| Completion, cancellation, materialization | One provider outcome, one consumer commitment, execution drained |
| Prepared start and close, Opening and parent close | One admission or tracked rollback |
| Service set and provider detach | No call reaches a detached provider. A detached host clears only its own slots |
| Transfer claim, abandon and detach | One claim or release |
| Unload and pending release | Code lease outlives cleanup |

Optional bounded diagnostics come from the runtime with no tracing dependency. Events carry context, attachment, executor, operation and invocation IDs, transition, status, monotonic duration and counters. Correlation IDs are runtime-generated and propagated explicitly, never derived from thread IDs or handles. Tracing is off by default, while conformance counters stay available. Logging follows section 6. Sinks run outside locks, never block release paths and count dropped events. Values, bodies, headers, tokens, pointers and secrets are never emitted. Diagnostics grant no authority.

Status: `polyglue_context_counts_read` reports the live providers, operations, cancellations, values, references, attachments, streams and data of a context at any time. A context opened with `traceEnabled` set to 1 in its options also keeps a bounded log of 1024 events: context opened and closing, attachment opened and closing, provider created, async operation started, cancelling and completed with its status. Each event carries runtime-generated context, attachment and operation IDs, never a handle or a value, and monotonic nanoseconds since the context opened. A transition records itself only when the log is free and has room, so it never waits, and `polyglue_context_trace_read` moves the oldest events out after it leaves the runtime lock and reports how many were dropped since the last read. Tracing is off by default, and the process runtime's own context does not trace. `tests/native/context-trace.cpp` proves the order, the IDs, the bound and the dropped count under ASan, UBSan and TSan.

### 12.10 Memory test evidence

- Each allocation, root, pin, export, dispatch, conversion and publication has a tested failure path. Construction unwinds only initialized values in reverse order, keeps the original failure and leaves outputs empty.
- Counters for handles, roots, bytes, leases, envelopes, pending releases and subscriptions return to baseline after cooperative shutdown.
- Cases include empty and large buffers, invalid lengths, overflow, slices, misalignment, concurrent release, source destruction under a live DataRef, use after scope, double release, aliasing, borrow conflicts, allocator matching, affine deleters, reentrancy, nested calls, duplicate runtimes, stale handles, refcount overflow, weak references, shutdown races, failed reservations, adopted capacity and long churn.
- Allocation failure is injected at construction boundaries. Finalizer tests are separate from explicit disposal.
- Counter balance is not memory safety. Use ASan, LSan, UBSan, TSan, CheckJNI, Python debug builds, .NET GC stress, Swift strict concurrency, Dart isolate restart and browser WASM tests where applicable, and record blocked toolchains.

## 13. Async, callbacks, streams and threads

### 13.1 Async operations

```text
interface HttpClient {
    async request(input: HttpRequest): HttpResponse;
}
```

`async` declares a potentially pending operation, mapped to each target's Future, Task, Promise or suspend function. Awaiting does not create a thread. The IDL has no Future syntax.

```cpp
auto response = co_await client->request(request);
```

```kotlin
val response = client.request(request)
```

```swift
let response = try await client.request(input: request)
```

```csharp
var response = await client.RequestAsync(request);
```

Async methods and async callbacks share one core operation state machine. Host futures, tasks, coroutines and completion blocks are thin adapters, plus a minimal C++20 awaitable and C completion handles. Host-native cancellation bridges to the same source and observer authority. No fake async and no implicit worker pool.

Status: Dart implements async operations. Native code may start one from any thread, the Dart support queues it with its arguments in call words and wakes the isolate through its listener, and the isolate runs the Dart method on its event loop and completes the operation when the `Future` finishes. A caller's cancellation before the isolate starts the method fails it with `CANCELLED` without running Dart, and a running Dart method always finishes. `examples/courier` checks results, records, a synchronous call during the native call, reported and unexpected failures and many queued operations.

Status: Objective-C generates async operations with a completion block as the last argument and `NS_SWIFT_ASYNC_NAME`, so Swift imports them as async functions. The block receives the result or an `NSError` exactly once on a global queue. An Objective-C implementation receives the same block, and a block released without a call fails the operation with `PolyGlueStatusProviderFailed`. Each async method also has a `start` companion that cancels the call, described with cancellation below and proven by `examples/apple/objc/tasks` and `examples/apple/objc/downloads`. Async operations also take and return callbacks and values that hold interfaces or callbacks, checked by `examples/apple/objc/tasks` and `examples/apple/objc/timeline`.

Status: JS/TS generates async operations as promises in both directions, and no call blocks the event loop. A JavaScript caller starts the operation, native code publishes its token and signals readiness when it retires the operation's notification, and the promise settles in a microtask after the result is taken. A JavaScript implementation receives the completion and execution with its arguments, is not called when its caller already cancelled, and settles the completion exactly once: a `PolyGlueError` keeps its terminal status, an `AbortError` becomes cancelled and any other failure or a result of the wrong type becomes provider failed. Interfaces passed to an async call stay lent until its promise settles. A declared `CancellationToken` is an `AbortSignal` in both directions: aborting requests cancellation of a native source that the call releases when it settles, an async call starts through the observing entry so a token already cancelled fails before the implementation runs, and a JavaScript implementation receives an `AbortSignal` observed until its call or promise settles. A result of the wrong type from a JavaScript implementation fails it as provider failed. Every async method of a call-only interface and every static async operation without a declared token also has a `start` companion that returns a frozen `PolyGlueAsyncCall` with the promise and a `cancel()` that calls `polyglue_async_cancel`. The promise still settles exactly once, and a cancel after it settled does nothing. An interface JavaScript implements has no companion, and a declared name that matches one is rejected.

Status (nested references): every target passes interface references inside the lists, records, optionals, maps, results and variants of async arguments and results. The start captures each argument and retains in place every reference it names, counting them, and the arguments' destroy releases them when execution ends, while a retain that fails releases exactly the ones it retained and every earlier argument. A completed value retains its references the same way and holds them until the caller takes it and gets its own owned copy. `examples/native-async-references` proves it under the sanitizers, including a C caller that releases its agent before the provider answers. Swift passes them in both directions, checked by `Planner.seat` and a Swift `Attendee.greet` that C++ awaits in `examples/apple/timeline`. Kotlin passes them in both directions, checked by `Clinic.leash` and a Kotlin `Groomer.tag` that C++ awaits in `examples/shelter`, and its JNI delivery copies a nested result into its owned form so Kotlin adopts references of its own. Java passes them in both directions, checked by `Bank.seat` and a Java `Clock.assign` that C++ awaits in `examples/java`. Objective-C passes them in both directions, checked by `Timeline.seat` and an Objective-C `Retoucher.greet` that C++ awaits in `examples/apple/objc/timeline`. Dart passes them in both directions, checked by `Pump.pick` and a Dart `Feeder.adopt` that C++ awaits on a worker thread in `examples/dart/inheritance`, and its delivery also copies a nested result into its owned form. JS/TS passes them in both directions, checked by `PostOffice.greet` and a JavaScript `Lab.welcome` that C++ reads once it completes in `examples/wasm/tasks`, with the same owned copy in the WASM take. Python passes them in both directions, checked by `Gallery.rack` and a Python `Courier.stock` that C++ awaits in `examples/python`. C# passes them in both directions, checked by `Ticker.seat` and a C# `Exchange.staff` that C++ awaits in `examples/csharp`. The other targets reject these operations with `NATIVE_UNSUPPORTED` until each one proves them.

Status (Python): Python calls async operations as `async def` methods on a running asyncio event loop. The call starts the native operation without the interpreter lock and watches it, and the thread that retires the operation decodes the result under the interpreter lock and settles the call's future through `call_soon_threadsafe`, so no thread waits for the result. The native operation observes a declared `CancellationToken` argument by itself, and a cancelled task cancels the operation and raises `asyncio.CancelledError` at once, so either one ends the call. Caller cancellation does not prove the provider stopped, and a later completion is dropped. A failure raises `PolyGlueError` with its status and message. `examples/python` proves results completed at once and on a later call, interface results, failures and both kinds of cancellation. A Python implementation implements async operations with `async def` methods and is set inside a running event loop, which runs its coroutines. Native code may start one from any thread: the provider entry decodes the arguments under the interpreter lock, hands Python a job that owns the completion and the execution, and schedules the coroutine with `call_soon_threadsafe`. The task's outcome finishes the job without the interpreter lock, a job the caller already cancelled is finished with `CANCELLED` before its coroutine starts, and a job Python drops unfinished, such as one whose event loop closed, fails with `HOST_LOST`. Only a `PolyGlueError` carries a status to native code, and every other exception is `PROVIDER_FAILED`. A named `@python.implementation` with async operations or streams is created by the first call from a thread that runs an event loop, which then runs its coroutines, and a creation on a thread without one fails with `NOT_READY` and leaves the slot empty for a later call.

### 13.2 Operation lifecycle

An accepted operation has exactly one caller-visible terminal outcome: success, failure or cancellation. Synchronous runtime failures use the target's error mechanism and never unwind across C. A start that fails delivers no completion. Acceptance is irrevocable, so later provider rejection, scheduler failure or conversion failure is delivered as a completion, even inline. Cancellation is cooperative and never proves running work stopped.

- **Capture.** Values are snapshotted and capability leaves retained before the prepared owner is published, with its budget reserved. No mutable source alias survives capture, and shared capabilities stay references.
- **Domains.** The caller's domain builds an owning canonical snapshot. Provider host values are built only after entry on the provider's executor, and a failure there is one typed terminal failure that never invokes the provider.
- **Accepted start.** Provider selection, including service slot resolution, pinning, reservations and attachment checks happen atomically at accepted start (section 11). Preparing a cold awaitable never selects a provider or enters foreign code.
- **Rejection.** Failure before acceptance rolls back owners and returns rejection. Scheduler rejection after acceptance is a terminal failure.
- **Reentrancy.** No core lock is held across conversion, entry or enqueue. User converters, schedulers and destructors are treated as reentrant.
- **Inline completion.** Completion state is initialized and start resources retained before provider entry. An accepted call returns its operation owner even when already terminal.
- **Late results.** Late or duplicate completions are consumed and released without calling the consumer.
- **Transferred results.** A managed implementation transfers new owners for the references and `DataRef` values in its result, and the completion adopts them instead of retaining others. Nothing else holds them when the caller resumes, so a `DataRef` the implementation kept is writable again at once.

| Host | Capture point |
| --- | --- |
| C and C++ futures, Java, Objective-C, Dart, C#, JS and TS | During the public call. C++ coroutines use an eager wrapper or by-value parameters, never references in a lazy frame |
| Swift async, Kotlin suspend | When the async body is entered, before suspension |
| Python | When the coroutine of the `async def` method starts, at its first await or when its task first runs |

- A Python consumer method is an ordinary `async def` method, so `asyncio.create_task`, `asyncio.gather` and `asyncio.TaskGroup` accept its coroutine. The call alone captures nothing and starts nothing, and a coroutine that is closed before it starts holds no native owner. Code that changes a mutable argument between the call and the start of the coroutine passes a copy. Providers are `async def`.
- Mutable inputs need synchronization during capture. A lazy primitive is never turned into a blocking start.

**Prepared operations.** A prepared operation is a real owner registered with its consumer attachment, with budgets reserved and release domains recorded. Its states Prepared, Starting, Accepted, Revoked and Rejected are monotonic. The first start claims it atomically. Disposal, a context close or the close of the provider's attachment revokes the start right and releases captures, and a race with close either publishes a tracked owner or unwinds before the drain ends. A start after revocation fails with `CLOSED_CONTEXT` or `CLOSED_ATTACHMENT`, which names the close that revoked it.

**Accepted state** has four independent dimensions.

| Dimension | States |
| --- | --- |
| Provider outcome | Pending, success, failure, canceled |
| Execution | Not entered, running, ended |
| Consumer delivery | Pending, materializing, committed, revoked |
| Cleanup | Pending, drained, irrecoverable |

1. The provider claims its outcome once, encoding the payload on its own domain. Canonical conversion failure is a provider-side failure.
2. The runtime moves the canonical owner into a reserved delivery envelope.
3. On the consumer executor the adapter validates the generation, claims materialization and builds the public value outside locks. Failure here is a consumer-side failure even after provider success.
4. Commit happens under the operation gate. Notification happens once, outside it, on the reserved path.

- Cancellation before commit wins and revokes materialization. After commit it cannot replace the result but may still request provider stop.
- Host-native Task cancellation maps into the same gate and reclaims the payload.
- Host loss after commit records an undelivered outcome and never calls the dead host.
- A failed enqueue on a live host uses the reserved path or reports pending delivery and keeps resources. No awaiter is stranded and no completion runs on an arbitrary thread.
- Execution end and release drain are independent of both outcomes.

```mermaid
flowchart TD
    A["Consumer calls async method"] --> B["Capture arguments and reserve"]
    B --> C{"Start accepted?"}
    C -->|No| X["Roll back, return rejection without completion"]
    C -->|Yes| D["Return operation, dispatch or run provider"]
    D --> E["Provider claims outcome once"]
    E -->|Late or duplicate| H["Release payload silently"]
    E --> F["Materialize on consumer executor"]
    F --> G{"Cancelled before commit?"}
    G -->|Yes| K["Deliver cancellation"]
    G -->|No| I["Commit and notify once"]
    D --> J["Execution ends"]
    J --> L["Drain and release owners on their domains"]
```

### 13.3 Cancellation

CancellationSource owns the right to request sticky one-way cancellation. CancellationToken is a copyable owning observe capability that cannot cancel. The source is a runtime helper, not an IDL type.

- Disposing a source does not cancel. Tokens keep observation state alive. Cancel-on-dispose is an explicit application helper.
- Operation cancellation affects only that operation. A shared token may notify several operations, and cancelling one operation never signals the token.
- Adapting .NET CancellationToken or JS AbortSignal grants no cancel authority.
- Passing a token grants no authority and implies no observation. The provider or start adapter chooses to observe.
- Registration and state check are atomic, so no request is lost. An already-canceled observed token prevents business entry, as a typed rejection before acceptance or the cancellation protocol after.
- Observer removal blocks new entry and drains admitted observer work before the context is freed. Callbacks never run under the token lock. There is no second cancellation scheduler.
- Cancellation never frees resources still in use and implies no rollback or execution end.
- A provider learns that its caller cancelled by polling `polyglue_async_execution_cancelled`, or once through `polyglue_async_execution_watch`. The watch runs outside the runtime lock when the caller cancels the operation, a token the operation observes is requested or the context closes, at once when the stop already happened, and never starts after the execution ends, which drops it unrun. It stays armed when the consumer releases the operation or takes its result first, because the execution still runs. A consumer notification of the same stop runs before it. An execution that ends on another thread while the watch runs returns at once, and the arguments, the provider and the drain of its attachment and context wait until the watch returned.
- An accepted request notifies every observer of the token once, on the requesting thread, even when one of them closes the context. A close without a request never notifies the observers of a token.

A blocking synchronous method has no operation handle. It uses an explicit timeout or a declared token, never a fabricated Future.cancel. Cancellation may be requested from another permitted thread without waiting. Thread termination is never a release strategy.

Status: Swift maps a declared `CancellationToken` to `PolyGlueCancellationToken`, which only observes, and `PolyGlueCancellationSource` owns the right to cancel. A Swift async call is cancelled with its task, a Swift implementation runs in a task that the caller's cancellation cancels, the declared token reaches the provider, and `PolyGlueCancellationSource.withTaskCancellation` maps the current task's cancellation onto a token. In Java and Kotlin a declared token of an async operation also cancels the call, which observes a source of its own that the declared token requests. In Python the native operation observes the declared token directly. The implementation can see the declared token cancelled and complete before that request arrives, so the call reads the declared token again when it completes, and a success that lost to the cancellation ends with `Cancelled`.

```mermaid
flowchart TD
    A["Caller owns source and token"] --> B["Pass token to async method"]
    B --> C["Observer registers and checks atomically"]
    C --> D{"Already cancelled?"}
    D -->|Yes| E["Reject or complete cancelled per acceptance"]
    D -->|No| F["Provider starts work"]
    A -->|Source owner cancels| G["Signal once"]
    G --> H["Notify observers outside locks"]
    H --> I["Cancel observing operations only"]
    F --> J["Provider finishes or cooperates"]
    I --> J
    J --> K["Remove observer, drain execution, release owners"]
```

Status (Objective-C): a declared `CancellationToken` is a `PolyGlueObjcCancellationToken`, a `PolyGlueObjcCancellationSource` owns cancel authority, and an implementation receives its own retained token. An Objective-C implementation of an async operation sees cancellation only through a declared token, because a completion block has no way to report it. Every async method of a call-only class has a `start` companion that returns a `PolyGlueObjcAsyncCall`, which cancels only that operation through `polyglue_async_cancel` while the completion still runs exactly once. The C completion helper exposes the operation through `_start_completion_tracked`.

Status (Kotlin): a `CancellationToken` parameter maps to `polyglue.support.CancellationToken`, which observes without cancel authority, and `CancellationSource` owns the right to cancel. A Kotlin caller lends its token for the call, a Kotlin or Java implementation receives it lent and may retain it. In an async operation a Kotlin coroutine keeps the lent token until it ends, and a Java implementation owns its token, because a cancelled `CompletableFuture` ends the operation while the work behind it can still read the token. Suspend functions need no cancellable-start companion. A caller that cancels a running operation of a Kotlin or Java implementation cancels the job of its coroutine or the `CompletableFuture` it returned, through `polyglue_async_execution_watch`. A coroutine that runs out of its own `withTimeout` fails with `DEADLINE_EXCEEDED`, not with a cancellation.

Status (Dart): a `CancellationToken` parameter maps to `CancellationToken` from `polyglue_support`, which observes without cancel authority, and `CancellationSource` owns the right to cancel. Both hold their native handle with a `NativeFinalizer` and an idempotent `release()`, and a call copies the token into its words while the Dart parameter keeps it alive, so a sync call observes it and an async start retains it. A Dart implementation receives a token it owns: Dart Native retains the token native code lends, so the implementation observes it after the call returns, checked by `Nurse.triage` and `Nurse.watch` in `examples/dart/cancellation`, and Dart Web wraps the `AbortSignal` the JavaScript bundle passes, which follows the token until the call settles, checked by `Lantern.trim` in `examples/dart/web`.

Status (Python): a `CancellationToken` parameter maps to `polyglue_support.cancellation_token.CancellationToken`, which observes without cancel authority, and `polyglue_support.cancellation_source.CancellationSource` owns the right to cancel. Both release their native handle when the collector frees them, with an idempotent `release()`, through functions the app binary module exports over the C cancellation ABI. A Python caller lends its token for the call, and a Python implementation receives it lent and may `retain()` it.

### 13.4 Callbacks

```text
async callback Progress(received: int64, total: int64): void;

interface Downloader {
    async download(url: string, progress: Progress, cancellation: CancellationToken): DataRef;
}
```

- A plain callback is synchronous even when it returns void. It runs inline on an allowed domain, may use borrowed parameters during the call and never dispatches and waits.
- An async callback completes through the same contract as an async method, may dispatch to its owner and retains arguments until execution ends. Borrowed views are never queued.
- A synchronous callback is never turned into fire-and-forget work. A native thread that calls a Dart implementation or callback queues the call for the isolate and waits for its result, the pattern ffigen uses for blocking Objective-C blocks, so every return type and failure reaches the caller. The isolate thread itself calls inline and never waits on its own queue. That includes a thread the isolate is pinned to, such as the main thread of a Flutter app: while the thread runs no Dart code, or runs another isolate inside a native call, it enters the isolate for the call and then runs the previous one again, as ffigen does. A finalizer or a leaf call on that thread cannot run Dart code and fails with `INVALID_STATE`. While it waits for the result of a call to another isolate, it runs the synchronous calls queued to itself, so two isolates that call each other never wait forever. Async operations stay queued for its event loop, and an isolate that ended fails the call with `CLOSED_CONTEXT`. Code that holds the isolate inside a synchronous native call while that call waits for the same worker thread deadlocks, as it would with any thread-bound runtime.
- Failure goes to the invoker. The bridge never ignores or retries.
- In the example, the Kotlin provider may await each Dart progress completion to keep order without blocking the isolate.

| Annotation (section 8) | Meaning |
| --- | --- |
| `@ownership("scoped")` | Default. Invocable only during the enclosing operation |
| `@ownership("retained")` | Storable until the provider releases it |
| `@ownership("one-shot")` | At most one admission, scoped by default |

- Scoped admission uses runtime scope identity. It closes when a sync call returns, or when async provider execution ends rather than when the caller cancels. Copies never extend it. Escapes are rejected at generation and stale calls at run time.
- A failed one-shot is never retried. An owning once-only callback is a retained callable with its own atomic gate.
- A retained callback is not a subscription or registration. Optional callbacks follow the contained rules.
- Conversion roots the callback before posting and releases it after execution. Root count is not admission.

```mermaid
flowchart TD
    A["Consumer passes typed callback"] --> B["Provider holds it per lifetime"]
    B --> C["Provider invokes callback"]
    C --> D{"Synchronous or async?"}
    D -->|Synchronous| E{"Domain allowed and scope live?"}
    E -->|No| X["Typed failure before entry"]
    E -->|Yes| F["Run inline and return"]
    D -->|Async| G["Retain arguments, dispatch to owner"]
    G --> H["Owner revalidates, runs and completes"]
    F --> I["Provider receives result or error"]
    H --> I
    I --> J["Release callback when lifetime ends"]
```

Status (async arguments): async operations take callback arguments on every target. The start retains each one with `polyglue_provider_retain` like a reference argument and releases it when execution ends, so the provider may invoke a scoped callback from any thread until it completes and a later invocation fails as stale, and a retained one works while the provider holds its own reference. A Swift async operation takes its callbacks as `@escaping @Sendable` closures, because the operation outlives the call that starts it. An async JS/TS implementation holds a plain callback until its promise settles. An async operation also completes with a callback the caller owns and takes optional callbacks and values that hold callbacks on every target, and the start leases a one-shot callback from the owner it retains, so the provider may call it once until execution ends. A JavaScript implementation takes no one-shot callback in an async operation, because its execution ends when its dispatch returns and a lease cannot be retained. `Downloader.pacing`, `Downloader.name` and `Downloader.probe` in `examples/native-callbacks` check these positions under the sanitizers, and each managed sample checks them in both directions: `Clinic` and `Groomer` in `examples/shelter`, `Bank` and `Clock` in `examples/java`, `Gallery` and `Courier` in `examples/python`, `Ticker` and `Exchange` in `examples/csharp`, `Counter` and `Uploader` in `examples/apple/callbacks`, `Bakery` and `Batcher` in `examples/apple/objc/tasks`, and `PostOffice` and `Waiter` in `examples/wasm/tasks`. Dart takes them in both directions: a native worker thread that calls a Dart callback or implementation waits while the isolate runs it, proven by `Darkroom.weighRoll`, `Darkroom.measureAside`, `Darkroom.scaleBy`, `Darkroom.weighMaybe` and `Lab.weigh` in `examples/dart/buffers` and by `SignalBeacon.flash` in the shared journal checks on Dart Native and Dart Web. `Downloader.count` and `Downloader.hold` in `examples/native-callbacks` check both lifetimes under the sanitizers, and each managed sample checks both directions with a callback that native code calls from a worker thread and one that the managed implementation calls from its own thread or coroutine: `Clinic.walk` and `Groomer.stroll` in `examples/shelter`, `Bank.count` and `Clock.pace` in `examples/java`, `Gallery.sketch` and `Courier.track` in `examples/python`, `Ticker.settle` and `Exchange.track` in `examples/csharp`, `Counter.count` and `Uploader.push` in `examples/apple/callbacks`, `Bakery.proof` and `Batcher.knead` in `examples/apple/objc/tasks`, and `PostOffice.tally` and `Tracer.trace` in `examples/wasm/tasks`.

Status (callback signatures): C and C++ callbacks take and return interface references. A reference a callback receives is lent for the invocation like an operation argument, and a returned one is transferred to the caller. `Downloader.audit` and `Downloader.settle` in `examples/native-callbacks` check both under the sanitizers, and a C callback reads a lent receipt. Every managed target passes them too, checked in both directions by `Clinic.examine` in Kotlin, `Packer.reach` in Java, `Easel.lend` in Python, `Scheduler.inspect` in C#, `Downloader.audit` in Swift, `Bakery.inspect` in Objective-C, `PostOffice.inspect` in JS/TS and `Journal.inspect` in Dart Native and Dart Web, each with the matching call that returns a reference. A Python function may keep a reference it receives, like a Python implementation and like the other managed languages. Callbacks also take and return callbacks on every target. A callback a callback receives is a lease for that invocation, and one it returns belongs to its caller. Callback signatures that name each other in a cycle are rejected. `Downloader.survey` and `Downloader.brand` check both in C and C++ under ASan, UBSan and TSan, and a C callback calls the progress lease it receives. Each managed sample checks both directions: `Clinic.course` and `Groomer.coach` in Kotlin, `Packer.survey` and `Sorter.brand` in Java, `Easel.survey` and `Printer.brand` in Python, `Scheduler.survey` and `Exchange.brand` in C#, `Downloader.survey` and `Uploader.brand` in Swift, `Bakery.survey` and `Taster.brand` in Objective-C, `PostOffice.survey` and `Tracer.brand` in JS/TS, and `Journal.round` and `Ringer.tower` in Dart Native and Dart Web.

Status (returned callbacks): Synchronous operations return callbacks on every target. The caller owns a returned callback like a retained argument: C receives an owned token that it calls and releases with `polyglue_provider_release`, and C++ receives the callback type, whose copies share the reference. `Downloader.pacer` in `examples/native-callbacks` checks both under ASan, UBSan and TSan. Every managed language calls a callback C++ returns after the call, and C++ calls one each managed implementation returns after the call and through a copy: `Clinic.pacer` and `Setup.paced` in Kotlin, `Packer.pacer` and `Sorter.tagger` in Java, `Easel.pacer` and `Studio.titled` in Python, `Scheduler.pacer` and `Ledger.titledWith` in C#, `Downloader.pacer` and `Uploader.tagger` in Swift, `Bakery.multiplier` and `Bakery.steppedWith` in Objective-C, `PostOffice.pacer` and `PostOffice.taggedWith` in JS/TS, and `Journal.pacer` and `Journal.chimedBy` in Dart Native and Dart Web. Async operations return callbacks too, and records, variants, lists, maps, optional values and `Result` values hold callbacks that their reader owns, on every target.

Status (optional callbacks): Synchronous operations take `optional<Callback>` parameters on every target. An absent callback crosses as an empty optional, and a present one takes the parameter's lifetime: native code leases a scoped one for the call and passes a retained one as it is, and every implementation reads it with that lifetime. `Downloader.maybe` and `Downloader.follow` in `examples/native-callbacks` check both under ASan, UBSan and TSan, a C caller passes an absent and a present callback, and each managed sample passes an absent and a present callback in both directions, with a retained one kept by a Swift implementation. Async operations take them as the async arguments status describes, and optional callbacks elsewhere follow the stored callbacks status.

Status (stored callbacks): records, lists, optional values and `Result` values hold callbacks on every target, in synchronous and async operations. A variant case holds a callback directly or inside an optional or a list, and a map value holds a callback, on every target. `Downloader.chart`, `Downloader.route`, `Downloader.chartLater`, `Downloader.board` and `Downloader.boards` in `examples/native-callbacks` check them under ASan, UBSan and TSan, and each managed sample checks them in both directions: `Stride` in `examples/shelter`, `Tag` in `examples/java` and `examples/apple/callbacks`, `Plaque` in `examples/python`, `Seal` in `examples/csharp`, `Glaze` in `examples/apple/objc/tasks`, `Mark` in `examples/wasm/tasks` and `Carillon` in `examples/dart/web` on Dart Native and Dart Web. Whoever reads such a value owns its callbacks: a caller adopts the callbacks of a result and lends its own for the call, and an implementation retains the callbacks it receives and transfers the ones it returns, so it may keep them past the call. A C++ record that holds a callback has no structural equality, and the managed records compare callbacks by identity. `examples/native-callbacks` checks every position under ASan, UBSan and TSan with a C caller that passes a task holding its own callback, and the shelter, Java ledger, Python atelier, C# ledger, Swift callbacks, Objective-C tasks, JavaScript tasks and Dart journal samples check each position in both directions.

Status: Dart generates callbacks as function types. A Dart function passed to native code is bound for the call with any lifetime and runs on its isolate, and a call from another thread waits while the isolate runs it. A Dart implementation receives a scoped or one-shot callback as a function borrowed for the call, which closes when it returns, and retains a retained one, whose native callback the collector releases with the function, checked by `Ringer.keep` and `Ringer.tryOnce` in `examples/dart/web` on native and Web. `examples/courier` checks scoped, retained, one-shot and stale functions and C++ lambdas passed to a Dart implementation.

Status: Kotlin generates a callback as a function type with the IDL name. A Kotlin lambda passed to native code is bound for the call, and native code may retain it. A Kotlin implementation receives a scoped or one-shot callback as a function over the call's lease, which fails with a stale handle after the call, and a retained callback as a function that keeps its reference until the collector frees it. `examples/meter` checks every lifetime in both directions, that a retained Kotlin lambda's JNI global reference is released once and that a retained C++ closure a Kotlin watcher drops is released by the collector.

Status: Swift generates a callback as a closure with the callback's signature. A scoped or one-shot closure is a plain non-escaping closure that Swift lends for the call and clears when it returns, so a late call fails with `.staleHandle`. A retained closure is `@escaping @Sendable` and its receiver may keep it. A Swift implementation receives a scoped or one-shot callback as a closure over the lent reference and a retained one as a closure that retains its reference. `examples/apple/callbacks` checks every lifetime in both directions.

Status: Objective-C generates a callback as a block type named after it that returns `NO`, or `nil` for an object result, and sets the error on failure. A block passed to native code is bound as a provider, and a block an Objective-C implementation receives calls through the lease of a scoped or one-shot callback, which fails after the call ends, or through its own retained owner.

Status: JS/TS generates a callback as a function type with the IDL name. A JavaScript function passed to native code is bound as a provider for the call, and native code may retain it. A JavaScript implementation receives a function whose lifetime follows the parameter: a scoped one is borrowed for the dispatch and fails as a stale handle after it, a one-shot one is borrowed the same way and answers only its first call, and a retained one keeps it until `release()` or garbage collection.

### 13.5 Streams

```text
interface Camera {
    async start(): void;
    async stop(): void;
    async frames(): Stream<CameraFrame>;
}
```

Streams map to Dart Stream, Kotlin Flow, Swift AsyncSequence, IAsyncEnumerable, Python async iterators, JS AsyncIterable and C and C++ subscriptions. They reuse ordinary ownership, admission, cancellation and callback delivery, adding only demand, a bounded queue, ordered publication, terminal transitions and separate stream and subscription lifetimes. No pub/sub engine, replay framework or event bus. Multicast and replay belong to the provider.

**Acquisition.** A stream handle is an owning capability, not an active subscription. Acquire, subscribe, request, deliver and terminate are separate operations.

- An async method returning `Stream<T>` yields an async result holding the stream, such as `Future<Stream<T>>`. The outer operation and subscription have separate lifetimes. An unclaimed stream is released.
- A synchronous `Stream<T>` return is legal only when acquisition can run synchronously.
- Each handle admits at most one successful subscription. A second attempt fails with a typed invalid-state error. A failed pre-admission subscribe keeps the right.
- Multi-subscriber sources return a fresh stream per call. Broadcast and replay are never inferred from host types.
- The bridge never starts upstream work before subscription. Providers document hot or cold behavior, initial values and replay. A hot source ending early keeps its terminal for the first subscriber.
- A dynamic proxy resolves when the stream method is called. Subscriptions stay with their original source when providers change. Rebinding is explicit.

| Option | Default | Override |
| --- | --- | --- |
| Pending capacity | 16 envelopes per subscription, including posted items | Positive bound, optional byte budget |
| Latest-frame | Off. Capacity 1 when selected | None |
| Concurrent delivery | One admitted delivery per subscription | None |
| Overflow | Lossless async backpressure, overproduction rejected | Explicit latest-frame replacement |
| Replay | None | Provider semantics only |

Latest-frame replaces the pending item and releases the displaced owner. A full queue pauses a lossless producer asynchronously or fails an invalid one, never drops silently or blocks an event loop.

**Demand.** `request(n)` takes a strictly positive uint64 with atomic checked addition.

- Zero, negative, noninteger or overflowing input fails unchanged. Terminal subscriptions return a lifecycle failure.
- Hosts with mandated semantics, such as Reactive Streams onError for nonpositive demand, translate locally and cancel. Unbounded host demand becomes a saturated adapter sentinel with finite replenishment.
- A lossless item reserves a demand credit and capacity before acceptance, consumes the credit at delivery and frees capacity when its envelope ends. Rejected offers roll back. Termination revokes remaining credit.
- Latest-frame may hold its preview without demand, but delivery needs demand. Terminal signals consume no demand.
- Concurrent request, enqueue and cancel have one documented linearization point.

**Termination.** A stream may end before its first item.

- Normal end stops offers, drains accepted items in order under demand, then completes once. A stream with queued items and no demand waits, and attachment close revokes it.
- Failure releases unadmitted items and delivers its error after admitted deliveries.
- Consumer cancellation revokes delivery, releases queued items and suppresses notifications. An entered callback finishes and stays tracked. Self-cancel never awaits itself.
- A producer can watch for the cancellation apart from demand, so an adapter that waits for its own source stops it as soon as the reader leaves.
- Closing the context cancels its streams. Queued items are released, each armed watch of either side runs once, and `offer` and `take` return `CANCELLED`. A watch of a stream that is already over runs at once, so no side waits for a change that never comes. The side that ends or cancels a stream drops its own watch unrun. An end, a cancel and a release need no allocation.
- Item conversion failure ends the subscription with one typed error. Invalid items are never skipped. With per-subscriber streams, it ends only that subscription.
- No duplicate terminal. Queued DataRefs are released when delivered, dropped or abandoned.

**Ownership.** Every stream adapter is an explicitly disposable source with a separate subscription control, added where the host type lacks one.

- Disposing a source wrapper releases its ticket. Another retained wrapper may still subscribe. The last release disposes an unclaimed source.
- An active subscription retains its source. Source-control close is a distinct authority that ends all subscriptions.
- Cancelling acquisition disposes the unclaimed source. Provider removal does not stop a fixed source.
- An ordinary interface such as BatterySubscription never gets an inferred cancel call on release. Its provider implements explicit control or unclaimed-result cleanup.

| Host | Explicit cleanup path |
| --- | --- |
| C and C++ | Source and subscription release or RAII, explicit cancel and drain |
| Java and Kotlin | Subscription cancel or collection cancellation with finally. Close uncollected sources |
| Objective-C and Swift | Explicit cancel or close. Breaking for await does not close every sequence |
| Python | aclose and async context management |
| Dart and Flutter | StreamSubscription.cancel and source dispose, even before listen |
| C# | DisposeAsync and explicit source disposal |
| JS and TS | Iterator return() and explicit dispose for unstarted iterators |

GC abandonment is best effort only.

```mermaid
flowchart TD
    A["Subscribe to owning stream"] --> B["Claim single-use right, retain source"]
    B --> C{"Active?"}
    C -->|No| Z["Drain admitted delivery and release"]
    C -->|Yes| D{"Demand available?"}
    D -->|No| E["Wait for demand, cancel or terminal"]
    E --> C
    D -->|Yes| F["Producer offers item"]
    F --> G{"Credit and capacity reserved?"}
    G -->|Yes| H["Deliver in order"]
    G -->|No| I["Pause producer or replace preview"]
    H --> C
    I --> C
    F -->|End| T["Drain accepted items, complete once"]
    F -->|Failure or cancel| U["Release pending items, terminal once"]
    T --> Z
    U --> Z
```

Status (Kotlin): a synchronous operation that returns `Stream<T>` returns a `Flow<T>` that subscribes when collected, requests one item at a time, suspends until the stream signals an event, cancels the producer when the collector stops early and throws a failed terminal status. A Kotlin implementation returns a `Flow<T>`, which the support collects on the default dispatcher and offers to a new native stream one item at a time, only when the subscriber has demand. A subscriber that cancels, or a source released unread, cancels the coroutine that collects the flow at once, also while the flow waits, through `polyglue_stream_producer_cancel_watch`. A flow that throws ends the stream with its status, and one that runs out of its own `withTimeout` ends it with `DEADLINE_EXCEEDED`. An async operation that returns a stream is a suspend function that returns a `Flow<T>`, and the caller adopts the source the operation completed with. Streams carry interface references and `DataRef` buffers in both directions, each item holding its own reference. A Kotlin implementation of an async operation returns a `Flow<T>` from its suspend function, and the completion hands the stream to the caller.

Status (Java): a synchronous operation that returns `Stream<T>` returns a `java.util.concurrent.Flow.Publisher<T>` that accepts one subscriber, requests from native code only what the subscriber asked for, delivers every signal from one drain at a time, cancels the producer when the subscriber cancels and reports a failed terminal status through `onError`. A Java implementation returns a `Flow.Publisher<T>`, which the support subscribes to once and asks for one item at a time, only after native code took the previous one, and a subscriber that cancels, or a source released unread, cancels that subscription at once, also while the publisher has nothing to offer. The support holds no lock while it calls the publisher, and a publisher that throws from `subscribe` fails the operation. An async operation that returns a stream completes its `CompletableFuture` with the publisher. Streams carry interface references and `DataRef` buffers in both directions, each item holding its own reference. A Java implementation of an async operation returns a `CompletableFuture` of a `Flow.Publisher<T>`, and the completion hands the stream to the caller.


Status: C and C++ generate streams. Their items also hold interface references and `DataRef` values inside records, optionals, lists, maps, results and variants: each item retains in place every owner its snapshot names and releases them when its event is cleared or the stream drops it, checked by `Press.pages` in `examples/native-data-values` and `Scout.teams` in `examples/native-async-references`. Kotlin and Java stream them too in both directions: the JNI glue copies a taken item into an owned value that retains its owners for the JVM reader, and an offered item is lent until the stream retained its own, checked by `Groomer.proofs` and `Clinic.prints` in `examples/shelter` and `Breeder.snapshots` and `Kennel.snapshots` in `examples/java`, whose producers prove by a write that no owner stays behind. Python copies a taken item the same way and lends an offered one, and C# retains a taken item in its decoder and lends an offered one, checked by `Potter.proofs` and `Kiln.prints` in `examples/python` and `Exchange.clippings` and `Ticker.prints` in `examples/csharp`. Dart Native and JavaScript copy a taken item the same way and lend an offered one, checked by `Walker.frames` and `Kennel.frames` in `examples/dart/streams` and `Feed.proofs` relayed through `Keeper.relayProofs` in `examples/wasm/advanced`. Swift and Objective-C convert a taken item while its event lives, retaining each owner for the reader, and lend an offered one, checked by `Feed.shots` and `Sensor.shots` in `examples/apple/streams` and `Retoucher.proofs` relayed through `Timeline.relayProofs` in `examples/apple/objc/timeline`. A C++ producer without a thread, as in WebAssembly, offers each item and calls `StreamProducer::watch` to offer again when the reader asks for more or cancels, because `send` would wait for demand that only the same thread can grant. JS/TS returns a stream as an `AsyncIterable` that subscribes once, keeps a window of demand, delivers in order, cancels the subscription when the loop ends early and releases an unclaimed source when it is garbage collected. A JavaScript implementation returns any `AsyncIterable`, pulled only after a subscriber asks, and an item that cannot be encoded ends the stream as provider failed. JavaScript stream items are scalars, enums, flags, uuids, text, bytes, lists, sets, maps, interface references and `DataRef` buffers, and optionals and records of the values, each copied out of its event. A taken reference or buffer is retained before its event is cleared and adopted by the reader, and an offered reference is lent until native code copies the item. Swift returns a stream as `PolyGlueStream`, an `AsyncSequence` read once that requests one item at a time, delivers in order, throws a failed stream's status and cancels the subscription when the reading task is cancelled. A Swift implementation returns its own `AsyncSequence` wrapped in `PolyGlueStream`, which a task feeds into a new native stream while waiting for demand, and that task is cancelled when the reader leaves. Swift streams carry interface references and `PolyGlueData` buffers in both directions, each item holding its own reference. A Swift implementation of an async operation returns its `PolyGlueStream<T>` from an `async` method, and the completion adopts the stream source. Dart Native returns a stream from a synchronous operation of a native implementation as a single-subscription `Stream`, which requests one item at a time while the listener is not paused, delivers in order on the isolate, throws a failed stream's status as `PolyGlueError`, cancels the subscription when the listener cancels and releases an unclaimed source through a native finalizer. A Dart implementation returns a Dart `Stream`, which the support listens to on the isolate, once the reader asks for the first item, pausing it after each item until native code accepts the item and waiting on the producer watch when the stream has no room. It cancels the Dart stream when the reader leaves, also while the Dart stream is idle, through `polyglue_stream_producer_cancel_watch`. Closing PolyGlue in an isolate ends both sides of its open streams with `CLOSED_CONTEXT`, and an isolate that ends without closing fails its running async operations and the streams it produces with the same status and stops the producers it reads, checked by `examples/dart/recovery`. A Dart stream of interface references or `DataRef` items retains each item before its event is cleared and hands Dart an owned reference. Dart also listens to a stream an async operation returns, as a `Future<Stream<T>>` whose delivery hands Dart the source. A Dart async implementation returns a `Future<Stream<T>>`, whose stream feeds a native stream whose source completes the operation. A Dart implementation also streams interface references, lent for each offer until native code copies the item, and `PolyGlueData` buffers. Dart Web streams cross through the JavaScript bridge in both directions, checked by `examples/dart/web`. Objective-C returns a stream from a synchronous or async operation as `PolyGlueObjcStream`, read once with `nextWithCompletion:`, which requests one item, delivers it in order on a global queue, gives `nil` at the end and an `NSError` with a failed stream's status, and which Swift imports as `next() async throws`. Its `cancel` cancels the subscription and answers a waiting read with `Cancelled`, and releasing an unread stream releases its source. An Objective-C implementation returns a `PolyGlueObjcStream` built with `streamWithProducer:`, whose producer block runs once for each item a pump feeds into a new native stream, one item ahead at most, and whose delivered error ends the stream with its status. A deliver block released without a call ends the stream as provider failed, and a reader that leaves cancels the Objective-C stream even while it waits for an item. Items are objects: `NSNumber` for scalars, enums and flags, `NSNull` for an absent optional, and the generated classes for records and interfaces.
### 13.6 Listeners and subscriptions

Listeners are application-defined callbacks or interfaces, not an IDL construct, registry entry, platform channel or event bus. The patterns below use ordinary bindings, with no runtime listener registry or multicast dispatcher.

| Pattern | Recipient | Removal |
| --- | --- | --- |
| Callback argument | The supplied callback | End of declared lifetime |
| Single listener | The provider's current slot | Clear or replace |
| Multiple listeners | Each eligible subscription | Dispose that subscription |
| Stream | Each subscription | Cancel it |
| Service slot | The current implementation of the interface | Set another or clear |

Portable notifications prefer async callbacks with owning arguments, and setters on providers that may live elsewhere are async.

```text
async callback BatteryListener(level: int32): void;

interface BatteryMonitor {
    async setListener(@ownership("retained") listener: optional<BatteryListener>): void;
}

interface BatterySubscription {
    async cancel(): void;
}

interface BatteryEvents {
    async subscribe(@ownership("retained") listener: BatteryListener): BatterySubscription;
}
```

**Single listener.**

- The provider acquires its own callback reference before acknowledging, and a failed setter keeps the old listener.
- The setter targets this object only. Callers keep the reference of the object that accepted the listener, since a service slot reference may reach a different implementation after a set.
- Replacement is atomic. Admitted deliveries keep the old callback until done, and unadmitted ones are discarded with their payload. Completion acknowledges the slot change, not older deliveries.
- No implicit restoration or retry between languages. Setting null twice is harmless.
- Whoever calls the setter controls the whole slot. Independent owners use token subscriptions, and teardown clears a slot only if it still holds that owner's generation.

**Multiple listeners.**

- BatterySubscription is an ordinary interface whose provider implements an owned control object, including cleanup when the result is never claimed.
- Each subscription has its own identity, without deduplication by function equality. Subscribers in different runtimes never overwrite each other.
- The example snapshots subscriptions in order, invokes them outside locks and offers each event once per subscription. New subscriptions miss the event in flight. Queued delivery rechecks liveness.
- Cancel is idempotent, affects only that subscription and acknowledges removal, not callback completion. Self-cancel never waits on itself.
- The lossless example serializes per source, awaits callbacks, bounds pending events and reports failures to the producer after other subscribers are tried. No retry or replacement on failure. Publishing and awaiting from inside a running listener fails explicitly.
- No subscriptions means no recipients, not a missing-service error.

**Admission and mutation.** Selection, queueing and admission are separate. Replacement or cancellation invalidates the delivery generation that admission rechecks, along with the callback attachment and source state. Admitted execution is never rerouted. Pending envelopes are bounded, including host-posted work.

| Operation | Acknowledges | Does not promise |
| --- | --- | --- |
| setListener | Slot generation committed | Admitted notifications finished |
| subscribe | Subscription installed | Replay of earlier events |
| subscription.cancel | That identity removed | Running callback finished |
| Stream cancel | Delivery stopped, queue released | Other subscribers ended |
| Attachment close | Affected execution and releases drained | Unrelated hosts destroyed |

- Caller cancellation never rolls back a committed mutation. Providers define their commit point. An installed subscription whose result cannot be delivered is removed by provider abandonment cleanup.
- Source close ends its subscriptions. Subscriber or callback owner close revokes only their deliveries. Application collections clear owner-bound entries through provider lifecycle hooks. Dead roots are released, not retried.
- Service slots, callbacks and subscriptions are independent. Replacing or clearing a service does not cancel its subscriptions.
- A listener retaining its provider forms a cycle needing explicit cancellation or weak references. Dropping a variable is not cancellation.

Status: `examples/subscriptions` runs both patterns with synchronous operations on a C++ `BatteryMonitor` from C, C++, Swift, Objective-C, Kotlin on Android, Java, Dart, JS/TS in Node and Chromium, Python and C#. A replaced listener stops receiving levels, clearing the slot twice is harmless, cancelling one of two subscriptions twice leaves the other active and closing the monitor ends every subscription. The C check also proves the monitor releases each C listener it retained exactly once. The async setter, admission generations and the lossless serialized example above are planned.

### 13.7 Shutdown and scheduler rejection

1. **Revoke.** Atomically block new admission, discovery and delivery, signal cancellation and reject unadmitted queued work.
2. **Drain.** While executors live, drain execution, host releases, completion envelopes and code and storage leases. Clear the slots, invalidate handles, release runtime references and drain the releases this schedules. Detach last.

- Cleanup stays available while business calls are blocked. A runtime with active callbacks or pending releases is never unloaded. Failure is reported and resources retained.
- A pending dispatch transitions once to admitted, denied or rejected, through an atomic posting claim.
- A supported scheduler defines accepted and rejected ownership, abandonment notification, identity and shutdown. Rejection never strands an accepted caller. If the host cannot receive the result, delivery is revoked and incomplete cleanup recorded.
- Affine cleanup is pre-reserved, so last release needs no allocation. A rejected deleter enqueue keeps storage, roots and code lease, marks the release pending and is resumed only by the owning live executor or a proven equivalent. No arbitrary-thread fallback or double execution.
- Forced host loss cannot guarantee leak-free host releases.
- An owner never synchronously awaits a drain that depends on its own execution, callback, borrow or release. Affected attachments close only after their releases finish.

### 13.8 Execution domains and schedulers

Threading is an execution contract, not an IDL type or a thread per call. Async does not imply parallelism, a background thread, CPU offload, I/O cancellation or completion on the calling thread, and may complete inline. A provider may do quick setup on its UI or actor executor but never blocks it. PolyGlue adapts host facilities and is not a network library, task framework or thread pool.

The calling and provider attachments, provider executor, I/O or CPU mechanism, completion executor, caller continuation and cleanup executor are distinct. A serial executor is not necessarily one thread, actors and coroutines may resume elsewhere, and a single-thread loop interleaves suspended work. Thread IDs, TLS and the current language are never identities. Every dispatch envelope carries attachment and executor identity, and operation identity flows through nested calls.

**Scheduler adapter capabilities:** stable identity and generation, a current-execution predicate, nonblocking submit with an accepted or rejected ownership outcome, abandonment notification, allowed inline invocation, serial, concurrent and affinity declaration, and host-affine cleanup with cooperative drain. A scheduler that silently drops owning work is unusable. One that cannot report abandonment is kept alive and drained, or documented as forced loss.

**Ownership.** Hosts supply their loops, executors and pools. By default no workers exist, and there is no per-proxy queue, per-module scheduler or extra coroutine runtime. An explicitly owned bounded pool has a positive worker count. The owner declares borrowed or owned lifecycle and keeps the executor until dependent leases end. A scheduler handle never grants authority to stop a shared scheduler.

**Serialization.** Admission uses the provider's bound executor, serial by default for a new generic native executor. Serial admission orders entry and prevents concurrent synchronous execution, holding nothing across await. Whole-operation serialization is the provider's own async queue with a reentrancy policy. Concurrent providers opt in and prove thread safety. No global serialization. Stream and listener ordering is preserved independently.

### 13.9 Affinity annotation and configuration

| `@thread` value | Meaning |
| --- | --- |
| `"owner"` | Default. The provider's bound execution capability |
| `"main"` | The provider host's bound UI or main executor |
| `"executor:<id>"` | A named binding in that attachment |

```text
interface ImageService {
    @thread("main")
    async show(image: DataRef): void;

    @thread("executor:cpu")
    async grayscale(image: DataRef): DataRef;
}
```

- Interface values are defaults, operations override them and inherited operations never weaken them. A callback declaration states its implementing host's executor, and method annotations never move foreign callbacks.
- Target attributes such as `@swift.main_actor` must agree with the universal value, or generation or registration fails. There is no background value.
- Names resolve per provider attachment. Headless hosts reject main. Isolate-bound Dart and JS objects never move by naming a worker, which needs its own attachment and provider. A provider that cannot meet a required binding cannot register. owner never implies CPU offload.
- Affinity covers entry, host conversions and affine continuations, not a whole network request. Static operations follow the same rules.
- Validation runs at generation, at attachment and registration, and at each call.
- Continuations use the host await mechanism or an explicit delivery executor. Cleanup uses the resource owner's executor.
- An annotation never turns a synchronous method into dispatch-and-block.

```yaml
defaults:
  runtime:
    executor:
      max_pending_dispatch: 64
```

`max_pending_dispatch` is a positive integer, default 64 business envelopes per bound executor, also settable through typed context options. A supplied live context keeps its own policy. Scheduler objects, executor mappings, lifecycle and capability are bound through the embedding API, never from YAML. No auto-created pool or main-loop discovery.

- Dispatch and stream limits are independent, and a posted stream delivery satisfies both. Reservation precedes posting.
- Overload is a typed error. Lossless producers use demand.
- Completion and cleanup use reserved control paths outside the business queue, counted and reserved before acceptance, never dropped or starved.

### 13.10 Sync, async, reentrancy and memory visibility

| Invocation | Required behavior |
| --- | --- |
| Sync on a domain meeting owner and method affinity | Validate, pin, call inline, return before release |
| Sync from a foreign thread | Only under direct_any_thread with proven direct entry. No queue-and-wait |
| Sync on an incompatible actor, isolate, loop or thread | Typed unsupported failure before entry. Use async |
| Async on the current allowed domain | Prepare, then run inline or suspend. No long blocking work on protected loops |
| Async on another domain | Owning envelope, nonblocking dispatch, revalidation on entry, delivery on the consumer domain |
| Callback either way | Validate the callback owner independently |
| Release and shutdown | Owner's release domain, asynchronous drain, no self-wait |

- Envelope publication happens-before consumption using C11 or C++20 atomics, locks and host messaging. A volatile flag is never a barrier. The lock hierarchy is documented and nesting avoided.
- Reference counts protect lifetime, not data. A DataRef crosses async, but access still needs leases and synchronization.
- No borrowed pointer, pinned storage or affine mutex is held across suspension. TLS, JNIEnv, Python thread state, Swift isolation, Dart objects, UI context and credentials never transfer implicitly.
- Application completion never runs on a random network thread unless the host and callback allow it.
- Nested A to B to A calls need safe inline reentrancy or real async dispatch. Sync-over-async, Future.get, runBlocking, dispatch_sync to the same queue, semaphores, Thread.Join, spinning and Atomics.wait on protected loops are forbidden.
- The runtime prevents its own wait cycles such as self-drain and self-join. Business async cycles are the provider's concern. There is no global deadlock detector.
- A caller may block on a safe external native worker that no involved work needs. Managed and browser targets need no blocking facade.

### 13.11 Host execution profiles

A thread allowed to call C++ is not automatically allowed to run the receiving managed runtime. Each host proves its capability before direct entry is enabled.

| Host | Async mechanism | Calling into C or C++ from application threads | C or C++ workers calling this host |
| --- | --- | --- | --- |
| C11 | Platform executor, callback plus operation handle. C11 threads are not assumed | Platform thread calls the typed sync ABI on a direct provider | Direct table call only when admitted, otherwise async scheduler |
| C++20 | Host executor, coroutine awaitable. Coroutines create no threads. No std::async policy assumptions | std::thread, jthread or pool calls the sync facade with RAII pins | Direct provider or configured executor |
| Java | Executor, CompletableFuture. Non-async CompletionStage callbacks may run on the completing thread | Thread or ExecutorService calls JNI | GetEnv per thread, attaching through the right VM when detached and recording who attached |
| Kotlin | suspend, structured scopes, injected dispatchers. Main for UI, IO only for blocking, Default for CPU | Blocking JNI on an IO worker, suspend for async start | Java rules. A suspend method is never called as a blocking function |
| Objective-C | GCD and operation queues, completion blocks on an explicit queue | Permitted queue calls the sync facade | Direct only when allowed, inside an autorelease pool, otherwise an owning block |
| Swift | Task, actors, MainActor. Async alone never leaves MainActor | Thread or queue for blocking calls, Task for async. Task.detached is not a blocking thread | Direct only for proven nonisolated adapters. Actor methods are scheduled onto their actor |
| Python | asyncio loop per attachment, optional bounded executor | Thread or executor, interpreter lock released around native-only work where proven | Correct interpreter state for permitted sync callbacks. Loop work uses call_soon_threadsafe or run_coroutine_threadsafe |
| Dart native | Isolate loop, Future and Completer | An isolate uses its own attachment. Short sync calls only. Blocking calls only on a worker isolate | NativeCallable.listener owning dispatch. isolateLocal only on its own thread |
| Flutter | Dart isolates plus Android, iOS and native bindings | UI isolate uses the nonblocking bridge. Workers initialize their own attachment | Posts to the correct live isolate. Platform UI uses its own main executor |
| C# | Task, ThreadPool, SynchronizationContext | Thread or deliberate Task.Run for blocking P/Invoke. Async I/O without Task.Run | Rooted delegates enter the CLR where supported. Affine and COM work dispatched |
| JavaScript and TypeScript | Event loop, Promise, workers | Sync WASM calls on the current realm. Blocking only in a chosen worker | Never from arbitrary native threads. Event-loop or worker messaging through the WASM bridge |
| Flutter Web | Browser host, no dart:ffi threads or dart:io | JS and WASM adapter with the Dart host attachment | Event-loop messaging only |
| WebAssembly | Single-threaded baseline, optional proven threaded build | Direct sync exports where safe | Completions posted through the bridge, never realm objects from a pthread |

Restrictions per host:

- **C and C++.** Each call uses a validated handle and owning output. No unsynchronized shared descriptors, borrowed captures or implicit joins on protected executors. Cooperative stop and external join.
- **JVM.** JNIEnv is never cached across threads. Exceptions are checked and local refs bounded. A host Java thread is never detached by the runtime, an application-attached worker is borrowed, and a PolyGlue-attached worker is balanced before exit. Long-lived workers may reuse a scoped attachment. No JNI after VM destruction. Kotlin continuations resume once and native execution is tracked separately.
- **Apple.** UIKit and AppKit calls go to main. ARC thread safety does not make state or isolation thread safe. Autorelease pools wrap native-originated Foundation work. Sendable snapshots cross isolation, without blanket unchecked Sendable. Continuations resume once with no same-thread assumption after await.
- **Python.** The right interpreter state is held for conversion and release and reacquired for each reverse callback. No PyGILState shortcut for subinterpreters, no entry into a dead loop and never result() on the loop. Workers started by to_thread keep their lease after Future cancellation. The GIL may block pure Python parallelism, and process workers are not shared-core interop.
- **Dart.** No synchronous Dart return to arbitrary native threads. An any-thread listener cannot satisfy a synchronous callback, even with a void return, and newer SDK mechanisms need separate proof. Wrappers never cross isolates, and handles are reacquired through supported transfer. An async Dart method never makes blocking FFI safe on the UI isolate. Engine restart revokes generations, worker plugin availability is verified and raw pointers never cross UI channels.
- **.NET.** SafeHandle leases, rooted delegates, TaskCompletionSource completed once with RunContinuationsAsynchronously where needed, explicit UI context. COM and UI objects are not assumed free-threaded.
- **JS, TS and WASM.** Promises settle on their realm. Never block the browser main thread on join or waits. Threaded builds need shared memory, workers and cross-origin isolation, never enabled automatically. Browser and Node differ. A Node addon path is optional and needs validation. TypeScript adds no runtime or safety.
- Cancelling a Kotlin coroutine, Java CompletableFuture or Swift Task never proves transport or child work ended. Provider cancellation is connected explicitly. Native worker helpers are optional and add no dependency.

### 13.12 Application threads and direct native entry

Application threads, queues, dispatchers and loops are supported integration paths that PolyGlue never creates. Swift to C++, JNI to C++ and managed FFI to C++ do not switch threads. A permitted synchronous call runs inline and returns on the normal stack, with no thread hop, business mutex or per-thread context. A worker never removes provider affinity.

| Entry profile | Sync call | Async call |
| --- | --- | --- |
| bound_serial (default for a new generic native executor) | Inline only when admitted by that serial executor, otherwise rejected | Submitted to the serial executor |
| bound_concurrent | Inline only when admitted by that concurrent executor and the operation allows it | Submitted to the concurrent executor |
| direct_any_thread (opt-in) | Inline on any permitted thread with proven concurrent safety | Inline nonblocking start. The provider dispatches real work itself |

- Profiles are set through the typed initialization and registration API, not IDL signatures. Idiomatic names are frozen with each adapter.
- direct_any_thread requires provider opt-in and thread-safe entry, reference, allocator and callback rules. It suits thread-safe C and C++ providers and is never inferred from language. It cannot override main, named executors or confinement.
- A native call on a valid handle needs no thread registration beyond real host rules, and no context or attachment is created per call.
- A thread is not an attachment. Many threads may enter one attachment, and one attachment may use several executors. Contexts, engines, interpreters, realms and isolates are never conflated.
- Before entry the adapter validates origin, descriptor, affinity, generations and reservations and pins the invocation. Release or shutdown either denies admission or tracks the call to its return.
- Provider state, clients, sockets and caches need their own synchronization. No lock needed by a reverse callback is held during provider code.
- Blocking I/O never holds a managed loop. Blocking is never wrapped as fake async, and a sync call never waits on another executor.
- TLS is never authority. Scoped TLS may hold diagnostics and is restored on every exit. Reused thread IDs authorize nothing.
- Async operations own their state independently of the initiating thread. Stack addresses, TLS, views, JNIEnv and host pointers are never kept for later completion. Thread exit is not cancellation. A dead completion domain revokes delivery with native cleanup.
- Adapters balance their own thread attachment and never detach host threads or destroy application threads. Close cannot stop foreign threads, so a non-cooperative blocking provider leaves shutdown pending, with no forced kill. Scoped guards and temporary roots end when a thread exits normally.

**Cross-thread handles.** Handles move between threads through explicit retain and release, since identity is not transfer. C and C++ retain a separate owner, publish it with synchronized handoff and release it once. Managed wrappers cross threads only where their isolation plan allows, otherwise the receiver obtains a local proxy through a validated transfer or the move is rejected. A disposed wrapper never revives through a shared raw token. Raw integers and untyped lookups are never transferable. DataRef and values with reference leaves get the same analysis, never automatic Sendable or serialization.

### 13.13 Blocking native call from an application worker

The portable HTTP contract stays async (section 16). A separate native-only contract shows legacy blocking C++ networking called from an application worker. It never applies when a provider must dispatch to another runtime to return.

```text
interface BlockingHttpClient {
    requestBlocking(input: HttpRequest): HttpResponse;
}
```

Bind the C++ provider as direct_any_thread only when its transport, state, callbacks and release support concurrent workers. Otherwise bind it to a real serial worker and call it only there. Per-thread transport objects live on their thread, global transport setup belongs to the session owner and PolyGlue mandates no HTTP library.

Illustrative Swift consumer, assuming a compiler-proven Sendable transfer plan:

```swift
import Foundation
import Ubook

let networkQueue = DispatchQueue(label: "app.network.blocking")

func requestOnWorker(client: any BlockingHttpClient & Sendable, request: HttpRequest, report: @escaping @MainActor @Sendable (String) -> Void) {
    networkQueue.async {
        let message: String
        do {
            let response = try client.requestBlocking(input: request)
            message = "HTTP status: \(response.status)"
        } catch {
            message = String(describing: error)
        }
        Task { @MainActor in
            report(message)
        }
    }
}
```

Without Sendable support the facade and request are built on the worker from transferable values, or the async API is used. Unchecked Sendable never silences the compiler. A DispatchQueue may change threads between items, so thread-bound transports need a real Thread.

| Caller | Blocking path on an application worker | Portable async path |
| --- | --- | --- |
| C | Platform thread calls request_blocking | Async start and completion |
| C++ | Thread or pool calls client->requestBlocking(request) | co_await client->request(request) |
| Java | ExecutorService submits client.requestBlocking(request) | CompletableFuture from client.request(request) |
| Kotlin | withContext(injectedBlockingDispatcher) { client.requestBlocking(request) } | client.request(request) |
| Objective-C | dispatch_async on a worker queue, then post UI work | Completion-based method |
| Swift | Queue or Thread calls client.requestBlocking(input:) | try await client.request(input: request) |
| Python | Thread or executor calls client.request_blocking(request) | await client.request(request) |
| Dart and Flutter native | Worker isolate with its own attachment and client | await client.request(request) |
| C# | Thread or Task.Run calling client.RequestBlocking(request) | await client.RequestAsync(request) |
| JS, TS, Flutter Web, WASM | Only a proven worker-local transport, otherwise rejected | Host async bridge |

Status: `examples/http/blocking` implements `BlockingHttpClient.requestBlocking(url)` in C++ over one blocking socket per call and calls it from an application worker in C, C++, Swift, Objective-C, Kotlin, Java, Python, Dart and C#, each proving the reply arrives on the calling thread while the main thread or event loop keeps a heartbeat. The module declares no WASM target, so JS/TS have no blocking path.

- A blocked worker is expected and never justifies blocking a UI, cooperative pool or browser loop. Async C++ transport uses the async IDL method with no caller worker.
- Reverse callbacks validate their own executor. A synchronous callback needing another actor, isolate or loop fails before entry. Progress uses async callbacks or streams, never fire-and-forget conversion.
- A worker never awaits a callback that needs that same worker.
- The application keeps the provider and request owner until the call returns, not just until cancellation.

```mermaid
sequenceDiagram
    participant UI as Application UI or event loop
    participant W as Application-owned worker
    participant R as PolyGlue
    participant N as Direct native C++ provider
    UI->>W: Submit transferable request
    W->>R: Synchronous requestBlocking
    R->>R: Validate direct entry and pin
    R->>N: Inline call on the worker thread
    N->>N: Blocking transport
    Note over UI,W: UI keeps processing
    N-->>R: Owned result or typed error
    R-->>W: Return on the same thread
    W->>UI: Post transferable result
    Note over R,N: The bridge creates no thread
```

### 13.14 Capability transfer and ordering

Same-host shareable wrappers need only retain plus synchronized publication. Cross-attachment capabilities use an optional single-claim transfer where both attachments support it.

- The transfer binds source context and attachment generation, resource identity, descriptor, target attachment generation and capability kind, and retains an independent owner.
- A claim validates the core, live destination, source lifetime, descriptor and executor, claims atomically, builds the wrapper transactionally and commits or releases. A failed claim after claiming is terminal. A validation failure before claiming leaves the transfer available.
- Closing either attachment or the resource's host revokes pending transfers. Claims racing with detach are tracked or denied.
- Tokens, pointers and host objects are never serialized, and the transfer control needs a proven transport. Scoped borrows and callbacks, shutdown authority and registry controls are excluded. Unclaimed transfers need explicit abandon. Unsupported pairs are rejected.

Status: The C ABI implements transfers with `polyglue_transfer_create`, `polyglue_transfer_claim` and `polyglue_transfer_abandon`, which are in the bootstrap table. A transfer takes a provider owner ticket and a live attachment of the same context other than the provider's own, and holds its own owner of the provider. Only the named destination claims it, on that attachment's executor, and the claim returns a fresh provider owner ticket and retires the transfer. A wrong claimant or executor fails before the claim and leaves the transfer available. Leases, services and weak tickets are rejected by kind. Closing the source or destination attachment or the context revokes every pending transfer of it and releases its owner outside the runtime lock, so the source drains without a claim, and the holder still abandons the revoked ticket. `tests/native/capability-transfer.cpp` proves the single claim, the abandonment, the revocations, the rejected pairs and racing claims against a destination close under ASan, UBSan and TSan. No generated binding uses transfers yet, because no target opens more than one attachment per context.

Stateless helpers and thread-safe HTTP clients may use direct_any_thread. Connection-confined repositories use a serial domain. Camera and rendering providers bind their device context, and UI services their main executor. A queue is not a thread or graphics context, and capabilities are never inferred from names.

- A FIFO serial binding posts ready envelopes in reservation order through a gate never held across enqueue or inline execution. Hosts that cannot keep FIFO do not advertise it.
- Concurrent submissions have only reservation order. Serial entry does not order async completion.
- No fairness, priority or latency promises. Host priority never overrides affinity or required progress.
- Completion and cleanup never wait for business capacity. An executor that can starve them is not a supported shutdown scheduler.

### 13.15 Host suspension and lifecycle events

Suspension is not destruction. Backgrounded apps, paused UI and suspended workers keep live resources, and providers are never unregistered implicitly. The owner decides whether to stop intake or keep the attachment. Timers can request cancellation but cannot run code in a suspended process. Only Open generations resume.

OS kills, browser reloads, worker termination, interpreter finalization, forced unloads and forks of multithreaded processes are not cooperative close. A forked child initializes a new core after exec. Host cleanup never runs in signal handlers or loader callbacks.

| Host event | Required distinction |
| --- | --- |
| Apple scene or app inactive | Attachment stays unless the owner closes it |
| Android activity recreation or background | Activity-owned providers are distinct from the JVM and native context, so recreation replaces only the services the activity set |
| JVM class-loader unload | JNI globals, class metadata and callback code released before teardown. The app closes the attachment first, and no support thread or class reference keeps the loader |
| Flutter hot reload, restart, engine destroy | Hot reload keeps the generation. Restart or destroy revokes it |
| Python loop stop, interpreter finalization | Separate lifetimes. Releases happen before finalization |
| CLR unload | Delegates and native code kept through drain, owner closes first |
| JS visibility, worker termination, Node shutdown | Visibility is not destruction. Realm loss revokes delivery |
| Native service stop, library unload | Application stops the business. Leases drain before unload |

Permissions, background execution and entitlements are application capabilities. The generator never requests permissions, starts services or adds entitlements. Each backend documents its SDK requirements and lifecycle hooks.

### 13.16 Execution conformance

- Record OS thread identity for direct sync entry and return, logical executor identity for async work and callbacks, and worker counts.
- Threads created before and after setup, simultaneous entries on a concurrent provider, serial rejection from a wrong worker, nested cross-context calls, worker reuse and exit.
- Callbacks from C++ workers into every host's supported path, with typed rejection where sync reverse calls are unsupported.
- Cancellation and close from another thread during execution, completion after the initiating thread exits, stale callbacks after restart.
- A blocking request on a worker while a UI probe progresses, and an async request with no worker.
- Saturation with control-path progress, suspended executor backpressure, pause and resume, destruction and late callback denial.
- Async races: cancellation before and after the result, during materialization and after commit, inline completion, failed conversion, execution after the consumer outcome, cold close and consumer host loss.
- Streams: acquisition cancel, second subscribe, inline empty end, paused normal-end drain, cancel before the first item, invalid and overflowing demand, conversion failure, pending enqueue, provider detach and unclaimed subscriptions.
- Callbacks and listeners in both directions with real code, never a simulated bus. Reentrant cancel and dispose and callback-after-scope on each host.
- Deterministic barriers only, no sleeps or thread-identity assumptions. No pair passes by running everything on the main thread.

## 14. Interfaces and services

### 14.1 Ordinary object references come first

Direct calls are the normal way to reach an implementation. An application creates objects through static factories (section 4.8) and passes them as ordinary interface values in arguments, results and fields, in both directions. Service slots (section 14.2) are an optional feature for an implementation that several layers share by interface, not the way every call starts.

Any interface can be created, passed, returned or injected without a service slot. A factory returns an ordinary owning reference.

```text
interface HttpClient {
    async request(input: HttpRequest): HttpResponse;
}

interface Application {
    async configure(client: HttpClient): void;
}

callback HttpClientFactory(): HttpClient;
```

Instance-only interfaces need no provider type. Targets needing distinct consumer and implementation roles use the native scoped provider role of section 7, and consumers keep the original type name. Generated references preserve the implementation's identity and lifetime.

### 14.2 Service slots

A service is an ordinary implementation of an IDL interface placed in that interface's slot. There is no IDL keyword and no provider superclass. The process runtime of section 14.3 holds one slot per interface. Any layer in any language can set the slot, and the last implementation set wins: every caller reaches the newest implementation, and nothing is restored when it leaves. The slots use no network, reflection, JSON or method-name strings, and whole implementations are set, never individual methods.

| Operation | Contract |
| --- | --- |
| `set(Interface, implementation)` | Validate identity and contract, install the implementation, release the previous one after its admitted calls finish and signal observers. A failed set changes nothing |
| `get(Interface)` | Return a reference of the interface type that resolves the current implementation at every call. It succeeds on an empty slot, and a call made while the slot is empty fails with `MISSING_SERVICE` |
| `contains(Interface)` | Report whether the slot holds an implementation now. The answer is a snapshot |
| `clear(Interface)` | Empty the slot and signal observers. Clearing an empty slot does nothing, and an implementation named in the IDL that no call has created yet is still created by the first call (section 14.8) |
| `notify(Interface)` | Signal observers that the service's data changed |
| `observe(Interface)` | Deliver a change signal after every set, clear and notify until the observation is closed |

Lookup uses native type tokens: KClass on the JVM, Swift metatypes, C++ templates, Dart reified types and the same-name runtime export in JS and TS. C and Objective-C use generated typed accessors per interface. Strings are never keys. Illustrative API, frozen by the conformance tests:

| Target | Set | Get | Observe |
| --- | --- | --- | --- |
| C++ | `ServiceRegistry::set<MediaPlayer>(player)` | `ServiceRegistry::get<MediaPlayer>()` | `ServiceRegistry::observe<MediaPlayer>(handler)` returns an RAII observation |
| Swift | `try ServiceRegistry.set(MediaPlayer.self, player)` | `try ServiceRegistry.get(MediaPlayer.self)` | `try ServiceRegistry.observe(MediaPlayer.self)` returns an `AsyncStream<Void>` |
| Kotlin | `ServiceRegistry.set(MediaPlayer::class, player)` | `ServiceRegistry.get(MediaPlayer::class)` | `ServiceRegistry.observe(MediaPlayer::class)` returns a `Flow<Unit>` |
| Dart | `ServiceRegistry.set<MediaPlayer>(player)` | `ServiceRegistry.get<MediaPlayer>()` | `ServiceRegistry.observe<MediaPlayer>()` returns a `Stream<void>` |
| JS and TS | `ServiceRegistry.set(MediaPlayer, player)` | `ServiceRegistry.get(MediaPlayer)` | `ServiceRegistry.observe(MediaPlayer, listener)` returns a closable observation |
| Objective-C | `[PKMediaPlayerService set:player error:&error]` | `[PKMediaPlayerService getWithError:&error]` | `[PKMediaPlayerService observeOnQueue:queue handler:block error:&error]` |
| C | `polyglue_service_set(<prefix>_interface_<name>_service_key(), owner, details)` | `polyglue_service_get(key, &owner, details)` | `polyglue_service_observe(scope, key, &notification, &observation, details)` |

Status: the core implements the slots, the process runtime and observation behind `polyglue/service.h`, with generated typed APIs for C, C++, Swift, Objective-C, Kotlin, Dart and JS/TS. Dart reaches the slots through the static `ServiceRegistry` of each module and clears the slots an isolate set through `PolyGlue.close()`, or through a native finalizer when the isolate's group shuts down without closing, as in a Flutter hot restart. JS/TS reaches them through `ServiceRegistry` with each interface's same-name runtime export as the token. Swift, Objective-C, Kotlin, Dart and JS/TS have no `bind`, `connect`, context or owner ticket in their public APIs. Besides the slots, Kotlin, Swift and JS/TS reach C++ implementations through static factories and interface values (section 4.8), and only a language that may implement an interface has its `set` in C++, Kotlin, Swift and JS/TS. Dart gives native code its isolate attachment through `PolyGlue.attachment`, so a native call can mark its entry with `polyglue::dart::Entry` before it calls a Dart service. C++ reaches implementations the same way through `polyglue::ServiceRegistry`, and its cancellation sources, streams and `DataRef` storage belong to the process runtime, so its public API has no `bind`, `connect`, context or token either. C keeps its explicit ticket ABI. The `examples/player` media player implements and uses one service in every language.

### 14.3 Process runtime

The support library owns one process runtime. The first generated call that needs it creates it, and it lives until the process ends. Loading code never creates it, and static destructors, loader callbacks and finalizers never destroy it, because the operating system reclaims the process. Applications never open, select or close it, so a layer only implements interfaces, sets them and gets them.

- Every generated adapter binds its implementations in the process runtime. Explicit contexts from section 11 remain a C ABI capability for isolated embedding and native tests, and a slot rejects an implementation from another context with `INVALID_ORIGIN`.
- A host that ends before the process, such as a Dart isolate, a Flutter engine or a detached JVM attachment, detaches its part of the runtime (section 11). Every slot whose implementation lives in that host is cleared and its observers are signaled. Hot restart therefore starts with the slots its previous generation set already empty.
- A WASM instance is its own process runtime. A page reload creates a new one with empty slots.

### 14.4 Calls, data and threads

- A call resolves the current implementation at admission and pins it until the call ends. A set or clear during the call never moves it, and the old implementation is released after its admitted calls finish.
- Data is read and written through the interface's methods, for example `status(): PlayerStatus` and `setVolume(volume: float32)`. The implementation owns its state and protects it with its own lock, because calls arrive on the threads of other languages. PolyGlue adds no lock and no copy of the state.
- A synchronous call runs on the caller's thread. An implementation bound to one thread, such as a main-actor type, either accepts calls on any thread and locks its own state or declares async operations (section 13). A Dart implementation accepts calls on any thread: a call from another thread waits while the isolate runs it on its event loop.
- A failure of the current implementation is that call's result. No other implementation is tried.

### 14.5 Observation

Observation works like a store subscription: the signal says that something changed, and the observer reads the current values through the service's methods.

- The runtime signals after every set, clear and notify of the slot. Replacing the implementation keeps the observers.
- Signals carry no payload and may be coalesced. After a change, every live observer receives at least one signal that starts after that change.
- Stream adapters (Swift, Kotlin and Dart) also emit once when the observation starts, so the consumer reads the current values at once. Callback adapters (C, C++, Objective-C and JS) are called only for changes.
- The core invokes the observer on the thread that changed the slot, outside every runtime lock. Adapters deliver in the observer's own domain: a C++ handler on the signaling thread, a Swift `AsyncStream`, a conflated Kotlin `Flow`, a Dart `Stream` on its isolate, a JS listener on the event loop and an Objective-C block on the observer's dispatch queue.
- Closing an observation stops new signals. A signal already running finishes, and closing from inside the handler never waits for itself. The C notification's `destroy` runs exactly once, after the last running signal returns.
- Observations belong to their host. A host detach closes its observations.

### 14.6 Example: a media player

A player has internal data that changes all the time, commands that change it and several layers that read it.

```text
record PlayerStatus {
    url: optional<string>;
    playing: bool;
    position: float64;
    duration: float64;
    volume: float32;
}

interface MediaPlayer {
    load(url: string): void;
    play(): void;
    pause(): void;
    seek(position: float64): void;
    setVolume(volume: float32): void;
    status(): PlayerStatus;
}
```

Swift on Apple platforms, Kotlin on Android or JS in the browser implements it on top of the platform player, keeps its state behind a lock and calls `notify` when the state changes, including progress ticks. C++, Dart and the platform layer get the same service, send commands and read `status()` when observation signals a change. When Dart later sets its own implementation, every caller reaches Dart. The user guide [Share services between layers](docs/cross-layer-calls.md) implements and uses this service in every target.

### 14.7 Failure semantics

| Condition | Result |
| --- | --- |
| Call while the slot is empty | `MISSING_SERVICE` |
| Implementation with a different contract or table size | `INCOMPATIBLE_CONTRACT` |
| Implementation bound in another context | `INVALID_ORIGIN` |
| Host of the current implementation detached | The slot is cleared, and later calls fail with `MISSING_SERVICE` |
| Synchronous call into a Dart implementation from another thread | Waits while the isolate runs it, or `CLOSED_CONTEXT` after the isolate ended |
| The current implementation fails or is canceled | That outcome, with no other implementation tried |
| The implementation named in the IDL fails while it is created | `PROVIDER_FAILED` for that call, then `MISSING_SERVICE` |

### 14.8 Implementations created on first use

An interface can name the class that implements it in one language. That language's generated code then creates it the first time a call reaches the empty slot, so no layer has to set it before another layer calls it.

```text
@kotlin.implementation("com.example.app.TokenStore")
interface TokenStore +kotlin {
    token(): string;
    async refresh(): string;
}
```

- `@<language>.implementation("Name")` exists for `kotlin`, `java`, `swift`, `objc`, `dart`, `javascript`, `python` and `csharp`, on interfaces only, each at most once. Kotlin, Java and C# take a dotted class name, Swift a type name with an optional module, Objective-C, Dart and JS a class name and Python a module path and class. Kotlin and Java names cannot use a Java keyword. A malformed name fails with `ANNOTATION_ARGUMENTS`, and an interface with only static operations or a callback fails with `ANNOTATION_PLACEMENT`.
- The language must be allowed to implement the interface. Implementation markers that exclude it fail with `IMPLEMENTATION_LANGUAGE`. Swift and Objective-C share one host, and so do Kotlin and Java, so an interface that names both of a pair fails with `IMPLEMENTATION_CONFLICT`. With `targets.dart.web`, Dart Web and JavaScript share one WebAssembly binary, so an interface that names both a Dart and a JavaScript class fails with `IMPLEMENTATION_CONFLICT` too. A module that names a Dart or JavaScript class without `targets.dart.implementations` or `targets.wasm.implementations` fails with `IMPLEMENTATION_LIBRARY`. C# and Python cannot name an implementation of an interface with async operations, which fails with `NATIVE_UNSUPPORTED`.
- The creation happens at most once per process, on the first call admitted through the empty slot, in any language, on the calling thread. `get`, `contains` and `observe` never create. A `set` before that first call wins, and the named class is never created. A `clear` after the creation or after a `set` empties the slot for good: a later call fails with `MISSING_SERVICE` and nothing is created again. A `clear` before the first call finds an empty slot and does nothing, so the first call still creates the class.
- While the creation runs, other threads that call through the slot wait for it once, as a function-local static does. A call through the same slot from inside the creation fails with `REENTRANT_WAIT`. A creation that fails or throws gives `PROVIDER_FAILED` to the call that started it and is not retried. A creation settles on every path, also when memory runs out while it reports a failure, so no waiting caller is left behind. A creation that returns without setting the slot gives `INTERNAL_ERROR`. A language whose creator has not been bound in the process gives `NOT_READY` and leaves the service waiting for its first call. A creator that answers `NOT_READY`, such as a JavaScript module the app has not imported yet, also leaves the service waiting, so a later call creates it. Two languages that declare one service give `INVALID_STATE`.
- Every failed creation tells the caller what happened and what to do. Admission publishes owned error details through the `details` output of `polyglue_provider_enter`, which every generated synchronous call passes on, with the service identity as the operation and `create` as the phase. `NOT_READY` names the class and the step the host must take first, such as loading the app binary from the JVM. `PROVIDER_FAILED` carries the creator's own message, which on the JVM names the class and the exception it threw. A later call gets `MISSING_SERVICE` with the same explanation and the advice to set the service or fix the class. `INVALID_STATE` names every declaring language and class, `REENTRANT_WAIT` says the constructor called its own service, `INCOMPATIBLE_CONTRACT` says the bindings come from different versions of the IDL and `INTERNAL_ERROR` says the creator returned without setting the service. Adding this output changed the signature of `polyglue_provider_enter`, which raised `POLYGLUE_ABI_VERSION` to 2.
- The generated glue declares each named implementation while the app binary loads, through `polyglue_service_declare(key, language, name, details)` in `polyglue/service.h`. Each language binds the creator that knows its classes through `polyglue_service_bind_creator(language, host, create, details)`. A language whose creator is linked into the app binary declares it with `polyglue_service_declare_function(key, language, name, create, dispatch, details)` instead, and no host binds one. A dispatch moves the creation to the one thread that may run it before the creation starts, so a call from that thread creates the service itself and never waits for a creation that waits for its thread. This parameter raised `POLYGLUE_ABI_VERSION` to 4. Declaring one name twice with another function fails with `INVALID_STATE`. The declarations live outside the process runtime, so loading the binary never creates it, and like that runtime they are never destroyed, so exit handlers and static destructors may still call or set a service. A declaration from glue built for another contract makes the first call fail with `INCOMPATIBLE_CONTRACT`.
- On the JVM, the binding of the interface gets a static `createImplementation()` that constructs the class and sets it, so the compiler checks that the class exists and implements the interface. A Kotlin implementation of an interface with async operations must also be a `CoroutineScope`, which runs its async operations. `JNI_OnLoad` finds the bindings while the app's class loader is current and binds the creator. It keeps weak references to them, because a global reference to a class would keep its class loader loaded, and a new class loader that loads the app again creates the implementations again. The creation runs on the calling thread, attached to the JVM for the call when needed, and a binding class that is missing from the app gives `MISSING_SERVICE`.
- In Swift, the generated package cannot name a type of the app, so generation also writes `implementations/<module>-implementations.swift`, which the app compiles. It exports one `@c(<prefix>_<interface>_create_swift)` function per named class, which constructs it through the generated `ServiceRegistry.create` and sets it, so the compiler checks that the class exists, conforms and is `Sendable`. A C file next to it, `implementations/<module>-implementations.c`, declares those functions from a load-time constructor. The generated `Package.swift` compiles it as the `<Module>Implementations` target. Without that Swift file, the app fails to link and the linker names the missing creator. A build without SwiftPM or Xcode links the C object directly, because a linker drops unreferenced objects from a static archive.
- In C#, the generated `PolyGlueServices.cs` of the module has a `[ModuleInitializer]` that lists every named class with a factory that constructs it and sets it through `ServiceRegistry.Set`, so the compiler checks that the class exists and implements the interface. The initializer makes no native call, so it never fails at startup, and it carries a targeted `CA2255` suppression. `PolyGlueHost` binds the C# creator with its other entry points on C#'s first PolyGlue call, and the native glue declares each class while the app binary loads. A creation runs on the calling thread. A constructor that throws gives `PROVIDER_FAILED` with the exception's message. A service that native code reaches before C# made its first PolyGlue call gives `NOT_READY` with that advice. `polyglue_csharp_attach` gained the creator, so the C# bridge ABI is 2.
- In Python, the glue in the app binary declares each class with a linked creator. The creation checks that the interpreter is running, takes the interpreter lock on the calling thread, imports the module path, creates the class without arguments, checks that it is an instance of the generated interface class and sets it through the interface's service slot. A stopped interpreter gives `NOT_READY`, an import error or a constructor exception gives `PROVIDER_FAILED` with the exception's type and text, an object of another class gives `INCOMPATIBLE_CONTRACT` and a `PolyGlueError` raised while setting keeps its status.
- In JavaScript, the WASM glue declares each class while the app binary loads, and `targets.wasm.implementations` names the module that exports the classes, written as the generated JavaScript imports it. The generated module imports it as a namespace, so the two modules may import each other, and it declares a creator for each class in a map on the global object when the app imports it. Each creator constructs the class and sets it through `ServiceRegistry.set`. `WasmBridge.load` passes a `polyglueCreate` host function and binds the creator for JavaScript and Dart Web once it attached to the instance, which raises the WASM bridge ABI to 5. A service whose module the app has not imported gives `NOT_READY`, a module that does not export the class gives `MISSING_SERVICE` and names it, and a constructor that throws gives `PROVIDER_FAILED` with its message.
- In Dart, `targets.dart.implementations` names a library in the `lib` folder of the app package, relative to the module YAML. The generated package imports it and depends on that package by path, and pub accepts the cycle with the app package. The native glue declares each class while the app binary loads and binds the Dart creator. When an isolate first uses the module, it binds a provider for each named class under its attachment and offers it through `polyglue_dart_service_offer_<interface>`. The creator sets the provider the first offering isolate bound, and that isolate builds the class at the first call that reaches the provider, so construction runs on the isolate that owns it and the normal Dart rule applies: a synchronous call from another thread waits while that isolate runs it. A constructor that throws gives `PROVIDER_FAILED` with its message, and later calls give `MISSING_SERVICE` with the same explanation. A call before any isolate offered the class gives `NOT_READY` with a message that names the class and the module. When the isolate closes its services or detaches, its offers are withdrawn and `polyglue_service_reset_creation` lets the next call create each service it filled again on another isolate. The Dart bridge ABI is 8. Dart Web declares its creators into the JavaScript map on the module's first use after `PolyGlue.load()`, and the WASM glue declares the Dart class.
- In Objective-C, the generated `.mm` file of the interface declares the class from a load-time static object. The creator looks the class up with `objc_getClass`, checks `conformsToProtocol:` and creates it with `[[cls alloc] init]`. A missing class gives `MISSING_SERVICE`, a class that does not conform gives `INCOMPATIBLE_CONTRACT` and an `init` that returns `nil` gives `PROVIDER_FAILED`, each with a message that names the class. An app that links the generated Objective-C from a static archive passes `-ObjC` to the linker.

Status: Kotlin, Java, Swift, Objective-C, Dart, JavaScript, Python and C# create their named implementations, as the Kotlin desktop JVM, the Android emulator and the Java, Swift, Objective-C, Dart, WASM, Python bindings and C# workflows prove with C++ calling the service before any code of that language calls it. The Dart workflow also proves the second creation after a worker isolate closes. The WASM workflow proves the creation in Dart Web, in Chromium. A Swift creation runs on the calling thread, or on the main thread when the interface also has `@swift.main_actor`: a call from another thread waits for the main thread, so the app must never make the main thread wait for that call. The main thread may ask for the same service meanwhile, and then it creates the class itself. The Swift workflow proves both with C++ asking first from a worker thread. A synchronous caller in C, C++, Kotlin, Java, Swift, Objective-C, Python and C# receives the message of a failed creation in its error details, and an async call to a Dart implementation receives it too, while an async call that starts any other creation receives only the status, because starting an operation reports no details. A Python implementation with async operations runs its coroutines on the event loop of the thread that creates it, so a creation on a thread without a running loop fails with `NOT_READY`, which leaves the slot empty for a later call from the loop. A Dart isolate that detaches resets the creations it filled. The other hosts live until the process ends.

### 14.9 Service tests

- Set, get, contains and clear, a reference obtained before the first set and calls on an empty slot.
- Replacement during admitted calls: the running call keeps its implementation, the next call reaches the new one and the old one is released once.
- Observation after set, clear and notify, coalescing, closing from inside a handler and destroy after the last signal.
- Host detach clearing only that host's slots and closing its observations. Isolate restart and a new WASM instance start empty.
- Contract mismatch and implementations from another context.
- A named implementation created once by concurrent first calls, never by `get` or `contains`, not after a `set` or `clear`, and failing, reentrant, empty, unbound and conflicting creations, a creator that is not ready yet and a creation reset after its host left.
- Concurrent set, clear, call, notify and observation close under the thread sanitizer, with every release outside locks.

## 15. Language backends

### 15.1 Common backend contract

Every backend delivers the following together, not as disconnected generators:

- Idiomatic public models, enums, flags, variants, interfaces, callbacks, results and async APIs, with a generated consumer proxy and a provider adapter. Type mappings follow sections 5 and 12 exactly.
- Module-specific output settings from section 6: public import path, package, module or namespace, filenames, prefixes, naming categories and annotations. Dependency artifacts resolve from their defining module.
- Versioned ABI integration, initialization and shutdown, strong and weak handles, explicit cleanup, error translation, async completion, cancellation, callbacks, streams and the optional service registry. No generated API bypasses its documented ownership or thread contract.
- Golden source tests, native compiler or type-checker runs, real provider and consumer execution, both-direction type conformance, lifetime and copy tests, and the sample applications in section 16.
- A target CI job and a language guide whose commands work from a clean checkout.

Each target records its capabilities in the generated source manifest: types, sync and async directions, platform, runtime, scheduler restrictions and zero-copy eligibility. Verified test IDs come only from matching test evidence, never from the renderer (see section 17). Do not introduce a separate capability registry.

Availability constraints are validated against the deployment floor and the actual runtime feature. A conditional method keeps its canonical identity and returns a typed unavailable failure before provider entry when unsupported. It never silently calls a different provider. If a selected target cannot represent a required declaration, the generator rejects the plan. Target-only annotations cannot weaken universal availability, ownership or affinity.

Implementation sharing is mandatory. Use the common support core and selected host helpers (section 11 and the support integration rules below), one primary adapter per host family and one canonical lowering catalog. No duplicate runtime and no interchangeable backend framework.

Each target's conformance job (section 18) covers its specific risks in addition to the shared inventory in section 17:

| Target | Specific conformance focus |
| --- | --- |
| C | GCC, Clang and MSVC C mode, C and C++ header consumers, allocator-failure injection, invalid handles, layout, Windows DLL export/import and calling conventions |
| C++ | GCC, Clang and MSVC, multiple translation units, visibility, debug and release, exception translation, coroutine completion and cancellation races, destruction, reentrancy |
| Java | Pinned JDK and Gradle on three desktop OSes, `-Xcheck:jni`, shared models with Kotlin, forced GC, reference balance, direct buffers, native-thread callbacks, JVM teardown, exact unsigned and Unicode values |
| Kotlin | JVM desktop and Android emulator, Flutter to Kotlin both ways, coroutine cancellation, activity recreation, provider detach, camera buffer release. Android XR separately when available |
| Objective-C | ARC, Swift compiler import, nullability, selector conflicts, autorelease and weak lifetime, block disposal, dispatch queues |
| Swift | Strict concurrency diagnostics, Swift to C++, Objective-C and Dart, continuations, actor dispatch, import names, availability, each Apple SDK recorded individually |
| Python | CPython debug and refcount checks, forced GC, buffer export lifetime, native worker callbacks, interpreter shutdown in subprocesses |
| Dart | Native library load, worker-thread callbacks, multiple isolates, restart, finalizer versus explicit disposal, Dart Web in a real browser |
| Flutter | Android, iOS, macOS, Windows, Linux and Web entries, one Dart consumer against Kotlin, Swift, C++ and JS/WASM providers, reverse calls, lifecycle and restart. Native visionOS Flutter is not claimed without upstream support |
| C# | Pinned SDK on three desktop OSes, GC stress, delegate lifetime, SafeHandle cleanup, struct size and offset assertions, native-thread callbacks, runtime library resolution |
| JS/TS | Node and browser, ESM exports, Promise rejection, BigInt limits, callback roots, explicit disposal, strict `tsc` with negative fixtures plus runtime execution |
| WASM | Pinned Emscripten, memory growth, out-of-bounds checks, copy counts, module destruction and reinitialization, workers when supported, no native pointer reused as a cross-instance handle |

### 15.2 C

**Artifacts:** public `.h` files, generated C or C-compatible bridge source, separate private headers, typed handles and vtables, include guards, export and calling-convention macros and a CMake fragment. Module-specific symbol prefix (`app_domain_`, `app_repo_`), include prefix, header and source paths, snake_case symbols and kebab-case filenames. Public headers compile as C11 and when included from C++. No C++ types leak through.

**Types and memory:** fixed-width integers and explicit UTF-8 pointer/length descriptors. Generated tagged optionals, results and variants. Typed collection descriptors. Opaque interface, weak, operation and subscription handles. Explicit init/destroy for owning values with recursive cleanup on partial conversion failure. Borrowed buffers are scoped. DataRef is retained and released through the ABI. A caller never frees memory allocated by another allocator.

**Provider and consumer:** typed function tables and thin C entry points over shared validation, ownership, invocation and registry logic. There is no separate C core. Async methods return a status and an operation handle and accept typed completion callbacks with user context. Callback argument ownership is defined and completion happens exactly once. Cancellation and subscription disposal are exposed. No exceptions cross C entry points.

```c
/* Illustrative generated API shape. */
polyglue_status app_repo_user_repository_count(app_repo_user_repository *repository, polyglue_int64_completion completion, void *context, polyglue_operation **operation);
```

### 15.3 C++

**Artifacts:** `.hpp`/`.cpp` files, namespace, include prefix, public and private layout, configurable case and affixes (camelCase methods, fields and parameters by default), forward declarations and a CMake fragment. A unified layout includes a self-contained umbrella header. The baseline is C++20. Public headers do not require `std::expected` or C++23. RAII and minimal `co_await`/Result support wrap the common ABI state. There is no general future, coroutine, executor or scheduler framework and no repeated validation at an already validated boundary. Support `[[nodiscard]]`, `[[deprecated]]` and safe `noexcept`.

**Types and memory:** records with value semantics, enums and flags, optional, variant, collections, generated Result, typed references and RAII wrappers. Move ownership when the contract permits. Reference counting never copies buffers. DataView gives span-like scoped access, MutableDataView an exclusive borrow and DataRef a retainable owner. Weak references never resurrect disposed objects.

**Provider and consumer:** generated abstract interface, proxy and native provider adapter. C++ implementations use ordinary virtual methods and can be passed directly without a service slot. Async returns a PolyGlue awaitable with `co_await`, callback completion and cancellation, without a thread per call. Executor behavior and destructor safety are documented. Service slots follow section 14.

```cpp
auto repo = polyglue::ServiceRegistry::get<UserRepository>();
auto users = co_await repo->findAll();
```

### 15.4 Java

**Artifacts:** public classes and interfaces, proxy and provider adapter classes, JNI bridge source and header, package and Java file naming. Every public top-level class uses its required filename. Nullability and deprecation attributes follow an explicit dependency policy. Never add an annotation library implicitly. Java and Kotlin share one JNI root, VM and thread handling, exception translation, canonical conversion and dispatch implementation. Paired Java and Kotlin output shares JVM models by default under section 9.

**Types and memory:** primitive and boxed representations follow section 5. Unsigned values widen or use checked BigInteger. JNI strings convert UTF-16 to canonical UTF-8 and back, never through modified UTF-8 shortcuts that lose NUL or supplementary characters. Global references retain providers, local frames bound references and weak globals serve only explicit weak semantics. Direct buffers are used only when valid native memory and owner lifetime are established. An unrestricted direct ByteBuffer is never exposed as a safe borrowed view.

**Provider and consumer:** CompletableFuture for async, functional interfaces for callbacks, typed stream subscription and a publisher adapter where useful. JNI retains callbacks and providers, attaches foreign threads, checks and translates Java exceptions and releases references on a valid JVM thread. Never cache JNIEnv across threads. No JVM initialization or destruction while adapters remain active. Cancelling the returned CompletableFuture propagates to the native operation under section 13. Provider completion still controls resource lifetime.

```java
UserRepository repo = ServiceRegistry.get(UserRepository.class);
CompletableFuture<List<User>> users = repo.findAll();
```

Status: the `java` target generates final record classes with accessors, `equals`, `hashCode` and `toString`, Java enums, flags classes, interfaces for the interfaces Java implements and abstract classes for call-only ones, Djinni-style static methods, direct interface references and references inside records and optionals in both directions, service slots through `ServiceRegistry.get(Type.class)`, static operations that return a call-only interface with async operations, async operations as `CompletableFuture` in both directions with cancellation of the native operation, `date`, `timestamp` and `duration` as `java.time` values, `uuid` as `java.util.UUID`, unsigned values widened and checked, or `BigInteger` for `uint64`, scalar arrays as Java arrays and lists of scalars, enums, flags, text, bytes, records and nested lists as unmodifiable `java.util.List` values, and sets and maps as unmodifiable `java.util.Set` and `java.util.Map` values, which records deep copy, public constants as `public static final` fields of one constants class with array and `bytes` constants as copying methods, record field defaults through a constructor that takes only the fields without one, variants as abstract sealed classes with one nested final class per case business results as `polyglue.support.PolyGlueResult` in both call directions, and callbacks as functional interfaces: a Java lambda is lent to native code, which may keep it as declared, and a Java implementation receives scoped, one-shot and retained callbacks as lambdas. Java generates single interface inheritance: a derived interface extends its base, a call-only one extends the base class, `Derived.cast(base)` asks the provider whether it offers the derived interface, and a Java object passed as its base binds through the most derived interface it implements. The base can come from another module: a derived interface Java implements extends the public `polyglue.support.PolyGlueInherited` with a `polyglueProvide` default that binds as itself, so dispatch finds the most derived binding with no list in the base module, a call-only class has a protected constructor so a call-only class of another package can extend it, and a service set lends, so a stored proxy keeps its provider. Java has no type aliases, so a generic instance with a `specialize` name is the class of that name, an instance without one is named after its C name, such as `PageProduct`, and two `specialize` names of one instance are rejected. Java passes `CancellationToken` parameters to sync and async calls from `polyglue.support.CancellationSource`, links a declared token of an async call to the source its future cancels, and lends tokens to the sync operations of Java implementations. A stream that a sync operation returns is a `java.util.concurrent.Flow.Publisher` with one subscriber, whose items native code produces on demand. Java passes `DataRef`, `DataView` and `MutableDataView` as a `polyglue.support.PolyGlueData` owner whose storage the JNI glue lends for the call, adopts a returned `DataRef` and carries one in a record field. `ServiceRegistry.notify(Type.class)` signals the observers of a slot, and `ServiceRegistry.observe(Type.class, listener)` runs the listener once at once and after every set, clear and notify on the thread that made the change, until the returned `ServiceChanges` is closed. A module that imports another names its records, enums, flags and interfaces by the dependency's Java package, its codecs also read and write the dependency's records, and the binding classes are public so an importing package can pass references, with `targets.java.include_prefix` publishing the C header for importing modules. Java shares the Kotlin JNI glue and native support, and its own `polyglue.support` runtime in Java binds the same natives, so a Java app needs no Kotlin library. `examples/java` runs on a desktop JVM with CheckJNI in the `java` workflow on Linux and Windows. Java holds weak references, a module that declares Java and Kotlin gives its models to Java, and both share one support runtime in an Android app, which the Android job of the Kotlin workflow builds and runs from `examples/android`.

### 15.5 Kotlin

**Artifacts:** Kotlin classes, interfaces and adapters in `.kt` files, package and Gradle integration snippet. Android output integrates with the consumer's library and JNI setup and never requires an application rewrite. With Java selected, value owners are shared and simple callable names stay identical, in distinct packages when binary identity requires it (section 9). JNI signatures are validated after Kotlin name mangling. `@JvmName`, `@JvmStatic` and `@JvmOverloads` are used only where legal and needed.

**Types and memory:** signed and unsigned Kotlin types, nullable types, sealed Result and variants, independent data models, Kotlin collections and primitive arrays with exact conversion. Class identities are never duplicated. JNI lifetime rules follow Java. DataRef keeps its owner and any direct memory valid across suspension.

**Provider and consumer:** suspend methods, cancellation-aware continuations and Flow for streams. Java CompletableFuture and Kotlin suspend adapt the same core operation and share JNI and model conversion. Cancellation and exceptions map to native terminal states without resuming a continuation twice. Use structured concurrency or a supplied CoroutineScope and dispatcher. No GlobalScope or blocking event loops. Android UI and system APIs dispatch to the main looper only when required. Kotlin providers can be registered or injected and invoked from Dart or C++.

```kotlin
ServiceRegistry.set(UserRepository::class, repositoryImpl)
val users = ServiceRegistry.get(UserRepository::class).findAll()
```

### 15.6 Objective-C

**Artifacts:** prefixed public headers, Objective-C++ `.mm` implementation, umbrella header and `module.modulemap`. Module-specific prefixes (for example `DOM`, `REP`), selectors, naming and `NS_SWIFT_NAME` metadata. Native Apple ownership and dispatch are shared with Swift, but not its public method spelling. Dependency imports use module or header imports. No duplicate type names when Swift wrappers coexist.

**Types and memory:** NSObject models, protocols for interfaces, `NS_ENUM`/`NS_OPTIONS`, Foundation collections and strings, and explicit boxing for optional scalars. Nullability distinguishes an absent value from a runtime error. ARC retains providers and blocks. Opaque contexts use explicit bridge ownership operations. Avoid retain cycles and balance autorelease pools on foreign threads. DataRef is a retained owner wrapper. Using NSData alone does not prove zero-copy. Borrowed view wrappers enforce scope.

**Provider and consumer:** typed protocols and proxy classes, copied completion blocks, typed callbacks and subscription cancellation. Runtime failures use NSError or explicit status and business failures use Result. No NSException crosses the ABI. Completion APIs carry Swift import annotations where valid. Explicit Swift wrappers cover ambiguous optional or error shapes.

```objc
@import AppDomain;

id<REPUserRepository> repo = [REPUserRepositoryService getWithError:&error];
[repo findAllWithCompletion:^(NSArray<DOMUser *> *users, NSError *error) {
    /* Handle completion. */
}];
```

### 15.7 Swift

**Artifacts:** `.swift` contracts, models or re-exports, proxies and adapters, a Package.swift or source integration snippet, module, visibility, prefix and case settings, imports and availability. Native Swift callable contracts are generated and only representable value models and host integration are shared with Objective-C. Swift public names and argument labels are independent (section 7). Mixed output uses one unsuffixed public module by default (section 9). Swift module names are not directory names. Imported Objective-C models and native Swift models never produce two competing canonical types.

**Types and memory:** value types where appropriate, protocols and proxies, optional, enum and OptionSet, tagged variants and Result when Error constraints hold. Exact numeric and time mappings. Checked DataView operations by default, raw `UnsafeRawBufferPointer` only through explicit unsafe scoped access (section 12), owned DataRef and explicit Data copies. ARC and Unmanaged bridge ownership must balance. Never mark arbitrary types `Sendable` or use `@unchecked Sendable` without a documented proof and tests.

**Provider and consumer:** `async throws`, checked continuations with exactly-once resume and cancellation propagation, typed closures, AsyncSequence streams and an explicit executor or actor policy. MainActor is enforced for UI APIs. Instance-only interfaces register or pass protocol references. Mixed static and instance interfaces use a generated owning facade with a nested provider role (section 7). Never block an actor waiting for a callback scheduled on that actor.

```swift
let repo = try ServiceRegistry.get(UserRepository.self)
let users = try await repo.findAll()
```

### 15.8 Python

**Artifacts:** a Python package with explicit public module imports, completely empty `__init__.py` files, `.py` and `.pyi` files, generated proxy and provider wrappers and one CPython extension bridge, with optional `pyproject.toml` integration metadata. Generator dependencies are not runtime dependencies of generated bindings.

**Types and memory:** frozen dataclasses by default, Enum and IntFlag, typed collections, Result and variants, strict numeric range checks, Unicode and bytes. Handle cycles and interpreter shutdown. Own every new and borrowed PyObject reference correctly. DataRef keeps the `Py_buffer` exporter alive through the last owner and the last active access lease and releases on the correct interpreter and thread. A memoryview that escapes a borrowed scope cannot be safely invalidated, so use a checked scoped wrapper or an explicit owned copy.

**Provider and consumer:** consumers and providers use `async def`, the asyncio loop is captured under section 13, native threads schedule thread-safely, and callback roots, async iterators and cancellation are supported. Acquire the correct thread state before calling Python and never call Python after finalization. Respect the GIL or a supported free-threaded build. Use one proven CPython integration rather than selectable ctypes, CFFI or extension alternatives. Supported CPython versions are recorded. Subinterpreters and free-threaded builds are optional until proven and unsupported modes fail clearly.

```python
repo = ServiceRegistry.get(UserRepository)
users = await repo.find_all()
```

Status: the `python` target generates a package of frozen dataclasses, `Enum` and `IntFlag` types, variant case classes and interface classes, with `api.py` re-exports and an empty `__init__.py`, plus the glue of the module over the shared word glue, which becomes a submodule of the one app binary extension module (section 6.9), and the `polyglue_support` runtime with `PolyGlueStatus`, `PolyGlueError` and `ServiceRegistry`. Interfaces Python may implement are abstract base classes bound as providers through one dispatcher that takes the interpreter lock for each call, and the extension releases the lock while native code runs. Buffers follow the Python buffers status of section 12. Static operations, interface values in arguments and results and service slots work in both directions, typed failures carry their error details, public constants are `typing.Final` values of the package with exact literals, and record field defaults are dataclass defaults, with a record that has defaults taking its fields by keyword. `date` is `datetime.date`, `uuid` is `uuid.UUID`, and `timestamp` and `duration` are the exact support wrappers `PolyGlueTimestamp` and `PolyGlueDuration`, because `datetime` and `timedelta` do not cover their range and precision, with checked conversions that reject naive datetimes and never round nanoseconds. Lists and arrays take any `list` or `tuple` and read back as tuples, sets read back as `frozenset` and maps as a read-only `types.MappingProxyType`, and `Result<T, E>` is `Success[T] | Failure[E]` in every position C++ accepts, a generic record instance is a dataclass whose `specialize` names are assignments of the same class, a derived interface is a subclass of its base whose received references become the most derived proxy their provider advertises, a callback is a `Callable` type alias whose Python functions are bound as providers for the call and whose received leases a Python implementation retains only for `@ownership("retained")`, `CancellationToken` is the support class of that name, made by `CancellationSource` through functions of the app binary over the C cancellation ABI, with every element checked before it crosses and the packed layouts of section 5 shared with the other word bridges. `examples/python` runs a Python consumer and Python providers against C++ on CPython 3.12, 3.13, 3.14 and 3.15 in the `python-bindings` workflow on Linux and Windows. A module that imports another refers to the declarations of its dependency through the dependency's package, such as `import framing.bindings as polyglue_import_framing`, and its glue carries the dependency's codecs. The dependency publishes its C header through `targets.cpp.include_prefix`, which the Python glue includes. An operation that returns `Stream<T>`, synchronous or async, returns a `PolyGlueStream[T]` async iterator that subscribes on its first iteration, requests one item at a time, takes each event through the generated glue of its item type and watches the subscription when no event is ready, so a native notification wakes the event loop through `call_soon_threadsafe`. `aclose()`, `async with` and the collector cancel the subscription. A list of interface references crosses as a synchronous argument or result and inside a record, an optional or a result: the glue retains each reference it hands to Python and releases those it retained when the list fails to write, Python lends the references it passes, and the references a Python implementation transfers in its list are released after submit. A Python implementation returns any async iterable for a stream, which a task on the event loop it was set on offers to a new native stream one item at a time, only when the subscriber has demand. A cancellation watch interrupts the iterator while it waits for its own work, so a subscriber that cancels closes it at once, and a loop that closes first ends the stream with `HOST_LOST`. Python streams carry interface references and `DataRef` buffers in both directions, each item holding its own reference. A Python callback returns a stream as an async generator function, and each stream it returns runs on the event loop that was running when the function was passed to native code. The app binary refuses to load in a subinterpreter with an `ImportError`. Subinterpreters and free-threaded builds are planned.

### 15.9 Dart

**Artifacts:** a Dart package with a public barrel export, `lib/src` models, interfaces and proxies, FFI declarations, native asset loading and an optional pubspec. The web implementation is separate and uses conditional imports. A pure Dart target never requires the Flutter SDK and the web build never imports `dart:ffi`. Flutter reuses the generated Dart declarations and adapter plan.

**Types and memory:** BigInt for signed and unsigned 64-bit values by default on every platform. Native-only signed `int` is an explicit opt-in (section 5). Typed data arrays where exact. Immutable models, sealed variants and Result. Native memory uses checked handles. A NativeFinalizer releases a native reference the collector finds unreachable, and `release()` releases one at once. Borrowed TypedData views never outlive the synchronous call. DataRef retains native storage through async work.

**Provider and consumer:** Future and Completer, typed functions, Stream and cancellation. `NativeCallable.listener` wakes the isolate, which runs queued async operations and calls from other threads on its event loop. A call from another thread, including a callback returning void, waits until the isolate has run it and receives its result or failure, and a call on the isolate thread runs inline. Registered providers are rooted in their owning isolate. On detach or hot restart, invalidate registrations, drain or cancel operations and never call into a closed NativeCallable. Completion arguments stay valid until the isolate consumes them.

```dart
final repo = ServiceRegistry.get<UserRepository>();
final users = await repo.findAll();
```

### 15.10 Flutter integration

Status: `targets.flutter` generates one plugin per module, a pubspec and `lib/<package>.dart`, which exports the Dart package of the module and declares no model of its own. All plugins of an app depend on one support plugin, `polyglue_flutter`, which the first module by name without Flutter dependencies owns. Its build hook bundles the app binary for Android, iOS, macOS, Linux and Windows from the folder that the app names in `hooks.user_defines.polyglue_flutter.binaries`, by operating system and architecture, and a missing file fails the build with its path. Without the setting, the app bundles the binary itself. On Android, the support plugin is one library that compiles the JVM support and the Java and Kotlin sources of every module of the invocation, because the Kotlin support is internal to its Gradle module, and it opens the binary with `System.loadLibrary` when an engine attaches, before Dart runs. On Linux, its CMake file links `libgcc_s` before the engine, so C++ exceptions keep working. Apple hosts compile Swift and Objective-C into the app binary, and Windows needs only the bundled library. On the web, the app serves the files of `PolyGlue.load()` from its `web` folder. The plugin keeps no state for an engine: each isolate owns the attachment that its first call opens, and the end of the isolate closes it, so an engine that ends clears only the services its isolates set. `examples/flutter/audio` starts and ends a second engine three times on Android and iOS while a service of the first engine stays, and no primary call uses a MethodChannel. A module with Java or Kotlin that reaches the support plugin of another module is generated from one project file, or generation fails with `FLUTTER_SUPPORT`.

Flutter reuses the generated Dart contracts and emits plugin integration: pubspec, `lib`, Android Gradle and JNI, iOS and macOS Apple integration, Windows and Linux CMake and a web adapter as selected. The plugin owns runtime initialization and attachment tokens, not all application services. One public Dart API is exposed with platform adapters and the portable integer profile whenever Web is selected. Selecting a different adapter never changes a dependency's public signatures.

```text
Flutter/Dart -> FFI -> C ABI -> JNI -> Kotlin provider
Flutter/Dart -> FFI -> C ABI -> Apple adapter -> Swift provider
Kotlin/Swift/C++ -> native adapter -> Dart isolate -> Dart provider
Flutter Web -> JS interop -> WASM/JS provider
```

Kotlin, Java, Swift and Objective-C implementations are real providers, not MethodChannel stubs. Primary ABI calls never depend on MethodChannel, although platform lifecycle mechanisms may be used for loading and registration. A Dart implementation is a real provider too. Native code calls Dart providers asynchronously and async return paths respect isolate affinity. Plugin detach, multiple engines, isolates, activity recreation, background and foreground transitions and hot restart are handled independently. Service slots and callback admission follow section 14, and listeners and subscriptions stay bound to their original providers (section 13). Web uses the JS/WASM implementation. Camera frames reuse DataRef with explicit mapping or copy for non-shareable memory.

A Kotlin provider and a Dart consumer, using the shared domain model and the portable integer profile:

```kotlin
class AndroidUserRepository(private val store: UserStore) : UserRepository {
    override suspend fun findById(id: Long): User? = store.findById(id)

    override suspend fun findAll(): List<User> = store.findAll()

    override suspend fun count(): Long = store.count()
}

ServiceRegistry.set(UserRepository::class, AndroidUserRepository(store))
```

```dart
final repository = ServiceRegistry.get<UserRepository>();
final users = await repository.findAll();
final user = await repository.findById(BigInt.from(10));
```

The same Dart code consumes a Swift provider on Apple platforms, or receives the repository by direct injection. All examples run through generated adapters. Snippets alone do not satisfy acceptance.

### 15.11 C#

**Artifacts:** `.cs` models, interfaces, proxies, native interop declarations, namespace and assembly settings, and the MSBuild file a project imports. PascalCase types and methods by default. `Async` is the default suffix only for genuinely asynchronous operations and can be disabled. The `I` interface prefix is opt-in. One generated .NET interop strategy is used per supported .NET version and platform, never selectable equivalent engines. Task, cancellation and SafeHandle adapt shared runtime state. Calling convention, StructLayout and field sizes are validated. C# bool and string layouts are never assumed to match the C ABI.

**Types and memory:** exact signed and unsigned primitives, immutable record models, nullable optionals with boxing only where necessary, generated Result and variants and read-only collections. SafeHandle or an equivalent owns references, with explicit IDisposable. Delegates and GCHandles for provider callbacks stay rooted until native operations drain. Borrowed access is checked by default and scoped unsafe Span interop is used only when the lease cannot escape. DataRef enables async use. Pinning and copies are explicit. No pointer to movable managed memory survives its pin scope.

**Provider and consumer:** `Task<T>` and Task for async, typed delegates, IAsyncEnumerable and a CancellationToken adapter, with exactly-once completion and asynchronous continuation scheduling where needed. Cancellation never releases active native resources early. Use stable unmanaged entry points or rooted delegates. Exceptions never cross the ABI. Supported .NET hosting and NativeAOT modes are specified separately and arbitrary embedding is not assumed.

```csharp
ServiceRegistry.Set<UserRepository>(implementation);
var repo = ServiceRegistry.Get<UserRepository>();
var users = await repo.FindAllAsync();
```

Status: the `csharp` target generates C# 11 sources for .NET 11 with one P/Invoke strategy: `LibraryImport` over a generated native glue file that the consumer links into one native library together with the C++ implementation. Each bundle has a `polyglue-integration.props` that adds its sources and, once per project, the C# runtime, allows unsafe code and sets `targets.csharp.assembly`. The build fails when two bundles need different runtimes or name different assemblies. Records are immutable sealed records that copy byte arrays, enums and flags are checked in both directions, and optionals are nullable. An interface C# implements is a public interface, and one implemented only in other languages is a sealed `IDisposable` class whose `SafeHandle` owner releases the native reference. Static operations on C++ interfaces, interface references as direct arguments and results, service slots through `ServiceRegistry` with `Notify` and an `Observe` that returns a disposable `ServiceChanges`, async operations C# calls as `Task` with a `CancellationToken` and implements as methods that return a `Task` and receive a token the caller's cancellation cancels through the execution watch, constants and failures as `PolyGlueException` with a `PolyGlueStatus` work, and the `csharp` workflow runs the example on Linux, macOS and Windows. Scalar arrays, and lists of numbers, `bool`, enums or flags, are copied `T[]` arrays, other lists are `IReadOnlyList<T>`, sets are `IReadOnlySet<T>` and maps are `IReadOnlyDictionary<K, V>`, each crossing as one packed byte slot in the layouts the other word bridges share, with every element checked and a duplicate key rejected, and a record keeps its own read-only copy of each collection. `date` is `DateOnly`, `uuid` is `Guid`, and `timestamp` and `duration` are the exact support wrappers `PolyGlueTimestamp` and `PolyGlueDuration`, whose conversions to `DateTimeOffset` and `TimeSpan` throw instead of rounding. `Result<T, E>` is the support record `PolyGlueResult<T, E>`, built with `Success` and `Failure`, with `PolyGlueUnit` for a `void` success, as a result, an argument, a record field and inside optionals and lists. A `variant` is an abstract record with a private constructor whose cases are sealed records nested in it, each holding its payload as `Value`, so C# pattern matching reads it and an unknown case tag is an invalid descriptor. C# has no type aliases, so as in Java a generic instance is one sealed record named after its `specialize` name, or after its arguments such as `PageString`, and two `specialize` names for one instance are rejected. Generated code names every type by its full name, so a member, a parameter, a variant case or an imported type may repeat it. `@csharp.name` renames every C# declaration, member and parameter, and a record constructor names its parameters after the C# field names. A `CancellationToken` parameter is `System.Threading.CancellationToken`: a caller's token is linked to a native source for a synchronous call or until an async operation settles, a token cancelled before a synchronous call stops it with `Cancelled`, a C# implementation receives a token that a native subscription cancels until its call returns, and a declared token on an async operation also cancels the operation in place of the trailing `cancellationToken`. A derived interface is a C# interface that extends its base interface, or a class that extends the class of a base C# only calls, and C# implements a derived interface only when it can implement every interface it inherits. A received reference becomes the most derived type its provider supports, and a C# object passed or stored as a base binds as the most derived interface it implements, so C++ casts it down. The base can come from another module: each module's generated module initializer registers its derived interfaces in the support `PolyGlueDescendants` under every base they inherit, so receiving, lending and storing a base consult every module, deepest first, and a proxy or call-only class of any module is recognized through the internal `PolyGlueHeld` interface. A call-only class is no longer sealed, and its internal constructor keeps every other assembly from creating one. Interface references cross inside records, variants, optionals and `Result` values in both directions: a caller lends the references it passes through its call and retains those it reads from a result, whose own references are then released even when C# cannot read the result. A C# implementation retains what it receives, and native code takes over what it returns only once the whole result is written. A record with declared field defaults has a second constructor that takes only its required fields, and constants of every kind are generated: `const` where C# allows it, read-only fields for floats, optionals and lists, and read-only spans for arrays and bytes. Modules import the declarations of other modules, each in its own namespace and compiled into one assembly. Callbacks are delegates with scoped, retained and one-shot lifetimes in both directions. Callers share buffers with native code through `PolyGlueData` (section 12). A `Stream<T>` result is a `PolyGlue.PolyGlueStream<T>`, an `IAsyncEnumerable<T>` that owns the source until the enumeration subscribes, requests one item at a time, waits for an event through a one-shot native watch without blocking a thread and decodes each item while its event lives. Leaving the loop, `Dispose()`, the finalizer and the enumeration's cancellation token cancel the subscription, so the producer stops. Stream items may be interface references and `DataRef` buffers, which C# retains while it decodes each event, so it keeps them after the loop. An interface that C# implements declares a stream result as an `IAsyncEnumerable<T>`: the glue creates a native stream in the process runtime, hands its source to the caller and pumps the iterator on .NET continuations, asking for the next item only after a producer watch reports demand, offering each item through a call that lends its references, ending the stream with the status of a `PolyGlueException` or `ProviderFailed` and disposing the iterator when the subscriber cancels. A producer cancellation watch cancels the token the iterator's enumerator receives, so an iterator that waits for its own source stops at once. Async operations carry references inside their values, as on every managed target.

### 15.12 JavaScript

**Artifacts:** ESM `.js` modules, a loader, `package.json` exports metadata, a public entry point and generated proxies and providers. Module name, import policy, names, layout and file extension are configurable. Browser and Node integration are separate capabilities. JavaScript output never needs the TypeScript compiler at runtime.

**Types and memory:** checked Number for small integers, BigInt for exact 64-bit values, UTF-16 validation, Uint8Array for copied bytes, Map and Set, tagged results and variants, and runtime validation because JS is dynamic. A FinalizationRegistry releases every native reference token the collector finds unreachable, and `release()` releases one at once for a heavy resource. DataRef and views use the selected WASM core and its lease mechanism (section 12). Host-backed storage needs a proven adapter to the same core. Ordinary value models need no runtime initialization.

**Provider and consumer:** Promise, runtime-checked callables, AsyncIterable, an AbortSignal adapter and provider registration. JS references stay rooted while native handles live. Calls after module teardown are rejected. Synchronous reentrancy and microtask completion are handled. Workers are used only with an explicit transfer contract and raw pointers never cross workers.

```javascript
const repo = ServiceRegistry.get(UserRepository);
const users = await repo.findAll();
```

### 15.13 TypeScript

**Artifacts:** `.d.ts` declarations for the same emitted ESM runtime, `types` metadata, per-module public imports and type-only imports. When JavaScript output is shared, declarations are generated once with no duplicate runtime classes or export collisions. Strict mode, no implicit `any` in public contracts and explicit module resolution.

**Types and memory:** mappings match the JavaScript runtime exactly. Read-only models, tagged unions, `bigint`, typed arrays and explicit nullable states. Declarations never replace runtime validation and never claim the type checker enforces lifetime of escaped views.

**Provider and consumer:** typed interfaces, `Promise<T>`, `AsyncIterable<T>`, callback signatures, AbortSignal and typed service access. Declarations match real runtime exports. A same-name value export (for example `UserRepository`) sits beside the interface in the value namespace and carries the typed descriptor and static members. No separate descriptor-named public symbol is needed.

```typescript
const repo: UserRepository = ServiceRegistry.get(UserRepository);
const users: ReadonlyArray<User> = await repo.findAll();
```

### 15.14 WebAssembly

WebAssembly is a compilation and execution target for the same native core, not another IDL language. JS, TS and Dart Web use the same host bridge and an explicitly selected instance. There is no duplicate pure-JS core. Single-threaded WASM is the baseline and threaded WASM is an optional capability.

**Artifacts:** a generated C/C++ WASM adapter, exported functions, Emscripten integration snippet, JS loader and TypeScript declarations. Output, include prefix, module name, environment (browser or Node) and exports are configurable. Memory, thread and compiler options belong to the consumer's CMake/Emscripten setup. Avoid Embind or other dependencies when the typed C ABI plus generated JS suffices.

**Types and memory:** a fixed WASM ABI with validated pointer, length and linear-memory bounds, and exact i64/BigInt conversion. Views of `WebAssembly.Memory` may go stale after growth, so pin or prohibit growth during a borrow, or reacquire through a checked owner and offset. Never expose a stale view as valid. DataRef may keep a linear-memory allocation alive but cannot prevent arbitrary JS buffer detach unless policy enforces it. Shared memory, threads and cross-origin isolation are separate from the baseline.

**Provider and consumer:** JS and TS implement interfaces consumed from WASM and vice versa, with a Promise-based async bridge and rooted callbacks. The browser main thread never blocks to emulate synchronous completion. Cancellation and teardown release both native and JS references.

### 15.15 Platform specifics and runtime paths

| Platform | Toolchain and execution | Lifecycle and sample requirements |
| --- | --- | --- |
| Linux | GCC/Clang, shared libraries, native runtimes | Loader path, headless fixture |
| Windows | MSVC and supported Clang, DLL imports/exports | CRT allocator pairing, architecture, native library discovery |
| macOS | Clang, Xcode, SwiftPM, desktop runtimes | ARC, native UI |
| Android | NDK/Gradle, ARM64 and emulator ABI, instrumented tests | JNI, app lifecycle, permissions |
| Android XR | XR SDK-compatible build and emulator or device | XR lifecycle, available sensors and camera. No false hardware claim |
| iOS/iPadOS | Xcode simulator | ARC, main actor, app lifecycle, permissions |
| tvOS | SDK build and simulator | Remote input, image fixture when no camera |
| watchOS | SDK build and simulator | Watch app lifecycle, constrained resources, no camera claim |
| visionOS | SDK build and simulator, device where hardware is required | Native Swift/Objective-C/C++ bridge, actor lifecycle, camera entitlement constraints |
| Mac Catalyst | Catalyst SDK build and native execution | Distinct from macOS, availability and lifecycle |
| Web | Browser and Node | Permissions, CORS, event loop, WASM memory limits, Node fixture |

Tests never depend on a physical device. They run on hosts, simulators and emulators, and grayscale computation and buffer transfer are proven with fixtures. Every supported platform builds and executes at least its applicable conformance cases.

Adapters connect runtimes only when both can be loaded and safely called in the same execution context. A browser WASM instance has its own memory and context and a native process handle never crosses into it.

```mermaid
flowchart TD
    Core["Shared native C ABI and runtime"] <-->|Native API| C["C and C++"]
    Core <-->|JNI| JVM["Java and Kotlin"]
    Core <-->|Apple adapter| Apple["Objective-C and Swift"]
    Core <-->|CPython adapter| Py["Python"]
    Core <-->|FFI| Dart["Dart and Flutter native"]
    Core <-->|P/Invoke or hosting adapter| NET["C#"]
    Wasm["C ABI compiled into WASM instance"] <-->|WASM adapter| Web["JavaScript and TypeScript"]
    Web <-->|JS interop| DartWeb["Dart and Flutter Web"]
```

### 15.16 Host attachment and disposal

Every target exposes the same service slot and subscription semantics, but the host supplies its real execution domain and lifecycle. Setting a service never grants permission to invoke it on an arbitrary thread. A service reference may reach a different attachment between invocations, so the selected method's executor requirements are validated on every invocation. A synchronous method stays synchronous. Reaching a Dart or UI-bound implementation never permits blocking a native thread on another event loop or silently converting the signature to async. The unsupported crossing is reported. Services set by native, platform and Flutter layers alike should use async contracts or implementations that accept calls on any thread.

| Host | Attachment and references | Required teardown |
| --- | --- | --- |
| C / C++ | The process runtime, vtables and opaque handles, RAII in C++ | Clear its services and drain native calls before unloading code |
| Java / Kotlin | One JVM attachment with valid JNI thread access and rooted objects, shared by Java and Kotlin | Release global references on a valid JVM thread. Activity recreation does not close the VM |
| Objective-C / Swift | Apple adapter attachment, ARC roots, documented queues and actors | Drain closures, continuations and releases before detach. Never block an actor needed by cleanup |
| Python | Per-interpreter attachment with thread state and event loop. No cross-interpreter pointers | Stop admissions and release roots while the interpreter is available. Interpreter shutdown is not service removal |
| C# | Managed attachment, rooted delegates and GCHandles, SafeHandle owners | Dispose handles and drain callbacks before unloading managed or native code |
| Dart native / Flutter | One attachment per isolate, plugin ownership distinct from the native core | Revoke the old isolate generation and drain envelopes before closing callback entry points |
| JavaScript / TypeScript | Bound to the intended WASM instance, event loop and realm | Release roots and reject stale dispatch before destroying the instance |
| Dart / Flutter Web | JS interop on the same WASM runtime, with its own closable Dart attachment | Clear the slots Dart set without touching JS or C++ services. Page unload cannot be assumed to finish async cleanup |

**Flutter startup and teardown.** The Flutter engine, the platform layer and the C++ core share the process runtime of section 14.3. The C++ core sets its services when the application calls its own startup function. The Kotlin or Swift layer and each Dart isolate attach to the same runtime and may set the same interfaces, and the last set wins. Loading a plugin or receiving a lifecycle event never sets a service.

A controlled detach stops new work for the attachment, clears the slots whose implementation it hosts, closes its observations and cancels its subscriptions. A cleared slot stays empty until a layer sets it again. The dispatcher and NativeCallable resources stay valid until admitted work and release envelopes are accounted for, and closing the Dart entry point is the final step. Never wait synchronously on the UI isolate for work scheduled back to it. Without a cooperative pre-destruction drain, the revocation and failure-reporting rules of section 11 apply, and a later initialization event does not prove old callbacks drained. A new isolate never reuses an old dispatcher or generation. Activity recreation and background transitions keep services whose hosts remain live.

**Browser startup and teardown.** The application loads one WASM core through the generated loader, and JS/TS and Flutter Web share its process runtime, never separate modules or duplicate JS service maps. Callback identities and generation checks survive memory growth. Disposing the Dart application clears the slots Dart set while the WASM runtime survives. A page reload creates a new runtime with empty slots.

```mermaid
sequenceDiagram
    participant N as Shared native or WASM core
    participant P as Platform adapter
    participant D as Dart attachment
    N->>N: Create the process runtime and set the C++ service
    P->>N: Attach and set the platform service
    D->>N: Attach new generation and set the Dart service
    N->>D: Admit async call with owning envelope
    D-->>N: Typed completion
    D->>N: Begin attachment close
    N->>N: Clear the slots Dart set and signal observers
    P->>N: Set the platform service again
    N->>P: New invocation
    P-->>N: Typed result
    N-->>D: Drain affected execution and releases
    D->>D: Close host dispatcher when safe
```

### 15.17 Generated source and support integration

The generator emits the binding sources, the generated source manifest and ordinary integration metadata for the selected targets. The manifest fingerprints the sources, effective settings, resolved dependencies, generated files and the required support resources. Build graphs, toolchain flags, dependencies, package versions and distribution belong to the consumer. Integration files never fetch dependencies, invoke tools or rewrite consumer project files. Generated sources and the version-matched support compile offline after relocation, without Python.

**Support tree.** One handwritten `support/` tree. `support/cmake/support-lib.cmake` validates the target and selects components, and `support/CMakeLists.txt` creates the core only when needed. Every native component owns `cmake/module.cmake` plus `include/` and `src/` as needed. Managed-only helpers use their ecosystem source sets. No plugin mechanism or second native build system.

**CMake integration.** The generated `polyglue-integration.cmake` calls `polyglue_attach_support(target COMPONENTS <ids...>)` once, then attaches the selected modules' generated fragments in dependency order. The compiler supplies bridge IDs, not support filenames. A user-owned implementation fragment adds handwritten files. Each component fragment lists explicit sources, headers, include directories, compile requirements and link dependencies, attaches only to the given target, and never runs Python, downloads, scans user sources or uses recursive globs.

```cmake
add_library(example SHARED)
include("${POLYGLUE_INTEGRATION_FILE}")
polyglue_attach_generated(example)
```

| Component | Requirements |
| --- | --- |
| core + c | Runtime owner: C++20 core and C ABI entry points. Borrower: ABI declarations only. No managed SDK |
| cpp | C++ APIs and reusable native helpers, also when another bridge needs them |
| jni | One Java/Kotlin bridge with Android NDK or desktop JDK headers |
| objc | One Objective-C/Swift bridge with the Apple SDK, ARC, blocks and required frameworks |
| python | CPython bridge with target development headers and extension or embedding linkage |
| dart / dotnet | Native Dart/Flutter FFI or C# glue when needed, with no managed SDK unless embedding requires it |
| wasm | JS/TS and Dart/Flutter Web, Emscripten WASM32 with matching memory, thread and exception profile |

Only required components and their dependencies are selected. Flutter FFI alone does not select JNI or Objective-C, but real plugin glue may. Selection reads the consumer's actual target properties, compiler target, Android ABI and API, Apple SDK and variant or Emscripten profile, uses target SDK paths in cross builds, and requires explicit input when the toolchain cannot identify a capability. There is no host fallback and no cross-target interpreter execution.

**CMake rules.** Use target-scoped commands (`target_sources`, `target_include_directories`, `target_compile_features`, `target_link_libraries` and similar) with sources and private headers PRIVATE and paths resolved from `CMAKE_CURRENT_LIST_DIR`. Public C11 and C++20 headers compile on their own and private SDK headers stay private. No compilable `INTERFACE_SOURCES`. PIC, CRT/STL, exception, visibility and sanitizer settings stay consistent with the consumer. Never change parent flags, toolchain, `BUILD_SHARED_LIBS`, output paths or version. Components are deduplicated per target. Identical repeated attachment is a no-op, while conflicting attachment fails. Primary targets are buildable libraries or WASM executables.

**Core linkage.** The core target is `polyglue-runtime`, aliased `polyglue::runtime`. The `POLYGLUE_CORE_MODE` target property selects:

| Mode | Behavior |
| --- | --- |
| embedded (default) | Link the static core into the final native image. Static intermediate archives carry the transitive core dependency |
| shared | Link an explicitly supplied compatible shared core supplied by the consumer |
| borrowed | Use matching ABI declarations and host helpers, routing all calls through the supplied bootstrap table, with no local core or direct core-symbol imports |

A core is reused only with matching ABI profile, support identity and dependencies, and each final image has exactly one canonical core. Distinct embedded images are isolated and cooperating images share the real owner and context without symbol interposition. Each loader symbol (for example `JNI_OnLoad`) has one definition per image and never performs business initialization. WASM embeds its core in the final module.

The consumer never lists support files manually. The generator wheel and sdist ship the canonical support tree, the generator materializes it as immutable owned output and rejects missing, modified or escaping paths. Changed support resources require a new identity. Support integration cases are in section 17.

Status: every C, C++, Objective-C, Kotlin, Dart and WASM bundle has a `polyglue-integration.cmake` that includes `support/cmake/support-lib.cmake` and defines `polyglue_attach_<module>(target)` and `polyglue_attach_generated(target)`. They attach the generated sources and include folders of the bundles that fit the target and call `polyglue_attach_support(target COMPONENTS ...)` with only the components the target needs, which adds the core once per build and links the component targets. Repeating an attachment is a no-op, a second support tree with another identity stops the configure step, and a relocated bundle builds with CMake alone, proven by the CXX workflow. The `POLYGLUE_CORE_MODE` target property accepts `embedded`, the default, `shared` and `borrowed`, and a target whose mode disagrees with the core already in the build stops the configure step. A borrowed build also has `polyglue::owner`, the static core an owner image of the same build links to hand its table to borrowed libraries. Each integration file registers its module and language, so a build can include every language of a module. `polyglue_attach_<module>(target)` attaches the included languages that fit the platform of the toolchain and the type and linked libraries of the target, prints the ones it left out with the reason and stops the configure step when none fits. Python needs an extension module or a target linked with `Python3::Python`, Java and Kotlin a platform with a JVM, Objective-C an Apple platform and the web Emscripten. `polyglue_attach_language(target module language)` attaches one language without that choice. A missing SDK, such as a desktop JDK for JNI, stops the configure step and never drops a language. The CXX, WASM, Objective-C and Kotlin workflows build one consumer that includes nine languages on Linux, macOS, iOS, Android and the web. Attaching the dependencies of an importing module is left to the consumer.

## 16. Example applications

### 16.1 Shared modules

```text
examples/
├── polyglue.yaml
├── accounts/
│   ├── domain/
│   ├── repository/
│   └── <one directory per language>
├── camera/
├── http/
│   ├── blocking/
│   └── transport/
├── subscriptions/
└── <one directory per target or platform>
```

The project `examples/polyglue.yaml` lists the shared modules: the user domain and its repository with the sign-in, the camera filter, the two HTTP contracts and the subscriptions. Each scenario folder holds its IDL, its one implementation and a small app per language that calls or implements it.

Every target has runnable provider and consumer examples, with simple UI on relevant platforms and CLI equivalents on headless targets. All bridges come from the generator and business logic is handwritten. The HTTP, camera/grayscale and login scenarios share IDL, deterministic fixtures, domain data and assertions. Platform UI, transport and device access stay native where needed. Business logic is not replicated in every language. Each language still acts as both consumer and provider where supported, through small native providers. The conformance suite, not the UI demos, covers the full type and pair matrix.

Status: `examples/polyglue.yaml` lists six shared modules that compile into one app binary, `samples_native`. The workflow of every language generates the accounts from it. The camera, HTTP and subscriptions checks generate from it too, or from the project of a larger app that lists them beside modules of its own, such as `examples/python/polyglue.yaml`. The C++ side of each scenario exists once, and a language directory holds only calls, checks and the providers that language is meant to implement. The other example modules are fixtures of one generator feature or one platform and stay beside their checks.

### 16.2 HTTP client

```text
record HttpHeader {
    name: string;
    value: string;
}

record HttpRequest {
    url: string;
    method: string;
    headers: list<HttpHeader>;
    body: optional<DataRef>;
}

record HttpResponse {
    status: int32;
    headers: list<HttpHeader>;
    body: DataRef;
}

interface HttpClient {
    async request(input: HttpRequest): HttpResponse;
}
```

The sample sends a real HTTPS request to `https://httpbin.org/get` or `/post` through a provider in a different runtime and displays status, headers and body. Headers are a list so repeated fields such as Set-Cookie survive. Case-insensitive header matching belongs to the HTTP implementation, not IDL string equality. Browser Fetch may hide or combine headers and never exposes Set-Cookie, so the browser provider returns only headers Fetch actually exposes and obeys CORS. Never invent hidden headers or split combined values heuristically. A non-success HTTP status is a response, not an ABI failure. A transport failure is an invocation error. Deterministic CI uses a local HTTP fixture with the same contract. A separate live smoke checks the public service and routine tests never depend on public network access.

**Execution.** `HttpClient.request` is always async at the PolyGlue boundary. The provider uses nonblocking I/O (preferred) or an explicitly configured bounded blocking-worker executor. A thread per request is neither required nor the default. The core contains no HTTP implementation. The example supplies transport and session lifetime, and a provider owns and closes only its own session. A provider on a different executor never changes the caller's signature. A deliberately synchronous blocking client on application-owned threads is a separate contract (section 13).

Consumers call the operation through their native async form (`co_await`, CompletableFuture, suspend, completion block, `async`/`await`, Promise or a typed C start with an owning operation handle) and never block a UI loop or a JS import waiting for the result. Providers use real platform transports, never synchronous HTTP wrapped in a completed future. Examples are `HttpClient.sendAsync` on desktop Java (not assumed on Android), an async client or injected IO executor on Android (suspend alone does not move blocking I/O), URLSession on Apple, `dart:io` on Dart native, browser transport on Flutter Web, `HttpClient.SendAsync` on .NET without `Task.Run`, Fetch with AbortController in JS/TS, and an async transport or bounded worker in Python and C/C++. The transport dependency belongs to the sample, not the runtime.

**Ownership.** Request headers are a validated ordered snapshot. An absent body differs from a present empty body. A retained reference does not freeze mutable storage, so a stable upload retains immutable or exclusively transferred storage, or snapshots mutable input before transport starts. No scoped view, mutable borrow or movable pin crosses network suspension. Copies required by an HTTP API happen explicitly at the provider boundary and end-to-end zero-copy is not advertised. The response body is a fully initialized owning DataRef, including empty responses. On failure, partial bytes and transport resources are released. Internal chunked reads accumulate within a configured response budget, or the contract declares a separate `Stream<DataRef>` API. Length arithmetic and limits are checked before allocation and Content-Length is not trusted alone. DNS, TLS, connection failures and timeouts are typed invocation failures with safe details, never a fabricated status zero, and credentials and bodies are never logged.

**Cancellation and deadline.** Cancellation requests transport cancellation through the platform API. If the API cannot interrupt reliably, provider, client, body and code leases stay until I/O completes. A cancelled response is released once and never delivered as success. Where the native awaitable has no cancel method (Dart Future, JS Promise, .NET Task, Objective-C block), the ordinary signature is kept and an explicitly requested cancellable-start companion or an IDL CancellationToken is used, reusing the same operation. Undeclared parameters are never injected and cancellation is never inferred from dropping an awaitable.

The sample sets an explicit monotonic provider deadline (default 30 seconds, no universal runtime timeout) covering queued accepted time, connect, send and body acquisition. The adapter keeps the deadline with the operation and can expire accepted work before provider entry without a saturated business queue. A caller-side await timeout is separate. Timeout and cancellation race to one atomic terminal winner. Requests are never retried automatically.

```mermaid
sequenceDiagram
    participant C as Consumer executor
    participant R as PolyGlue context
    participant P as Provider executor
    participant IO as HTTP transport
    C->>R: Capture request and owning body
    R->>R: Reserve and accept selected provider
    R->>P: Dispatch owning envelope
    P->>IO: Start async I/O or explicit bounded worker
    Note over C,IO: Consumer remains responsive, no mandatory per-call thread
    alt Normal response
        IO-->>P: HTTP status, headers and body
        P->>R: Complete with owned response
        R-->>C: Deliver on allowed consumer domain
    else Cancellation or deadline
        C->>R: Cancel request (or provider deadline expires)
        R->>P: Request transport stop
        P->>IO: Cooperative cancellation
        R-->>C: One terminal cancellation or timeout
        IO-->>P: Actual completion or abort
        P->>R: Release execution and any late result
    end
    R->>R: Drain actual execution and required releases
```

**Tests.** The request runs native to managed, managed to native, platform to Dart and JS/WASM in both directions where supported, against a local server that delays, sends partial chunks, repeated headers, empty bodies and error statuses, and disconnects at known barriers. A UI or event-loop heartbeat progresses while a request is pending, and executor identity is asserted at provider entry, completion and cleanup. Worker saturation, cancellation during a running worker, detach during I/O, late responses and duplicate completion leave no stale callback, unbounded queue, deadlock or retained owner. The cases are listed in section 17.

Status: `examples/http` has a C++ HTTP/1.1 client on one I/O thread with chunked and length bodies, deadlines and cancellation, a C caller and a local fixture server, and the on-demand `HTTP live` workflow sends a GET to `http://httpbin.org/get` and reports a network failure apart from the local checks. `examples/http/transport` turns the roles around: `HttpTransport` is implemented over URLSession in Swift, NSURLSession in Objective-C, `java.net.http.HttpClient` in Kotlin and Java, `dart:io` in Dart, `fetch` in JS/TS, `HttpClient` in C# and asyncio streams in Python, and a C++ coroutine drives the fixture cases through each one. The transports speak plain HTTP without TLS.

### 16.3 Camera and grayscale

```text
enum PixelFormat {
    RGBA8 = 1,
    BGRA8 = 2,
    RGB8 = 3
}

record CameraFrame {
    width: int32;
    height: int32;
    stride: int32;
    capturedAt: timestamp;
    format: PixelFormat;
    data: DataRef;
}

interface Camera {
    async start(): void;
    async stop(): void;
    async frames(): Stream<CameraFrame>;
}

interface ImageProcessor {
    process(data: DataView): DataRef;
    processInPlace(data: MutableDataView): void;
    async grayscale(frame: CameraFrame): CameraFrame;
}
```

The sample passes a retained CPU-accessible frame to a provider in another language and converts it to grayscale. It accepts RGB8, RGBA8 and BGRA8 with byte stride and normalizes orientation before crossing the boundary. The calculation is `gray = (77 * red + 150 * green + 29 * blue + 128) >> 8`. RGB channels are set to gray, alpha is preserved and row padding is unchanged. Dimensions, bytes per pixel, stride and buffer bounds are checked. YUV or GPU conversion is explicit in the capture adapter, and unsupported formats are rejected. The tests use known-pixel fixtures, padded strides, odd sizes and invalid inputs and check exact output and copy counts on every target. They never depend on a camera or a physical device.

### 16.4 Fake login and repository

A login form or CLI submits fictional credentials to the Auth provider from the Result example in section 5 running in another runtime, and receives a populated User with id, name, email, loggedIn and status. One fixed fictional account plus an invalid-credentials case. No server, account database or authentication framework. Invalid credentials return a typed LoginError. Passwords are never logged. The sample also exercises the async repository methods from section 4 returning records, lists, optionals, integers, bool and void.

Status: `examples/accounts` is this fixture as two modules, `domain` with `User` and `UserStatus` and `repository` with the async `UserRepository` and `Auth`, implemented in C++ over an in-memory store with one fictional account. A CLI check in C, C++, Swift, Objective-C, Kotlin, Java, Dart, JavaScript with strict TypeScript, Python and C# signs in, receives the typed refusal, runs every repository operation and, except in JavaScript, counts the users again from a thread or isolate the check creates. The C, C++, Swift, Objective-C, Kotlin, Java, Dart, WASM, Python bindings and C# workflows run it. No check prints a password.

### 16.5 Cross-language acceptance

Every language has a documented cross-language caller and implementation with repeatable commands: Flutter Android to Kotlin, Apple to Swift, native to Dart callback and provider, JVM to C++, Python to C++, C# to C++, JS to WASM and their supported reverse directions. Switching providers never modifies the consumer. The three-layer registration example from section 14 (C++, then platform, then Dart) runs on Android (C++/Kotlin/Dart), Apple (C++/Swift/Dart) and browser (C++ WASM/JS/Dart Web), including hidden override removal before restoration, destructive Replace and independent attachment teardown. Single-listener replacement, two independent subscriptions, explicit cancellation and stream rebinding without implicit migration follow section 13.

## 17. Test specification

### 17.1 Test design policy

Tests verify real contracts and credible failure modes. Each test names a public behavior, invariant, boundary, platform integration risk or observed defect and fails when it breaks. Use real generated adapters and real runtimes. No trivial getter tests, duplicate assertions across suites, arbitrary sleeps, unreachable invented cases or matrices grown only to raise counts.

Use the smallest fixture set that proves every supported type, direction and distinct behavior. Share IDL, expected values, invalid inputs and race barriers across languages through one case catalog, where one test may satisfy several requirements. Do not multiply every scalar by every annotation, OS, compiler and scheduler when they exercise the same code path. Do test each distinct adapter, ABI, loader and host lifecycle. Never omit a required type, direction or failure mode to save time. There is no second test or evidence framework per backend or chapter.

A real bug gets a regression test at the lowest useful boundary, plus integration coverage when it crosses layers, unless an existing test already proves the failure and fix. Prefer deterministic barriers, injected failures, local fixtures and bounded property tests. Keep stress, fuzz and sanitizer runs purposeful and time-bounded.

The acceptance standard is complete coverage of the finite declared case inventory, reproducible evidence and zero known blocking defects. No finite suite proves the absence of all defects. Failing or skipped required tests are never hidden.

### 17.2 Python generator coverage

All first-party production files under `src/polyglue` reach 100% statement and 100% branch coverage, including CLI, parser, configuration, resolution, IR, mappings, naming, annotations, manifests, diagnostics, backends, template rendering, output transactions, resource loading and unimported modules. No omit patterns, `pragma: no cover`, exclusions of `__main__` or platform branches, fake assertions or meaningless execution. Remove unreachable code or make valid failures injectable. Third-party code and generated consumer source are outside this gate and are tested by generated-code conformance.

Use pytest, pytest-cov and coverage.py branch measurement in an independent generator job without native SDKs. Tool and OS test doubles cover generator planning and errors, never native compatibility. Combine only fresh same-revision subprocess data. Fail on any missing line or branch, missing production file, failing suite or zero tests, checking exact `missing_lines`, `missing_branches` and file inventory rather than rounded percentages. Retain terminal, JSON and XML reports. Local and CI gates are identical.

```bash
make test
```

Every grammar, type, annotation, configuration and lowering path has valid and invalid generation fixtures with deterministic output. Templates are proven by generation fixtures and compiled output. Coverage and conformance are independent gates and neither substitutes for the other.

### 17.3 Compiler, configuration and output tests

The same compiler runs through its Python API and the installed CLI. Golden files assert representative syntax and byte stability. Independently written semantic, ABI and signature expectations, negative compiler tests and real execution catch adapters that agree with each other but are wrong.

| Case ID | Required evidence |
| --- | --- |
| generator.frontend | Every declared syntax form, typed literal and default, source span, file-local import, visibility, overload, inheritance, generic and external representation. IDL files take their module from the selecting YAML manifest. Invalid UTF-8 and YAML, cycles and bounded expansion |
| generator.canonical-plan | Consumer and provider plans and nested types share operation IDs, ordered parameters, lowering and ownership. ABI layouts and boundary errors are verified with native compilers |
| generator.artifact-closure | Public type reachability, shared Java/Kotlin, Objective-C/Swift, JS/TS and Dart/Flutter ownership, target filters and real imports. No duplicate owner or undeclared file |
| generator.templates | Template catalog and contexts, per-file and directory overrides, precedence, transitive partial hashes, disabled built-ins and explicit builtin includes, strict errors with no fallback after a parse or render error, staged formatting, and one real customized compile and run per distinct host behavior |
| generator.determinism | Relocated roots, shuffled discovery, parallelism and repeat runs give identical files and manifests. A no-op preserves timestamps. Changing a dependency's public API, a template or partial, an external descriptor, the formatter or the support hash invalidates correctly |
| generator.output-integrity | Missing or edited owned files, unowned files, retired paths, overlapping roots, concurrent writers, interrupted publication, path escape and stale manifests. Explicit owned regeneration only and never a false success |
| generator.installed | Generator wheel and sdist with grammar, templates and support resources, offline generation outside the checkout and SDK-free validation |
| compiler.resource-bounds | Checked input sizes, AST and expansion limits and diagnostic chains without uncontrolled recursion |
| config.minimal | A module YAML with no settings generates every selected target. `module.name` defaults to the directory name with `-` replaced by `_` |
| config.precedence | Built-in defaults, module YAML, per-target section and declaration annotations merge per property. Explicit empty affix works. Effective origins are recorded |
| config.schema | Schema and defaults enumerate exactly the supported options, types and derivations. Every documented path, default and CLI example matches. Unknown, inapplicable or wrongly scoped keys and boolean-as-count values fail |
| config.yaml-strict | Duplicate keys, unsafe tags and cyclic or unbounded aliases fail with source diagnostics |
| config.formatting | Default output is readable without external formatters, supported overrides are honored and unchanged generation is byte-identical |
| diagnostics.structured | Stable codes, related spans, JSON output, nonzero exit, redaction, and no partial output or successful manifest on failure |

Status: `conformance/signatures/signatures.json` is a hand-written public signature inventory for the `atlas` fixture, derived from sections 5.3 and 7 and never from generator output. `tools/signatures.py` reads the public API from each compiled or analyzed artifact: C, C++ and Objective-C through the Clang AST, Swift through the compiler's symbol graph, Java through `javap`, Kotlin through the metadata its compiler writes into each class, Dart through the analysis server of its SDK, Python through `inspect` on the imported package, C# through reflection over the built assembly and JavaScript through its runtime exports, and the CXX, Objective-C, Swift, Java, Kotlin, Dart, Python bindings, CSharp and WASM workflows compare them with the inventory. A strict TypeScript check asserts each declaration, and C, Swift, Java with CheckJNI and JavaScript in Node and Chromium call a C++ provider whose results change when two arguments of one type swap. The inventory records each known difference from the specification with its generated form and the card that fixes it, and today it records none. The fixture also gives parameters the names of generated locals, such as `status`, `result`, `free` and `operation`, in a synchronous and a static async operation. A recorded difference that disappears fails until the inventory is updated.

### 17.4 Conformance inventory and evidence

All backends consume the same IDL fixtures and named cases. Each job generates fresh bindings, compiles them, runs real implementations and compares results. A checked-in machine-readable inventory, indexed by type, direction, platform, runtime, operation and case ID, lists every built-in type, external fixture type and usage category. The expected inventory derives from canonical IDL types, supported host, pair and platform profiles, legal value positions and lifecycle operations. It never derives from generator output or backend self-reported capabilities. The harness fails on missing, skipped or duplicated required results.

Evidence stages are planned, implemented, compiled and executed. Dispositions are passed, failed, blocked and unsupported. A passed runtime case requires real execution with independent assertions. A compiled-only case passes only a declared compile gate. Blocked means the environment, toolchain or device is unavailable and never waives required coverage. Unsupported needs a documented technical reason and negative validation and cannot hide a missing implementation. Each result is tied to the exact source revision, platform and runtime, fixture, ABI profile and logs, and is never reused from another build.

Status: `conformance/profile.json` and the derived, checked-in `conformance/inventory.json` define the required results, and `tools/conformance.py verify` enforces these evidence rules for one revision. `uv run --locked python tools/conformance.py inventory --check` checks that the inventory matches the profile, and `uv run --locked python tools/conformance.py verify --revision <sha> results/*.json` checks the results a job recorded. `conformance/pairs` runs the ordered pairs of C, C++, Java, Kotlin, Python, C#, Dart and, on macOS, Objective-C and Swift in one process that Dart starts, which also runs the JVM with CheckJNI, CPython and .NET, and opens the Swift host as a library that borrows the core of the app binary (section 11.11): each host implements the `Partner` interface with its own values, joins a roster and calls the partner of every other host. `collect` turns the cases the program recorded into results, and the `interop` job of `interop.yml` requires the scalar, string, date, time, uuid, collection, named type, optional value, business result, interface, callback, async, stream, buffer, service slot, external type and module cases of those pairs on Linux, Windows and macOS. `conformance/pairs/web` builds the same C and C++ hosts to WebAssembly, where they wait by suspending their stack through JavaScript Promise Integration, and runs them with a JavaScript and a TypeScript host in Node and in Chromium, where a Dart program and a Flutter app join them in the same page. On the desktop a Flutter app is the main program of a second process with the same hosts: its main isolate is the Flutter host and Dart runs in isolates without the Flutter engine. The same app runs C, C++, Java, Kotlin, Dart and Flutter on the Android emulator, where Java and Kotlin use the runtime of the app, and C, C++, Objective-C, Swift, Dart and Flutter on the iOS simulator. A small C program runs C, C++, Objective-C and Swift on the tvOS, watchOS and visionOS simulators and on Mac Catalyst, which have no Dart. JavaScript and TypeScript convert the external types through adapters, and Dart Web needs the JavaScript module that carries their representation, so the same IDL generates both and one app binary serves them. A case that cannot exist on a platform is listed in `excluded_cases` of the profile with its technical reason, such as a callback from another thread in WebAssembly, which has one thread here. The external type and module cases reach the types of three small modules, two of which use the third, through one app binary. Hosted runners cannot boot the Android XR emulator, which needs a GPU, so the same app ran its pairs on that emulator on a Mac with Apple silicon, outside CI. `verify` prints how much of the inventory its scope requires.

| Category | Required cases |
| --- | --- |
| Scalars | All widths, signed and unsigned limits, bool, float edge cases |
| Strings | Empty, Unicode, embedded NUL, invalid encoding |
| Collections | Empty, large, nested, duplicates, map keys, arrays |
| Named types | Records, enums, flags, variants, constants, defaults, generic instantiations |
| Optional / Result | Missing, present, success, error, void success, nested values |
| Date/time and UUID | Calendar dates, UTC instants, precision, duration, timezone independence, canonical UUID bytes |
| External types | Descriptor resolution, both conversions, invalid input, lifetime, separate module import |
| Interfaces | Identity, multiple objects, inheritance, factory, both directions |
| Async | Every valid return category, inline and delayed completion, error, cancellation |
| Callbacks | Scoped, retained, one-shot, thread affinity, return values |
| Streams | Ordering, backpressure, cancellation, terminal state, slow consumer |
| Modules | Imports, aliases, independent paths, dependency graph |
| Buffers | DataView, MutableDataView, DataRef, bytes, alias, copy and lifetime rules |
| Service slots and listeners | Lifecycle cases listed below |

For each feasible ordered pair A to B (A consumes, B implements), all supported types run with independently computed expected values, and B to A is a separate required direction. Native C/C++ loopback is a baseline, not a substitute for real pairs. A pair such as JNI to Dart is tested when both hosts actually coexist.

| Usage | Required verification |
| --- | --- |
| Input and output | A constructs input, B checks exact values and returns independent output, A checks it |
| Round trip | A to B to A with canonical comparison |
| Record and collection | Every valid field and element type, legal nesting such as `optional<list<User>>`, `list<optional<User>>` and `Result<Page<User>, Error>`, generic substitution, rejected forbidden combinations |
| Async | Every permitted return type, inline and delayed completion, failure, cancellation |
| Callback and stream | Reverse calls, repeated values, ordering, cancellation, ownership |
| Borrowed data | Sync-only scoped view, mutation exclusivity, rejected escape |
| Owned data | DataRef across async, retained slice, copy count, owner release, teardown |
| Invalid values | Range, encoding, tags, null, overflow, conversion failure, invalid lifetime |
| Custom type | Descriptor-only addition without generator changes, host adapters, naming and template overrides, schema errors, missing target, incompatible ABI, adapter compile error, both conversions and async and callback lifetimes |

Values come from each language, not a universal C fixture echoed back. Distinct sentinels and provider-side assertions catch swapped fields, signedness, wrong time units, accidental defaults and unexpected copies. Comparisons are exact except a defined float tolerance. Property tests, bounded nesting and fuzzing cover the unbounded input space. An aggregate check fails when any required pair or type lacks evidence.

```mermaid
flowchart TD
    A["Shared type fixtures and required pair inventory"] --> B["Generate and compile real adapters"]
    B --> C["A calls B with known input"]
    B --> D["B calls A with known input"]
    C --> E["Check provider input and independent return"]
    D --> E
    E --> F["Check lifetime, error and copy rules"]
    F --> G{"All required case IDs executed?"}
    G -->|Yes| H["Record evidence for exact commit"]
    G -->|No| X["Fail or report blocker"]
```

### 17.5 Type, value and ABI cases

| Case ID | Required observation |
| --- | --- |
| idl.grammar-baseline | Every normative declaration form and typed literal parses. Malformed encodings, private types in exported signatures, wildcard imports, multiple bases, directly nested optionals (also after expansion), nonprimitive arrays and property mappings are rejected |
| idl.identity | `User` and `user` stay distinct, target casing and aliases never alter identity, different names with equal parameters get distinct operation IDs, return-only, erasure and selector overload conflicts are rejected |
| idl.specialization | Automatic ownership generates each specialization once, explicit owners only for real conflicts, competing owners rejected |
| idl.static-and-factory | Static operations call the C or C++ definition directly and ignore service slots, markers are validated, pure-static types are rejected in value, service and base positions, async factories return owning instances, base views keep provider identity |
| value.canonical | Exact Unicode key equality with distinct composed and decomposed forms, duplicates rejected before host collapse, float32 ties, signed zero, subnormals and explicit NaN and infinity, finite overflow rejected |
| value.nested-legality | Forbidden borrowed, void, weak and stream positions are rejected through generic and external expansion |
| types.independent-value | Record leaves cannot change through aliases, native copies mutate independently, deep snapshots compare structurally, reference leaves keep identity and release once |
| types.recursive-value | Cyclic host values are rejected, repeated acyclic subvalues are legal, depth and cumulative budgets hold |
| types.result-variant | Payload-free Result on every target including async, variants with repeated payload types and multiple payload-free cases, tags preserved both ways, wrong payloads rejected |
| types.scalar-carriers | No `vector<bool>` raw buffer, exact 0/1 bytes, flag bits including bit 31 and zero with unknown masks rejected, Java and Kotlin unsigned carriers, boxed generics, Objective-C optional boxing, exact UUID byte order including .NET Guid, full temporal extremes |
| types.lifecycle | Empty, active, moved and destroyed states, transactional nested cleanup, external adapter rollback on the correct host preserving the primary failure |
| dart.portable-api | One API for native and Web, BigInt limits across nested fields and arrays, explicit native-only signed profile |
| abi.layout | Real offsets, sizes, alignment, calling profile, tags, empty outputs and function table compatibility |
| abi.fingerprint | Naming-only changes preserve canonical ABI, structural or ownership changes reject incompatible adapters, recursive contracts give a traversal-independent digest |
| abi.ownership-ticket | Independent retain and release rights, a copied raw token never consumes another owner's ticket, typed operations transfer correctly on each status |
| abi.error-isolation | Reentrant calls keep distinct status and details, out-of-memory needs no detail allocation, cancellation, deadline, pending drain and unsupported affinity stay distinct |
| runtime.handle-reuse | Stale and foreign tokens, weak expiry, generation exhaustion and concurrent validation never resurrect objects |

### 17.6 Memory safety and concurrency

| Risk | Evidence |
| --- | --- |
| Use-after-free, double free, overflow | ASan and negative lifecycle tests |
| Leaks | LSan or platform equivalent, allocation balance, GC and ARC tests |
| Undefined behavior and uninitialized memory | UBSan, and MSan where supported |
| Races and deadlocks | Separate TSan builds, deterministic race tests, lock-order tests, watchdogs |
| Host misuse | CheckJNI, Python debug build, Swift strict concurrency, .NET GC stress, Dart isolate tests |
| Robustness | Fuzzing of parser, resolver, ABI and converters with bounded malicious inputs |

| Case ID | Required observation |
| --- | --- |
| memory.partial-conversion | Failure injected at each allocation, root and element step leaves no inactive payload access and no leak |
| memory.host-roots | JNI, ARC and block, Python, GCHandle, Dart and JS roots balance, including weak proxy cache churn and detach |
| memory.borrow-alias | Overlapping slices detect owner conflicts, close protects admitted access, stale views are denied, a failed mutable borrow keeps prior writes |
| memory.dataref-owner | Adopt, allocate, copy and slice, deleter runs once, allocation exposes zeros, release races and forced host loss, no silent copy |
| memory.host-pinning | JNI critical access, Python exporters, Swift pointer scope, .NET leases, Dart views and WASM growth |
| memory.failure-paths | Failure status needs no allocation, rejected cleanup preserves resources and reports pending drain, code and deleters stay loaded through required cleanup and outstanding work prevents unload |
| memory.budget | Concurrent reservations, shared-buffer and root charges roll back exactly, peak accounting is correct, counters return to baseline |
| memory.cycles | Weak back edges and explicit cleanup of cross-runtime cycles without finalizers |
| memory.web-shared-owner | Plain JS values need no core, JS providers and WASM share one core, cross-domain sharing is rejected or copied explicitly |

Use instrumented builds, repeated initialization, forced collections, randomized seeds, failure injection and subprocess isolation for deliberate faults. Each sanitizer harness must detect a seeded fault. Native fixtures use minimal test-only barriers and counters that are never shipped as public hooks.

Status:
- `tests/native/fault-sweep.cpp` fails each core allocation of 30 fallible ABI operations in turn through a test-only replacement of operator new: context open with and without tracing, provider create, retain and weaken, value, array and list copies, data allocate, copy, adopt and lend, cancellation, stream create, subscribe and offer, context close, async prepare and start, transfer create and claim, attachment open and close and service set, get, observe and notify. Each injected failure returns `RESOURCE_EXHAUSTED`, publishes no ticket, keeps the caller's cookie, payload or notification, and the context closes without pending work with live allocations back at their baseline. It also proves that a stream ends, cancels and releases without memory and that a failed service creation settles when memory runs out after the creator returned. It runs in the release build and under ASan, UBSan and TSan, and it found that a failed ticket insertion destroyed a new provider's cookie and that a failed claim consumed its transfer, both now fixed.
- `examples/native-faults` fails each C++ allocation of seven calls in turn, from a C++ caller's generated proxy through the C ABI into a C++ implementation and back: records with text, bytes, lists and an optional, lists of text, a list of records returned as a map, optional records, a `Result`, a callback to the caller and a returned interface, 122 points in all. Each call returns its exact result or fails with `std::bad_alloc`, `RESOURCE_EXHAUSTED` or `PROVIDER_FAILED`, no exception escapes the C ABI and live allocations return to their baseline. The CXX workflow runs it in release, and the Support workflow under ASan, LSan and UBSan. It replaces the global allocation operators, which the TSan runtime defines itself, so the TSan job builds every other fixture.
- `tests/native/host-misuse.cpp` seeds stale and repeated releases, tickets of another kind, forged origins and use after a context or attachment closes, and requires each documented status. The Swift workflow compiles a seeded data race that Swift 6 strict concurrency must reject. CheckJNI runs on the Android emulator and the desktop JVM, and the JS checks assert stale handles in Node and Chromium.
- Nine fuzz targets in `tests/fuzz` cover UTF-8 against an independent decoder, value, array and list copies, packed lists, packed record lists with a round trip, uuid text, status decoding and async binding validation. The Support workflow replays them under sanitizers on macOS and runs libFuzzer for 30 seconds each on Linux, and the Fuzz workflow runs a longer stress on demand.
- `examples/native-faults/java` replaces the JNI function table of the desktop JVM through JVMTI and fails each global root, Java array, local frame and Java data copy in turn, the way a JVM out of memory fails them, across eight calls from Java into the C++ vault: the same records, lists, maps, optionals and `Result` as the C++ sweep, a Java callback that C++ calls back, a service observation and a returned interface. Each call returns its exact result or throws `PolyGlueRuntimeError` with `ResourceExhausted` or `ProviderFailed`, no injected `OutOfMemoryError` escapes the generated glue, and the live global roots return to their baseline and to zero at the end. A seeded glue path that keeps the pending exception fails the sweep. The Java workflow runs it with CheckJNI on Linux and Windows.
- `examples/native-faults/wasm` builds the same C++ vault into a WebAssembly instance whose allocation operators fail each C++ allocation in turn, across seven calls from JavaScript through the generated JS and WASM glue, including a JavaScript callback that C++ calls back and a returned interface, 249 points in all. Each call returns its exact result or throws `PolyGlueError` with `resourceExhausted` or `providerFailed`, and live allocations return to their baseline. A seeded provider that is never freed fails the sweep. The WASM workflow runs it in Node and Chromium.
- `examples/native-faults/dart` loads the same C++ vault into a Dart Native app binary whose allocation operators fail each C++ allocation in turn on the isolate's thread, across seven calls from Dart through the generated Dart glue, including a Dart callback that C++ calls back and a returned interface, 196 points in all. Each call returns its exact result or throws `PolyGlueError` with `resourceExhausted` or `providerFailed`, and live allocations return to their baseline. A seeded provider that is never freed fails the sweep. The Dart workflow runs it with the JIT and as a compiled executable on Linux, macOS and Windows.
- `examples/native-faults/apple` runs the same sweep from Objective-C under ARC and from Swift 6, through the generated Objective-C++ and Swift glue into the C++ vault, 128 and 109 points. Each call returns its exact result or reports `PolyGlueObjcErrorDomain` or `PolyGlueRuntimeError` with `ResourceExhausted` or `ProviderFailed`, live allocations return to their baseline, and an object the callback captures is released once the call and its autorelease pool end, which proves the glue drops the block or closure it retained. A record initializer copies its lists like a Foundation collection and raises `NSMallocException` when memory runs out, so the Objective-C sweep builds its arguments before each failure. Seeded leaks of a provider owner and of a result value fail the sweeps. The Objective-C and Swift workflows run them on macOS.
- `examples/native-faults/python` builds the vault into the CPython extension module the generated Python imports and runs the same sweep from Python, 218 points. Each call returns its exact result or raises `PolyGlueError` with `RESOURCE_EXHAUSTED` or `PROVIDER_FAILED`, or `MemoryError`, which CPython raises for an allocation that fails inside an extension module, live allocations return to their baseline and the callable passed as a callback is released after each call. A seeded result that is never released fails the sweep. The Python bindings workflow runs it on Linux and Windows for every supported CPython.
- `examples/native-faults/csharp` builds the vault into the app binary the generated C# loads with P/Invoke and runs the same sweep from C#, 195 points. Each call returns its exact result or throws `PolyGlueException` with `ResourceExhausted` or `ProviderFailed`, live allocations return to their baseline after a full collection and the delegate passed as a callback is collected after each call. It found that a call whose output value table failed to allocate leaked the input table, which the call now releases before its constructor throws. The C# workflow runs it on Linux and Windows.
- `examples/dart/abandoned_check.dart` ends isolate groups with calls still queued, as a Flutter hot restart does, and the next generation takes the service slot. The Flutter workflow restarts the login app with `examples/flutter/login/restart-check.py`.

### 17.7 Async, streams, executors and threads

| Case ID | Required observation |
| --- | --- |
| async.capture-boundary | Arguments captured before publication, including the start of a Python coroutine, suspend entry and inline completion |
| async.enqueue-race | Inline execution versus enqueue return or rejection and cancelled posted work give exactly one claim and cleanup |
| async.prepared-start-once | The first valid start claims the right even on rejection, prepared owners count against budgets and attachment, a dynamic provider resolves at start |
| async.accepted-rejection | Core acceptance is irrevocable and later provider or dispatch failure is a terminal completion |
| async.delivery-protocol | Provider success, consumer conversion failure, token consumption, delivery acknowledgement, missing completion and end of execution stay distinct |
| cancel.authority | Observer tokens cannot cancel siblings, source disposal is not cancellation, pre-cancelled tokens and observer-registration races behave atomically |
| stream.acquisition-identity | Owning stream and subscription are distinct, a second subscribe is rejected, fresh sources allow provider-owned multicast, inline end and cancelled acquisition release correctly |
| stream.demand | Invalid, overflowing and concurrent demand, lossless credit reserved at acceptance, bounded latest-frame exception, normal end drains accepted items, cancellation releases remaining owners |
| stream.abandoned-iterator | Early exit closes the subscription per host and never-consumed sources are released |
| executor.affinity | Owner, main and named bindings resolve, and missing or incompatible metadata is rejected |
| executor.admission | Supported direct sync calls succeed, wrong-domain sync fails without blocking, entry, transport, continuation and cleanup use permitted domains |
| executor.queue-budget | Bounded queues and aggregate reservations never strand completion or mandatory release under saturation, and supported FIFO schedulers keep reservation order |
| executor.reentrancy | Nested async callbacks, safe synchronous reentry, rejected self-drain and self-join, no lock held across suspension |
| executor.borrowed-owner | Close never stops a borrowed executor, and an owned executor drains before stopping |
| runtime.init-rollback | Failing each context and attachment setup step, or racing parent close, leaves no partially open state or untracked roots |
| runtime.service-lifecycle | Explicit start, stop and factory failure. Interface release never invents business calls |
| runtime.quiescence | Close racing opening, prepared, materialization and release work, including close from inside admitted work, keeps cleanup tracked with no false drained state |
| runtime.multi-context-core | Isolated contexts in one core and an explicitly shared context never leak handles or services |
| host.suspension-lifecycle | Pause and resume keep only the live generation, host loss denies stale callbacks, no implicit background execution |
| thread.external-direct | Application workers call a native provider directly on the same OS thread with no new context or worker. Serial, concurrent and any-thread profiles are validated and main or named affinity cannot be bypassed |
| thread.host-attach | Real JNI attach and detach, Python thread state, ARC pools, Dart isolate gates, managed roots and JS realm entry |
| thread.reverse-callback | A native worker invokes an allowed sync callback or gets a typed rejection, async callbacks reach the correct host, nested calls work |
| thread.transfer-control | One claim or abandonment, owning handoff to a fresh local wrapper, illegal sharing and stale transfer rejected, no raw pointer escape |
| thread.exit-and-reuse | Worker exit releases scoped host state, accepted async work survives it, a reused thread identity never authorizes stale work |
| thread.cancel-close-race | Cancel or close during a blocked native call keeps resources alive until return, with no forced kill or self-join |
| http.async | A delayed local response keeps the UI loop progressing with no per-request thread, and a blocking native fixture on an allowed application worker returns on the same thread |
| http.cancel-ownership | Cancellation, deadline and partial response races give one outcome, transport leases stay until safe, absent and empty bodies differ, late results are released |
| http.provider-switch | The same request API across provider languages and executors, with detach during I/O leaving other providers usable |

Every selected backend proves these paths through real execution, not an emitted async signature, and non-cancellable awaitables exercise the cancellable-start companion. Evidence covers single-thread WASM and an optional threaded profile, native and portable Dart, mixed Apple output, JVM desktop and Android and the available UI loops. Sharing an attachment does not imply a shared callback executor. No test passes by blocking the UI.

### 17.8 Service, listener and lifecycle cases

The C/C++ suite proves shared runtime state and concurrency, and Android, Apple, Dart native and browser integrations prove adapter ownership, scheduling and attachment lifetime. Use barriers and distinct implementation results, never sleeps or a fake slot.

| Case ID | Required observation |
| --- | --- |
| service.slot | A reference obtained before the first set reaches the implementation set later, a call on an empty slot fails with `MISSING_SERVICE`, clear empties the slot and clearing it again does nothing |
| service.last-wins | C++, then the platform layer, then Dart set the same interface and every caller reaches the newest. Clearing leaves the slot empty and never restores an earlier implementation |
| service.replace-during-call | A call admitted before a set finishes on the old implementation, the next call reaches the new one and the old one is released once, outside locks |
| service.observe | Set, clear and notify signal every live observer at least once after the change, signals coalesce, closing from inside a handler never waits for itself and destroy runs once after the last signal |
| service.host-detach | Detaching a host clears only the slots whose implementation it hosts and closes only its observations. A restarted isolate or a new WASM instance starts with those slots empty |
| service.isolation | Implementations from another context and mismatched contracts fail without changing the slot |
| service.concurrency | Concurrent set, clear, call, notify and observation close order atomically under the thread sanitizer, and every release happens once outside locks |
| runtime.dispatch-close | An admitted call closed before host entry gets no entry and a typed failure. Close waits for real execution and queued releases. Enqueue failure gives one terminal error |
| runtime.restart-generation | Late envelopes and stale tokens from a closed generation never reach or modify the next generation, and an engine restart starts with the slots it set empty |
| listener.slot | Replacing callback A with B discards queued A, lets admitted A finish and routes the next event to B. Clear never restores A |
| listener.subscriptions | Cancelled and newly added subscribers miss an already selected event, unclaimed subscriptions are removed, forwarded owners revoke only their delivery, interface release never calls an inferred cancel |
| listener.reentrant | Self-cancel and subscribe from a callback never deadlock, and a nested awaited publish in a serialized source fails explicitly |
| listener.callback-lifetime | Scoped escape is rejected, a retained callback lives until release, racing one-shot invocations admit once |
| stream.binding | A stream acquired asynchronously stays with its provider after override, replacing a service does not move subscriptions, explicit rebind uses the new provider |
| runtime.closure | No callback enters a detached host, queued payloads are released, and a failed drain reports a blocker without unloading required resources |

The three-layer sample runs on Android, Apple and browser, with two Flutter engine generations. Each distinct adapter, detach and scheduling path runs, and roots, envelopes and thread-affine releases return to baseline. Callback faults never trigger alternate provider calls. For forced host termination only observable revocation and native safety are verified.

### 17.9 Public API and naming conformance

An independently authored expected public signature inventory per target derives from section 7, never from the generator manifest. Cases cover minimal defaults and deliberate overrides, consumers and providers, and the layouts in section 9, compiled with real target compilers. Text snapshots alone are insufficient. Representative calls execute to separate misrouting or swapped parameters from a cosmetic pass.

| Case ID | Required evidence |
| --- | --- |
| naming.identity | Renaming a type, method, parameter, label or selector keeps canonical IDs, contract fingerprints and dispatch equal |
| naming.precedence | Each configuration layer, static and async category overlap, explicit empty affix, explicit complete name, parameter override and acronym and keyword escapes, with effective origins |
| naming.collision | Declarations normalizing to the same public name, signature or file path (including case folding, keyword escapes, acronyms and generated helpers versus user symbols) fail before writes with both logical IDs, spans, target, final signatures and configuration origins |
| naming.cpp-default | C++ compiles with `findAll`, `findById` and camelCase fields and parameters without naming configuration |
| naming.c-cpp | Real header calls, namespace and affix overrides, typed static handles, overload linkage, reserved symbols and mapped overload conflicts |
| naming.swift-default | Prefixed and suffixed Objective-C declarations import into Swift with unprefixed public types and no Swift naming configuration. Compiler-visible imported names hold with retained affixes, explicit names, metadata disabled and selectors with synthetic completion and error arguments |
| naming.swift-grammar | Simple and full names, zero or multiple labels, omissions, all label policies, initializers, async signatures, same base name with different labels and defaulted constructor ambiguity. Malformed signatures, wrong arity or declaration kind, conflicting labels and importer collisions are rejected |
| naming.swift-static | Exact repository and helper call sites after explicit binding, missing or duplicate binding, independent contexts, mixed static and instance types and async factories through canonical dispatch |
| naming.swift-ownership | A mixed module exposes one Swift type and member owner with a nested provider role, no competing imported protocols, a usable Objective-C client, `import Ubook`, explicit modular imports and rejected conflicting unified names, checked by inspecting the generated Swift interface |
| naming.apple-runtime | Both directions on applicable Apple SDKs, selector and runtime names, method families, NSError and nullability, optional absence, async completion and cancellation, availability and actor metadata |
| naming.jvm | Java and Kotlin clients and providers, JVM erasure, suspend and static lowering, Kotlin named arguments, shared model ownership and the same simple names in distinct packages only for genuine binary conflicts |
| naming.python | Keyword and positional calls, async and static calls, reserved `self` and `cls` names and overload rejection |
| naming.dart-flutter | The same Dart API compiles and runs on native and Web with reified service access, rejecting unsupported named or overload forms |
| naming.csharp | `CreateAsync`, `FindAllAsync` and `RequestAsync` for async operations, `Create`, `FindAll` and `Request` for sync ones, explicit empty suffix, no doubled suffix, misleading sync `Async` names rejected and real nonblocking admission rather than Task-wrapped blocking |
| naming.js-ts-wasm | Same-name JS exports and typed TS consumers against one runtime, static calls, rejected overloads and export collisions, Promise and WASM facade parity |
| api.public-surface | Normal public API omits internal adapters, raw ABI details, required static helpers, language-prefixed callable types and implementation-only type tokens. Static and instance calls use the declared type name. Static and instance providers can live in distinct attachments |
| api.static-services | A static call without a binding fails with a typed error, explicit contexts stay isolated, binding removal races admission correctly and the process runtime is created by the first call that needs it. One typed service get and no separate public proxy lookup |
| api.shared-owners | JVM joint model ownership with distinct Java and Kotlin contracts, Swift and Objective-C coexistence with one Swift owner, one JS runtime owner with TS declarations, and derived mixed facades providing typed base views and inherited provider requirements |

Public source and binary inventories are inspected with toolchain tools, such as Swift module interfaces, JVM descriptors, CLR metadata, C exported symbols and JS exports.

### 17.10 Support library integration

Shared primitives are tested once in a minimal C/C++ CMake/CTest project without IDL or managed SDKs. Each distinct host boundary uses real generated bindings.

| Case ID | Required evidence |
| --- | --- |
| support.component-selection | Exact sources, headers and usage requirements for C/C++, JNI, Apple, CPython, native FFI, WASM and mixed targets, with no unrelated SDK discovery |
| support.platform-validation | Invalid components, missing SDKs, host artifacts in cross builds and unsupported variants are rejected. Android, Apple variants, desktop and WASM selections are verified |
| support.module-composition | Two IDL modules plus a user fragment, no duplicate sources or specializations, repeated identical attachment, conflicting attachment, aliases, invalid targets and incompatible cores |
| support.headers-and-linkage | Standalone C11 and C++20 headers, private SDK isolation, static transitive links, PIC, correct exports and a relocated consumer without the source tree |
| support.owner-bootstrap | Embedded, shared and borrowed core modes, borrowed-only builds with no local core, one owner per final image, foreign handles rejected, pending releases protect storage and code |
| support.loader-entry | One definition of each loader symbol, correct JNI class loader and CPython module isolation, no business initialization on load |
| support.resources | The generator wheel and sdist carry the support tree, relocated offline CMake works without Python, missing, modified, escaping or incompatible resources are rejected |
| support.incremental | Changes reconfigure and rebuild correctly with no stale support or cross-target reuse, leaving parent settings and other targets unchanged |

Configure, compile, link and execute where applicable, and inspect actual symbols, imports and loader identity. Configuring alone proves nothing.

### 17.11 Performance

Measure real hot paths with existing test infrastructure: native direct baseline, each host-to-native call and reverse callback, direct versus service slot calls, sync and async dispatch and materialization, small and large conversions, DataRef slice and read versus explicit copy, allocation and root churn and concurrent close. Record machine and toolchain, sample count, input size, warmup, median and tail latency, throughput, allocations, copies, dispatch count, retained bytes and roots and queue depth. Separate I/O latency from bridge overhead with a no-op provider and a local fixture. Compare like-for-like profiles, with sanitizer and release builds kept apart. Numeric thresholds come only after a baseline exists. There is no universal latency promise, and performance evidence never replaces conformance.

Status: `tests/bench/bridge-bench.cpp` records the native direct baseline, a provider call through the C ABI, an async start with inline completion and claim, text, array, list and 64 KiB value copies and a 64 KiB DataRef share with the median, 95th and 99th percentile, allocations and data copies per operation. The Support workflow writes a release baseline on Linux and an ASan and UBSan baseline on macOS into the job evidence, labeled by build. The vault fixture of `examples/native-faults` also records, for Java through JNI, JavaScript through WASM in Node, Dart Native as a compiled executable, Objective-C, Swift, Python and C#, six release cases through the generated glue: a call with a scalar result, a call with text and a list of text, a call with a record, a C++ call back into the host, a service slot lookup with a call and root churn, which takes an interface reference the host holds and releases it. Each case times 5,000 single calls after a warmup and records the median, the 95th and 99th percentile and, where the host links the C++ allocation operators, the C++ allocations per call. Python records the same cases through the generated CPython glue and C# through the generated P/Invoke glue. The Java, WASM, Dart, Objective-C, Swift, Python bindings and C# workflows write them into the job evidence as `bench-<host>.json`, without a threshold. The bridge benchmark also records the operations per second, the async operations that wait and their bytes, and the live objects and bytes that each case leaves in the context. One of its cases keeps 64 async calls waiting while it starts and finishes more, and another closes a context while four threads call into it, from the close until the last caller released its owner.

## 18. Continuous integration

### 18.1 Jobs

Each target has one independently runnable baseline job. Workflow files are named after their target in kebab-case (for example `c.yml`, `cxx.yml`, `objective-c.yml`, `kotlin.yml`). Closely related checks may share a workflow file as independently named jobs.

| Check | Tools | Required execution |
| --- | --- | --- |
| generator | uv, Ruff, pytest | Lint, unit and property tests, grammar, configuration and generation, exact 100% statement and branch coverage |
| generator-distribution | uv | Build the wheel from the sdist, install it in a clean environment, check support resources and run the CLI |
| support | CMake/CTest | Native C11/C++20 support tests with sanitizers |
| c | CMake/CTest, C11 compilers | Generated C consumer and provider with GCC, Clang and MSVC where applicable, C ABI checks |
| cxx | CMake/CTest, compiler matrix | Generated C++ consumer and provider, RAII and coroutine results |
| java | Gradle/JUnit, CheckJNI | JVM/JNI bidirectional conformance and reference checks |
| kotlin | Gradle, connected Android tests | JVM desktop and coroutine interop, plus an Android emulator entry with JNI integration and samples |
| objective-c | Xcode, XCTest | Objective-C++ builds, ARC and block tests, Swift importer tests |
| swift | SwiftPM/XCTest | macOS tests with actors and ARC, plus iOS, iPadOS, tvOS, watchOS, visionOS and Mac Catalyst entries with available execution |
| python-bindings | pytest, debug interpreter | Generated CPython bindings, async, refcount and buffer tests, distinct from the generator job |
| dart | `dart analyze`, `dart test` | Native FFI, isolate and buffer lifecycle tests |
| flutter | `flutter analyze`, `flutter test`, `integration_test` | Separate Android, iOS, macOS, Windows, Linux and Web entries |
| csharp | `dotnet build`, `dotnet test` | .NET interop, GC and delegate tests |
| javascript | Node test runner, browser harness | JS provider and consumer execution against WASM |
| typescript | `tsc`, runtime runner | Strict type fixtures plus real runtime execution |
| wasm | Emscripten, Node, browser | Module execution, memory and conformance tests |
| android-xr | XR SDK | Compatible emulator or device evidence |
| interop | Target toolchains | Supported language-pair matrix in both directions |
| sanitizers | Native toolchains | ASan, LSan, UBSan, separate TSan, MSan where valid |
| fuzz-stress | Native and host tools | Fuzz, stress, lifetime and concurrency regression, run deliberately |
| docs | Link and snippet checks | Links, anchors, snippets and examples |
| httpbin-live | Sample providers | Optional live HTTP smoke with separate network failure reporting |

Status: `docs.yml` runs `tools/check-docs.py`, which fails on a broken relative link, a missing heading anchor, an unlabeled or unclosed code fence and a documented `polyglue` command the CLI does not accept. `docs.yml` also runs `tools/check-snippets.py`, which generates bindings from the IDL blocks of each page under `docs/` and compiles or type-checks its C, C++, Swift, Objective-C, Kotlin, Java, Dart, JavaScript, TypeScript, Python and C# blocks with the real toolchain of each language, Swift and Objective-C on macOS and the others on Linux. The files in `conformance/snippets/` name the declarations a fragment needs and list every block that cannot compile with its reason, and a block that is neither compiled nor listed fails. The snippets are compiled, not linked or run, and the shell, YAML and CMake blocks are outside this check.

Status: `compilers.yml` builds and runs the C and C++ examples that set no compiler-specific warning flags with GCC and Clang on Linux and MSVC on Windows, each entry generating fresh bindings and running CTest with `fail-fast: false`. The other C and C++ examples still run only in `c.yml` and `cxx.yml` on Linux. `kotlin.yml` has a desktop JVM job on Linux and Windows that builds the Kotlin and C++ checks of `examples/greetings` and `examples/shelter` into one JNI library with CMake and runs them on the JVM with `-Xcheck:jni`. `apple.yml` runs one macOS job that builds the C, C++, Objective-C and Swift checks for iPadOS, tvOS, watchOS and visionOS and runs them on a simulator when the runner has its runtime, reporting the entry as build-only otherwise, and builds and runs them for Mac Catalyst on the host. `flutter.yml` runs the login example on Linux and Windows. Apple Clang already builds the C++ of every Swift and Objective-C job, so the desktop JVM, Java, Python and C# jobs and the compiler matrix run on Linux and Windows only, which keeps each push within the hosted macOS runner capacity. The audio example needs a platform host that only Android, iOS and macOS have, and the journal example runs Flutter Web in Chromium.

### 18.2 Isolated execution

Every baseline job checks out the exact revision, installs the locked generator with uv, sets up only its required SDK, runs fresh generation with its explicit target selection into a clean work directory, compiles generated code and independent provider and consumer fixtures, executes the tests and uploads case IDs, the generated manifest, toolchain identity and logs. No job depends on an upstream generator or build job, and none downloads generated sources. Paired Java/Kotlin, Apple, JS/TS and Dart/Flutter jobs also generate independently. A Flutter job may generate its C, C++, Dart, Swift and Kotlin dependencies in its own workspace but never waits for their jobs. Only aggregate evidence checks may depend on baseline jobs. Secondary interop jobs may reuse verified same-run outputs but never replace baseline generation.

Platform variants are named matrix entries with `fail-fast: false`, each generating its own bindings. No placeholder jobs, allowed failures or zero-test success. Missing expected tests fail and unavailable SDKs are reported as blocked, not passed. Badges are added only for real workflows.

### 18.3 Rules and evidence

Pull requests and main run all deterministic generator, target and conformance checks for the implemented scope. Documentation-only changes may run only documentation checks when CI configuration, fixtures and executable sources are unchanged, but final acceptance requires real execution on the candidate revision. Bounded sanitizer checks are mandatory for native changes. Long stress, fuzz and device matrices run deliberately, not on a schedule. Toolchains and actions use the latest stable verified versions pinned to reviewed commits (section 3). Use least permissions, timeouts and reproducible environments.

Collect JUnit or CTest reports, sanitizer output, coverage, copy counts, the platform and case matrix, logs and benchmark data. Evidence records compiler and SDK versions, architecture, runner OS, revision, generated manifest fingerprints, case IDs, sanitizer status and known unsupported capabilities. Device, simulator or emulator, browser and build-only results are reported separately. A queued run or a successful compile is never a pass. Inspect failures, fix root causes and rerun.

Status: every job of every workflow runs `tools/ci-evidence.py`, which writes `build/evidence/evidence.json` with the revision, workflow, job, runner OS and architecture, the job's evidence kinds (host, build-only, simulator, emulator, browser or device), toolchain versions, the SHA-256 of each generated manifest and the JUnit reports CTest wrote. The job uploads that file with the reports and manifests even when an earlier step failed. `tools/evidence-report.py --revision <sha>` joins the records of one revision, lists each kind apart and fails for a workflow that did not pass, a job without a record or a record of another revision. Each record also names the sanitizers of every CMake build of the job, read from its cache, the IDs of the conformance cases that passed and the copy counts each language pair proved, and the report prints them.

### 18.4 Caching

| Cache | Scope and invalidation |
| --- | --- |
| uv | Download cache keyed by host, Python, uv and `uv.lock` |
| CMake / native | Pinned dependency sources and optional ccache or sccache when measured useful, keyed by OS, architecture, compiler, SDK, flags and sanitizer |
| Gradle / JVM / Android | Gradle dependency and build caches keyed by lockfiles, wrapper, JDK, AGP, Kotlin and NDK |
| Apple / SwiftPM | Dependency cache keyed by `Package.resolved`, Xcode, SDK and architecture. DerivedData only if safe and validated |
| Dart / Flutter | pub cache keyed by SDK and lockfile |
| .NET | NuGet cache keyed by SDK, platform and lockfile |
| Node / Emscripten | npm and Emscripten caches keyed by lockfile, SDK, OS and architecture |

Never cache secrets, signing material, generated outputs, test verdicts or unverified binaries. Restore compiler outputs only when their input identity matches. Release, debug and sanitizer artifacts and host and target binaries never mix. Broad restore keys apply only to dependency downloads whose checksums are revalidated. Tests always run after a cache hit and a cache miss works from a clean checkout. Path filters never omit affected transitive consumers. Set bounded timeouts, cancel superseded PR runs, avoid matrix explosion and measure cold and warm duration before optimizing.

```mermaid
flowchart TD
    A["Checkout exact commit"] --> B["Resolve locked tools and dependencies"]
    B --> C{"Matching cache available?"}
    C -->|Yes| D["Restore validated cached inputs"]
    C -->|No| E["Fetch or build required inputs"]
    D --> F["Generate and compile current revision"]
    E --> F
    F --> G["Run required target and interop tests"]
    G --> H{"Required cases passed?"}
    H -->|Yes| I["Record evidence for the revision"]
    H -->|No| X["Fail CI or report missing capability"]
```

Status: the uv cache is keyed by host, `.python-version`, the uv version and `uv.lock`, and only main saves it, so pull requests restore but never write. The Gradle cache is keyed by the Gradle files, the lockfile, the wrapper and `kotlin.yml`, which pins the JDK and NDK, and it is read-only outside main. Emscripten runs without a cache, and no other cache exists. The Android NDK is `30.0.16248370` in the Kotlin and Flutter workflows.

### 18.5 Trust boundaries

Untrusted pull request jobs have read-only permissions and no signing, deployment or cloud credentials. Never execute a contributor's checkout, scripts, binaries or artifacts in a privileged `pull_request_target` or `workflow_run` context. Partition caches by trust domain and never promote a fork-written cache or artifact. Pin actions to reviewed commits, validate downloaded checksums where available and never interpolate untrusted branch or PR names into shell. No secrets in logs or artifacts. Integrity checksums do not prove authenticity. CI contains no publication or deployment trigger.

## 19. Documentation and branding

### 19.1 Repository layout

```text
polyglue/
├── PROJECT.md
├── README.md
├── AGENTS.md
├── KANBAN.md
├── LICENSE
├── pyproject.toml
├── uv.lock
├── Makefile
├── src/polyglue/
├── support/
├── tests/
├── examples/
├── docs/
├── extras/images/
└── .github/workflows/
```

Directories exist only when they hold real functionality. No empty scaffolding. PolyGlue is licensed under the MIT License. Keep the root LICENSE and applicable third-party notices.

### 19.2 Document roles

PROJECT.md is the normative product and semantic contract, including the only type and platform tables. AGENTS.md holds permanent engineering rules, the repository map and real commands, links to PROJECT.md instead of duplicating it and contains no diagrams. KANBAN.md tracks implementation work. README.md is the concise public introduction. The owner's engineering standards, formatter settings, Git rules and skill references live in AGENTS.md.

The README follows the owner's established style, with the detailed rules in AGENTS.md. It presents the final product without version or progress notices: the centered logo (`extras/images/logo.svg`), name and tagline, a short Project section, features, labeled inline SVG groups for Languages and Platforms (Flutter and WebAssembly under Platforms), documentation, contributing, support, MIT license and author credit. The approved static overview `extras/images/how-it-works.svg` shows iOS (Swift) and Android (Kotlin) each calling shared C++ source compiled into its own app. The README has no Mermaid, tutorials or claims of unverified tests, badges or releases, and it keeps its language and platform lists aligned with section 2.

### 19.3 User documentation and diagrams

Guides under `docs/` cover getting started, IDL and types, modules and configuration, naming, annotations, layout and imports, external types, runtime and ABI, memory and ownership, async, callbacks and streams, threading, the registry, each language and platform integration, examples, the test matrix and troubleshooting. Overlapping material is cross-linked, not duplicated. For each API the guides explain value versus reference, owner, transfer point, mutation, release, permitted executor, partial failure and forced host loss, with examples verified by conformance tests. The threading guide covers application-created threads and isolate workers, direct blocking native calls, true async calls, reverse callbacks, entry guards, handle transfer, cancellation, worker exit and cleanup for every supported language. A guide describes only implemented behavior and its snippets and links are validated.

PROJECT.md keeps GitHub-renderable Mermaid diagrams beside the major contracts, at most one per feature, using sequence diagrams where call order matters and showing both directions and meaningful failure or cleanup paths. Prose stays understandable without rendering. No diagram dependency or documentation generator is introduced for them.

## 20. Acceptance gates

Detailed work items, their status and evidence are tracked in KANBAN.md. The product is accepted only when every applicable gate below holds on the exact candidate revision.

- The full IDL grammar and semantics from section 4 parse, resolve and validate, with stable structured diagnostics and no partial output on failure.
- Every built-in type, nested combination and external type in section 5 has a concrete lowering, ownership plan and legal-position rule per target, proven by conformance cases.
- The module YAML schema in section 6 is the single configuration source. Every documented setting and default matches the schema and a settings-free manifest generates every target.
- Naming defaults, overrides and collision diagnostics from section 7 and annotations from section 8 hold on real compilers, with canonical identity unchanged by naming.
- Output layout, imports, artifact ownership, deterministic generation, owned-file protection and transactional publication from sections 9 and 10 pass the generator cases in section 17.
- Template overrides and explicit inheritance work per module and target, and a customized template compiles and runs for each distinct host behavior.
- The C/WASM ABI, layouts, handle encoding, status values and fingerprints in section 11 are frozen only after representative C/C++, Swift, Kotlin, Dart and WASM host proofs, and every earlier proof is rerun on the frozen ABI.
- Memory, borrowing, DataRef and budget rules from section 12 pass sanitizers, partial-failure injection and counter baselines.
- Async, callbacks, cancellation, streams, executors and application-owned threads from section 13 pass the deterministic cases in section 17 on every supported host.
- Direct injection, static operations, factories and the service slots from section 14 pass the service and listener lifecycle cases on Android, Apple and browser.
- Each backend in section 15 delivers its common contract and generated consumers and providers compile and run in both directions with the version-matched support library.
- Every feasible ordered language pair executes all supported types and distinct usage paths against an independently derived case inventory, with no missing, skipped or self-declared results.
- Every platform in section 2 has build and execution evidence, with device, simulator or emulator, browser and build-only results reported separately and unavailable evidence recorded as blocked.
- The HTTP, camera and grayscale, and fake login samples in section 16 run across language boundaries with deterministic local fixtures, and hardware camera evidence is recorded separately.
- Generated sources and support relocate and compile offline in real consumer projects through their own toolchains.
- First-party Python generator code has exact 100% statement and branch coverage.
- Each target's independent baseline CI job in section 18 generates, compiles and tests locally and passes on the candidate revision.
- The generator wheel and sdist install cleanly and generate offline from an environment outside the checkout.
- Security review of untrusted inputs (IDL, YAML, manifests, archives) covers parser bounds, path traversal, symlink writes and ABI mismatch with negative tests.
  Status: [docs/security-review.md](docs/security-review.md) maps every untrusted input to its protection and negative test. The Dart workflow also loads an app binary built for another ABI, which fails every call.
- Performance baselines exist for the hot paths in section 17 with no unexplained regression.
- README.md, AGENTS.md, PROJECT.md and docs/ match real behavior, commands and CI, with validated links and examples.
- At least ten independent full reviews of the implementation against this specification are completed, every confirmed defect is fixed with a regression test and relevant checks are rerun.
- The version stays 0.0.1. Acceptance does not authorize a tag, release or registry publication, which needs separate explicit owner approval.

Completion means every defined feasible case is implemented, tested and documented. It does not mean an unbounded input space was exhaustively tested.
