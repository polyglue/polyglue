# PolyGlue

## Purpose and capabilities

PolyGlue is a Python source generator for typed, bidirectional calls between native and managed runtimes in one process. It reads IDL files and a module YAML manifest and writes bindings plus the version-matched companion support sources. It does not build, package, sign, publish or deploy consumer artifacts. Consumers compile the generated code with their own toolchains. The current development version is 0.0.1.

Current capabilities:

- Source analysis of bounded UTF-8 IDL selected by module YAML manifests: local module dependencies, file-local imports, symbol index, type and value validation, constants and defaults, interface inheritance, overloads, specialization aliases and value layout cycles. The YAML manifest owns module identity, and IDL files have no module declaration. Private declarations generate on every target like public ones, and another module cannot import them.
- Generation for C11, C++20, Swift, Objective-C, Kotlin/JNI, Java/JNI, Dart Native and WASM32 with JavaScript and TypeScript: records, closed enums, flags, scalars, UTF-8 text, bytes, optionals, typed business results as returns, parameters, record fields, optional payloads and list elements, scalar arrays, lists of text, bytes and scalars, synchronous calls in both directions and declared field defaults. Records and variants without capability fields compare structurally: `operator==` in C++, `Hashable` in Swift and `equals()` with `hashCode()` in JS/TS, with all NaNs equal and +0 distinct from -0.
- Async instance operations for C, C++, Swift, Kotlin, Dart Native and JS/TS consumers, promise-based JS/TS implementations, Dart Native implementations that the isolate runs on its event loop, and explicit shared cancellation in C and C++. Dart and JS/TS pass callbacks as function types, and JS/TS modules import the declarations of other modules sharing one WebAssembly instance. C and C++ also generate lists of enums, flags and records, nested lists and optional elements, sets and maps, variants, dates, timestamps and durations, uuid values and keys on every target, public constants, single interface inheritance with base views, generic records and specialization aliases, `@c.name` and `@cpp.name`, overloads, `CancellationToken` parameters, streams with owned and reference elements from sync and async operations, buffer views, DataRef in sync and async operations, optionals, lists and results, references to synchronous interfaces as parameters, results, record fields, optional, list and `Result` payloads and direct async arguments and results, callbacks with scoped, retained and one-shot lifetimes as parameters, including async ones, and callbacks held by records, lists, optional values and results. Callbacks on every target take and return interface references, and synchronous operations return callbacks that the caller owns and take optional callbacks, callbacks take and return callbacks, and records, variants, lists, maps, optional values and results hold callbacks that their reader owns. Async operations on every target also take callbacks, optional callbacks and values that hold callbacks and return callbacks, and take one-shot callbacks except in JavaScript implementations.
- Djinni-style implementation markers (`interface Greeter +cpp { ... }`) with the role split in C++, Kotlin, Swift, Objective-C, Dart and JS/TS, synchronous `static` operations on `+cpp` and `+c` interfaces called directly from every language through a generated `polyglue-native.cpp`, async `static` operations on `+cpp` interfaces called from every language, and interface references in both directions as direct arguments and results, inside records, optionals and results on every target and through async operations on every target, directly and inside the values they pass, including managed implementations that receive and return them. Every managed target also passes references to interfaces with async operations that it implements as direct arguments and receives them back as results, and Dart Native gets its own object back. An interface with only static operations has no instances, proxy, provider or service slot.
- Python bindings for CPython 3.12 and newer: a generated package of frozen dataclasses, enums, flags, variants and interface classes over one generated CPython extension module, with static factories, interface values and service slots in both directions and typed `PolyGlueError` failures. The `python-bindings` workflow runs them on Linux and Windows.
- C# bindings for .NET 11 over P/Invoke: a generated `csharp` source folder of sealed records, checked enums and flags, interfaces or sealed `IDisposable` classes, static factories, service slots through `ServiceRegistry`, `Task` async calls with `CancellationToken` and `PolyGlueException` failures, callbacks as delegates, shared buffers through `PolyGlueData`, streams read with `await foreach` and imports of other modules, plus one native glue file the consumer links into its native library.
- Flutter plugins: `targets.flutter` generates one plugin per module that exports its Dart package, and one support plugin per app whose build hook bundles the app binary on Android, iOS, macOS, Linux and Windows, whose Android library compiles the generated Kotlin and Java of every module and opens the binary, and whose Linux CMake file keeps C++ exceptions working. Native code on the main thread and other engines call Dart implementations inline, and an engine that ends clears only its own services.
- npm packages for JavaScript and TypeScript: `targets.javascript` and `targets.typescript` generate one ESM package per module with an export map, its declarations and the packages of imported modules as peer dependencies, and the WebAssembly bundle then holds only native sources.
- C and C++ headers per declaration: each record, enum, interface and callback has a header that compiles on its own, such as `shop/cart.hpp`, and the umbrella header of the module includes them in dependency order. Every target except Swift writes the same C headers, so the bundles of one app agree.
- Module YAML target blocks for every implemented target: output directory, C ABI prefix, C++ namespace, Objective-C module and prefix, Swift module, Kotlin package, Kotlin model source and Dart package. A module that declares Java and Kotlin gives its models to Java, and Kotlin uses those classes, so both bindings run side by side in one app. Swift modules import each other's declarations and share one `PolyGlue` support module and one `polyglue` C module, and Swift callbacks are closures with scoped, retained and one-shot lifetimes. The YAML also sets the case, prefix and suffix of generated names and files, and the indentation, line length, blank lines, braces, quotes and import order of generated sources. Without --target, the CLI generates every declared target. A project YAML generates every listed module and its dependency closure, each with its own settings.
- Version-matched C11/C++20 support for contexts, provider ownership, pinned calls, value tickets, arrays, lists, native async operations and process-wide service slots with change observation, with the C ABI in `polyglue/service.h`, generated typed service functions in C and typed service APIs in C++, Swift, Objective-C, Kotlin, Dart and JS/TS. The process runtime is created on first use, so applications never open a context to use a service.
- One app binary named once by `project.binary` or `module.binary`. The support opens it on the first call: `System.loadLibrary` with `JNI_OnLoad` on the JVM, one extension module in Python, `NativeLibrary.TryLoad` in C#, and `lib<binary>.so`, `<binary>.dll` or `<binary>.framework/<binary>` in Dart. JS/TS and Dart Web call one `await PolyGlue.load()`, and a missing binary fails with `MissingBinary` naming the file.
- Implementations named in the IDL with `@<language>.implementation("Class")` for Kotlin, Java, Swift, Objective-C, Dart, JS/TS, Python and C#. The first call through the empty service slot from any language creates the class once, and every failure returns owned error details that name the class and what to do. C and C++ implementations are reached through `static create()` and `static shared()`, which also return interfaces with async operations on every managed target.
- External types described in YAML: C++, Swift, Objective-C, Kotlin, Java, Dart Native, Dart Web, JS/TS, Python and C# keep the app's own type and convert it through an adapter the app writes, in operations, records, variants, optional values, results, map values, lists, generic records, callbacks and streams, also for live objects such as a map marker, and C uses the representation.
- Native references held by Kotlin, Java, Dart, JS/TS, Python and C# are released when the collector frees their owner, with an optional idempotent `release()` (`Dispose()` in C#) for releasing heavy resources at once.
- One core attachment per Dart isolate, JVM, Python interpreter, .NET, Swift, Objective-C and JavaScript host and one for C and C++ together, which closes alone with `PolyGlue.close()`, `ServiceRegistry.close`, `ServiceRegistry::close`, `ServiceRegistry.Close`, `PolyGlueObjcHost` or `polyglue_runtime_attachment_close` and leaves the other languages working. A call through a reference a closed language still holds fails with `ClosedAttachment`, or `closedContext` in Dart, before it reaches an implementation. Dart asks its VM which isolate a thread runs and never compares thread identities.
- `WeakRef<T>` to an interface on every target, which keeps no owner alive and locks to the interface while one lives: directly and inside records, optional values, lists, map values and results, in synchronous and async operations and in streams, in both directions.
- Owned error details on every fallible function of the runtime's C ABI, every synchronous call, provider table entry, async completion and failed stream end: a failure carries the operation's IDL identity, its phase and a bounded safe message in both directions, exposed by `polyglue::RuntimeError::details()`, `PolyGlueRuntimeError.details` in Swift, Kotlin and Java, `NSError` user info in Objective-C, `PolyGlueError.details` in Dart and JS/TS, and the `polyglue_error_details **` output in C.

[PROJECT.md](PROJECT.md) is the normative specification and states what is implemented and what is planned. [KANBAN.md](KANBAN.md) tracks the remaining work. Never claim a planned capability is implemented.

## Owner standards

Always write the product name as PolyGlue in documentation, headings, branding and user-facing text. Keep lowercase polyglue for technical identifiers such as the Python package, CLI command and repository path.

Follow the owner's [skills collection](https://github.com/paulocoutinhox/skills). Read the current applicable skill before changing its area. Do not install or update the collection automatically.

- Code Developer: general engineering and the profile of every changed language.
- Code Review: impact tracing, evidence-based findings and verification.
- Git: task-aware naming, reviewed snapshots, human author and explicit delivery authorization.
- Markdown Kanban: maintain the versioned KANBAN.md, explicitly authorized by the owner.
- README Creator, Editor Config, Git Ignore, Security Audit and PyPI Library: use them for their areas.
- Android App Testing, Apple App Testing and NPM Library: use them for the matching targets and artifacts.

For C, Objective-C, Java, Dart, C# and other languages without a dedicated profile, follow the other-languages research procedure and the actual compiler or SDK contract. The project rules in this file override optional general workflows.

## Architecture and repository map

The pipeline is: module YAML → source discovery → parsing → source analysis → target lowering → target profile → Jinja2 templates → transactional output with a source manifest. Templates render validated models only. Untrusted IDL and YAML can never execute code or choose arbitrary output paths.

- src/polyglue/: grammar (idl.lark), parser, immutable syntax, source analysis, YAML manifest loading, native lowering, target profiles, templates, output ownership and the CLI.
- support/: C11/C++20 companion support and host helpers for Swift, Objective-C, Kotlin/JNI, Dart Native and WASM32, copied into generated bundles.
- tests/: Python tests for the parser, analysis, configuration, generation and CLI. tests/native/ holds native support tests.
- examples/: IDL modules with real consumers and providers for each implemented target, used by CI.
- docs/: user documentation in simple English. getting-started.md is the first walkthrough, idl-feature-guide.md covers every IDL construct with C++, Swift and Kotlin usage, cross-layer-calls.md covers the service registry, configuration.md is the module YAML and CLI reference, templates.md covers custom templates and the template ID catalog, annotations.md lists every annotation, external-types.md covers host types and their adapters in every language, memory.md covers ownership and release, runtime.md covers the runtime, the compatibility checks and every status, examples.md lists every example and the workflows that run it, threading.md covers threads and isolates, troubleshooting.md covers build and run problems, test-matrix.md lists what each workflow runs and where, and languages/ holds one guide per language. Every page states only what is generated today, and its code comes from or is checked against code CI runs.
- .github/workflows/: one independent workflow per target plus the Python tooling and support workflows.
- tools/check-coverage.py: exact coverage verification.
- tools/ci-evidence.py: the per-job CI evidence record that every workflow uploads.
- tools/evidence-report.py: the evidence of one commit by kind, which fails when a workflow or a job has no passed result.
- tools/check-headers.py: compiles every generated C, C++ and Objective-C header on its own, which c.yml, cxx.yml and objective-c.yml run on their bundles.
- tools/type-positions.py: writes IDL modules that use every type alone in every position, and types of an app over each representation, which dart.yml generates and analyzes for Dart Native and Dart Web so no generated file misses an import.
- tools/check-docs.py: the Markdown link, anchor, code fence and documented command checks that docs.yml runs.
- tools/check-snippets.py, tools/snippets/ and conformance/snippets/: compile the code blocks of every page under docs/ against bindings generated from the IDL blocks of the page, which docs.yml runs. The context files name what a fragment uses and list each block that cannot compile with its reason, and a block that is neither compiled nor listed fails.
- tools/watchdog.py: runs a check under a time limit and prints the native stacks of a hung process before it fails, which dart.yml uses for every Dart check.
- conformance/ and tools/conformance.py: the conformance case inventory derived from the profile and the evidence harness. See PROJECT.md section 17.4.
- conformance/pairs/: one partner and one consumer per language, which interop.yml runs for every ordered pair.
- conformance/signatures/ and tools/signatures.py: the hand-written public signature inventory and the tool that compares it with the compiled or analyzed C, C++, Objective-C, Swift, Java, Kotlin, Dart, Python, C# and JavaScript artifacts. See PROJECT.md section 17.3.
- extras/images/: logo, language and platform images and the README overview image.
- build/ and dist/: ignored outputs.

## Development commands

Use uv with the CPython version in .python-version for development. The generator and the generated Python bindings support CPython 3.12 and newer, and CI tests every supported version.

- make sync: install the locked environment.
- make lint: Ruff lint and format checks.
- make format: apply formatting.
- make test: pytest with exact 100% statement and branch coverage verification.
- make dist: wheel and source distribution of the generator.
- uv run --locked polyglue analyze-sources --config path/to/module.yaml
- uv run --locked polyglue validate --config path/to/module.yaml
- uv run --locked polyglue generate --config path/to/module.yaml
- uv run --locked polyglue generate --config path/to/module.yaml --target cpp --output build/generated

Native, Apple, Android, Dart and WASM consumer commands are in the language guides under docs/languages/ and in each workflow.

## Code standards

Implement the final requested contract. Remove old APIs, config formats, aliases, migration branches, dead code and unused dependencies together with their callers. No hacks, hidden fallbacks, silent retries, fake defaults, swallowed errors or substitute implementations. ABI and version checks reject incompatible artifacts. Keep the simplest maintainable solution and do not add features, abstractions, tests or automation merely to show work.

Write code, identifiers, comments, documentation and commit messages in clear English. Use meaningful names, early returns, named intermediate results and visible error paths. Separate validation, computation, mutation, I/O and return with blank lines. Keep every ordinary function call, full signature and string literal on one source line. Name complex arguments first. Comments are rare, explain necessary intent, use complete sentences and contain no semicolons.

Give each class, enum, component, screen and view its own file, except for required language constructs.

Names never start or end with an underscore and never use an `m_` prefix. The only exceptions are underscores a language or toolchain gives meaning to: Dart library privacy, Python dunder names, the `_` placeholder, the ctypes `_fields_` attribute, platform macros such as `_WIN32` and C keywords such as `_Static_assert`, and the underscore Emscripten adds to exported symbols. Variables, parameters, fields and members use camelCase in every language except Python, including C, C++, Objective-C++, C ABI struct fields and generated C record fields. Types use PascalCase, except C types, functions and macros, which use snake_case with a prefix. Python follows PEP 8. A member that would clash with an accessor, parameter or generated local is named `stored<Name>`, and `stored_<name>` in Python. Support library C symbols and macros use `polyglue_` and `POLYGLUE_`, and its Objective-C classes use `PolyGlue`. Names generated from a user's IDL never carry PolyGlue: as in Djinni, they use the module name by default, such as `shop_cart_add`, `ShopCart` and `shop.h`, and the user can choose another prefix in the module YAML. Never use `pg_`, `PG_` or `PG`, which can clash with PostgreSQL.

### Filenames

Use hyphens for repository-owned multiword filenames and directories wherever the language and toolchain allow them, for example user-repository.idl, file-header.j2 and kotlin-android.yml. Exceptions: importable Python modules and packages, required files such as __init__.py, tool-enforced conventions such as Dart lowercase_with_underscores and Java public-type filenames, and standard names such as CMakeLists.txt, Package.swift and pyproject.toml. Default generated output follows the same policy.

### Formatting

UTF-8, LF, final newline and no trailing whitespace. Four spaces for native, Python, Swift, Kotlin, Java, C# and Dart, two for JS, TS, JSON, YAML, HTML, CSS, SVG and Markdown, tabs for Makefile recipes.

| Tool | Required setting |
| --- | --- |
| Ruff | line-length = 320, format.skip-magic-trailing-comma = true, lint.isort.split-on-trailing-comma = false |
| clang-format | ColumnLimit: 0 |
| swift-format | lineLength: 320 |
| SwiftLint | line_length: 320 |
| ktlint | max_line_length = 320 in the Kotlin section of .editorconfig |
| Prettier | printWidth: 320 |

Fix formatter configuration rather than accepting wrapped calls. No blanket lint or format disables.

### Language conventions

- Python: src layout, pyproject.toml, uv.lock, typed interfaces, focused classes, dataclasses where appropriate, pathlib, explicit encoding and narrow exceptions. All __init__.py files are empty. Import from defining modules. No TYPE_CHECKING branches, mutable global config, broad Any or shell-string subprocess commands.
- C: C11 public headers that also compile as C++, explicit fixed-width ABI, checked size arithmetic and explicit init, destroy and ownership. C ABI functions are grouped by component in files named after the component.
- C++: C++20, named namespaces, self-contained includes, one class or enum per file, no anonymous namespaces or using namespace in headers, RAII, rule of zero, unique ownership by default and no unclear raw owning pointers. Every function belongs to a class inside a named namespace, in support code, generated code, examples and tests alike. The only free functions are `main` and the `extern "C"` functions of a C ABI. Use narrow clang-format off/on regions around lambdas.
- Java/JNI: explicit checked mappings, bounded local references, correct thread-specific JNIEnv and exception translation.
- Kotlin/Android: structured coroutines, explicit scopes and dispatchers, no GlobalScope or unsafe non-null assertions. New sample UI uses MVVM.
- Objective-C: ARC, prefixes, nullability, explicit bridge ownership, module maps and Swift import metadata.
- Swift: structured concurrency, MainActor for UI, deliberate Sendable, no force casts or unwraps. New sample apps use MVVM.
- Dart/Flutter: explicit isolate ownership, typed APIs, native resources released by a finalizer with an optional `release()`. Native code calls Dart implementations and callbacks from any thread: the isolate thread calls inline, and another thread queues the call and waits for its result, as ffigen does for blocking Objective-C blocks. Never turn a synchronous Dart call into fire-and-forget work.
- C#: SafeHandle/IDisposable, rooted callbacks, cancellation-aware Task. Append Async only to genuinely async IDL operations.
- JavaScript/TypeScript: ESM, strict TypeScript, runtime input validation and exact BigInt mapping.
- WASM: explicit linear-memory bounds, exact integer conversions and no stale views.
- Markdown: portable CommonMark/GFM, correct relative links and anchors, labeled code fences and meaningful image alt text. User documentation uses simple English and short sentences, goes from setup to a working result, explains only what a user needs and shows code that compiles against the generated output.
- Documentation pages follow the owner's documentation rules: every feature shows every supported language (C, C++, Swift, Objective-C, Kotlin, Java, Dart, JS/TS, Python, C#) with both the implementation and the usage code, never prose alone; every code block is preceded by one label line that names its language and its action, such as `🍎 **Swift · Create a Cart**`, with no separate Implementation or Usage heading above it; headings and labels use Title Case and every sentence starts with a capital letter; headings and labels use emojis and short sections ordered for newcomers; IDL annotations go one per line above the declaration; interface examples show a `static create()` factory and a `static shared()` thread-safe singleton; and async is shown on interfaces and services with a common scenario such as an HTTP request. Examples use real application terms, never `Library` or `Bindings`. Ordinary code is shown without `use`, `with`, `using` or `try` blocks, and a language that offers such a form shows it in a separate block after the plain one. Garbage-collected languages release native references automatically, and the optional `release()` (`Dispose()` in C#) is explained for beginners: what it does and when to call it. C ABI names such as `polyglue_status` appear only in C code and in naturally snake_case languages such as Python, never in C++ code or C++ snippets.

## Generator and runtime rules

PROJECT.md owns the detailed contracts. The most important ones:

- Module YAML is the single configuration surface. Every setting is optional with a documented default. See PROJECT.md section 6.
- Public APIs must not leak generator complexity: native type names, no extra invocation types, deterministic private names for internal adapters. See PROJECT.md sections 7 and 9.
- Deterministic output: no timestamps or machine-specific absolute paths. Never overwrite unowned files or leave a stale successful manifest after a failed generation. Detect edited owned files and require explicit regeneration authorization. See PROJECT.md sections 9 and 10.
- No exceptions cross the ABI. No foreign callback, scheduler or deleter runs under internal locks. Validate sizes, ranges, encodings, handles and ABI compatibility at the real boundary. See PROJECT.md section 11.
- Name the owner of every task, callback, registration, handle, allocation, buffer and lock. Copies are explicit. Borrowed views are synchronous parameter-only borrows. See PROJECT.md section 12.
- One app binary: every module of an app compiles into one native library per platform and one WebAssembly module for the web, named once in the project or module YAML. On native platforms the support library opens it on first use with no application code, and a missing binary fails the first call with an error that names the file. On the web, JS/TS and Dart Web call one `await PolyGlue.load()` when the app starts, which accepts the WebAssembly location, so the app can show progress and handle a failure before it starts, and a call before it fails with a clear not-loaded error.
- Async is not a thread. No per-call worker, implicit pool or synchronous API faked by queueing work and blocking on it. The one waiting call is a native thread that calls code bound to another thread, such as a Dart isolate, which posts the call to that thread's event loop and waits for the result. The owning thread never waits on its own queue, an isolate that waits for another isolate runs the synchronous calls queued to itself meanwhile, and an ended owner fails the call. Caller cancellation does not prove provider work stopped. See PROJECT.md section 13.
- Do not introduce mandatory JSON serialization, Protocol Buffers, network RPC or compatibility layers with other tools.

## Security and privacy

Treat IDL, YAML, native inputs and external SDK output as untrusted. Templates are trusted developer input. Bound parser nesting and resource use. Reject path traversal and unintended symlink writes. Use subprocess argument arrays and timeouts. Never run commands from IDL.

Use least-privilege CI permissions, pinned actions and no credentials on untrusted pull requests. Keep secrets, signing material, .env files, personal data, logs, caches, .venv, build outputs and package archives out of commits.

## Dependencies

Use the newest stable releases of direct dependencies, GitHub Actions, SDKs and toolchains, verified from official upstream sources. No beta, RC or nightly versions without owner approval. Resolve coupled ecosystems together, such as Kotlin/AGP/Gradle/JDK, Xcode/Swift and Dart/Flutter. Document any older direct version as an explicit blocker. Pin actions to the release commit SHA with the tag in a comment. Keep lockfiles committed and update them deliberately. No automatic dependency-update pull requests.

## Testing and CI

Keep exact 100% statement and branch coverage for every production file in src/polyglue, with no exclusions. Every test protects a real invariant, a reachable defect, a distinct conversion or lifecycle path or a platform integration risk. No trivial getter tests, duplicate assertions or tests written to inflate counts.

Generated code is proven only by compiling and running it with real toolchains. Each target workflow checks out the exact revision, installs the locked generator, generates fresh bindings, compiles and runs its own tests. Report build-only, simulator, emulator, browser and physical-device evidence separately. Missing tools or devices are blockers, never passes. A generated declaration or a successful compile does not prove interoperability. Documentation is not executable evidence.

Use local machines and GitHub-hosted CI with native toolchains on their real host platforms. No paid or self-hosted cloud batches. Record actual exits tied to the candidate revision.

Before delivery, compare README.md, AGENTS.md, PROJECT.md and docs/ with actual behavior, and remove obsolete code, dead files and redundant tests within scope. At final stabilization, complete at least ten distinct full reviews against the specification, fix confirmed issues and rerun the relevant tests.

## Git and delivery

Work on the current main branch. Do not create branches, pull requests or merge commits unless the owner asks. Inspect git status, diffs and the configured author before staging. Preserve unrelated user changes, stage explicit paths, check git diff --cached --check and review the staged diff. Use short imperative conventional subjects such as fix: retain callback owner. No invented task IDs or generated-by footers. Do not push, reset, clean, stash, amend, rewrite history or create tags without explicit authorization.

## Version and release policy

Maintain version 0.0.1 in pyproject.toml. Do not change it unless the owner asks. No tags, GitHub Releases or registry publication without explicit approval. Production PyPI publication requires every PROJECT.md acceptance gate on the exact revision and the owner's approval. The future trusted publisher is project polyglue, owner polyglue, repository polyglue, workflow publish.yml and environment pypi. CI builds and tests only.

## README

Keep README.md in English with the centered logo, name and tagline, a direct definition, at most three short Project paragraphs, brief features, the Languages and Platforms image groups, documentation, contributing, support, license and author credit. Use only the approved overview image at extras/images/how-it-works.svg. No version, tutorial code, Mermaid or status disclaimers. Keep language and platform images at 512 × 512, displayed at 88 × 88, in extras/images/languages/ and extras/images/platforms/. Keep the language and platform lists aligned with PROJECT.md section 2. Keep Mermaid diagrams in PROJECT.md only, one per major contract.
