# PolyGlue

PolyGlue is a Python code generator, in the line of Djinni and PyDjinni. The user describes interfaces, records, enums and callbacks in IDL files, and PolyGlue writes the code that lets C, C++, Swift, Objective-C, Kotlin, Java, Dart, JavaScript, TypeScript, Python and C# call each other in one process, in both directions.

This file holds what an agent must know before it changes the project: the principles, how it works, where things are and the rules. The pages under `docs/` hold the details, and [Where to Read More](#where-to-read-more) names the page for each subject.

## Principles

1. **Generate the code of the IDL and nothing else.** PolyGlue never acts as the user. It does not build, load, package, sign or publish an app, and it writes no file for a build system. What belongs to the app, such as calling `System.loadLibrary` before the first call in Kotlin and Java, is documented and not generated. The only exceptions are the Dart `pubspec.yaml`, because Dart finds code only through a package, and the support of C#, Python and Dart, which opens the library because the bindings of those languages name the library they call.
2. **The user works with their own code and never notices PolyGlue.** The public API is the one of the IDL, with the types and names of each language, and nothing internal is public. What connects a type to native code sits below it in the same file, where the language can hide it, and the support folder is one that nobody opens.
3. **Keep it simple.** Never add a feature, a type, a setting or an annotation that the owner did not ask for. Never claim a capability that does not exist.
4. **Never design for backward compatibility.** Change the API, the ABI, the YAML, the file names and the output when the result is simpler. Update every example and page in the same change, and leave no alias, shim or migration note.
5. **What the owner asks for one language holds for all of them.** Apply it to the output, the tests and the documentation of every language. When a language cannot follow, tell the owner why.
6. **A change is finished only when the documentation and this file match it.** No change is too small for this, as [Every Change](#every-change) explains.

## Every Change

A change to the code, the output, a setting, a name or a behavior carries this work in the same delivery:

1. Search `docs/`, `README.md`, the examples and the comments for every statement about what changed, also by its old name and in other words. Correct each one, in every language it affects.
2. Read this file again. Correct what is no longer true, remove what no longer serves an agent and add a rule only when the owner decided it.
3. Remove what the change left without use: files, tests, settings, templates and CI steps.
4. Run `tools/check-docs.py`, `tools/check-snippets.py` for the changed pages and the tests of what changed.

These tools find broken links and code that does not compile. They do not find a sentence that became false, so the search of the first step is never optional.

## How It Works

The user writes IDL files and one YAML file per module, which names the module, its sources and its targets. A project YAML lists the modules of an app. Two commands write files:

- `polyglue support` copies the support library to one folder per app. It replaces the whole folder.
- `polyglue generate` writes the `generated` folder of each module. It stops when the support folder is missing or belongs to another version. `polyglue validate` checks the same without writing.

The generator is a pipeline: YAML → source discovery → parser → source analysis → lowering to a plan of native types → profile of the target language → Jinja2 templates → output that replaces the old files as a whole. Templates only render a validated plan. `polyglue-manifest.json` lists the files PolyGlue owns, and it never overwrites a file it does not own or one that somebody edited.

A call crosses in three layers:

1. **The generated code** of a module names its members and methods. Every language converts to and from the public C++ types, which are the hub.
2. **The support** holds one conversion for each kind of type, the JNI, wire and host code, and the public types a language lacks, such as `Result` in Kotlin.
3. **The runtime** is the core in C++ behind a C ABI. It owns references, async operations, streams, shared buffers, error details and one service slot per interface for the whole process. Each language attaches to it once and can detach alone.

All modules of an app compile into one native library, the app binary, named after the product, such as `libshop.so`, or into one WebAssembly module.

### Generated Folders

| Folder | Content |
| --- | --- |
| `cpp`, `c` | The public C++ and C headers, one for each declaration. `c/internal` implements the C API. |
| `swift`, `kotlin`, `java`, `dart`, `csharp` | One file for each type, with the code that connects it to native code below it. A folder `internal` holds only what belongs to no type of the module, such as the adapter of an external type. |
| `js` | One JavaScript file and its TypeScript declarations for each module |
| `objc`, `python` | One file for each type. `internal` holds the C++ or Objective-C++ code behind it. |
| `bridge` | All C++ code that connects the languages and belongs to no single one. `common` describes the types and methods of the module to the support, `jni` serves Kotlin and Java, and `wire` serves Dart, C# and WebAssembly. |

## Repository Map

| Path | Content |
| --- | --- |
| `src/polyglue/` | The generator: `idl.lark`, parser, analysis, YAML configuration, lowering, one profile per language, `templates/`, output and the CLI |
| `support/` | The support library: `core` is the runtime, `c` and `cpp` hold the native API, `jni`, `wire`, `wasm` and each language folder hold host code, and `cmake` holds generic build functions |
| `tests/` | Python tests of the generator, and `tests/native/` for the support |
| `examples/` | IDL modules with real callers and implementations in every language, which CI runs |
| `conformance/` | `pairs/` calls every language from every other one, `signatures/` compares the public APIs, and `snippets/` gives context to the code of the docs |
| `docs/` | User documentation |
| `tools/` | Checks of coverage, docs, snippets, headers, signatures, hangs and CI evidence |
| `.github/workflows/` | One workflow per target, plus the ones of the generator, the support, the compilers, the language pairs, the docs, the release and the checks started by hand |

## Where to Read More

| Subject | Page |
| --- | --- |
| Every IDL construct, in every language | [IDL feature guide](docs/idl-feature-guide.md) |
| First steps, from the IDL to a running app | [Getting started](docs/getting-started.md) |
| YAML settings, commands and the app binary | [Configuration](docs/configuration.md) |
| Annotations | [Annotations](docs/annotations.md) |
| What one language offers and how it builds | [Language guides](docs/languages/) |
| Services and implementations named in the IDL | [Cross-layer calls](docs/cross-layer-calls.md) |
| Building with CMake, Gradle, SwiftPM and others | [Build integration](docs/build-integration.md) |
| Types of the app and their adapters | [External types](docs/external-types.md) |
| Ownership, release and weak references | [Memory](docs/memory.md) |
| Threads, isolates, cancellation and detaching | [Threading](docs/threading.md) |
| The runtime, compatibility checks and statuses | [Runtime](docs/runtime.md) |
| Custom templates and the list of template IDs | [Templates](docs/templates.md) |
| Generator errors, and build and run problems | [Diagnostics](docs/diagnostics.md) and [Troubleshooting](docs/troubleshooting.md) |
| What CI runs and what each example proves | [Test matrix](docs/test-matrix.md), [Examples](docs/examples.md) and [Acceptance](docs/acceptance.md) |
| Untrusted inputs and their tests | [Security review](docs/security-review.md) |

## Commands

Use uv with the Python version of `.python-version`. The generator and the Python bindings support CPython 3.12 and newer.

| Command | What it does |
| --- | --- |
| `make sync` | Installs the locked environment |
| `make lint` and `make format` | Checks and applies the Ruff format |
| `make test` | Runs the Python tests and requires 100% coverage |
| `make dist` | Builds the wheel and the source package |
| `uv run --locked polyglue generate --config path/to/module.yaml` | Runs the generator from the sources |
| `cmake -S tests/native -B build/native` | Configures the native tests of the support |

The workflow of each target has the commands that build and run its examples.

## Generator Rules

- A public API never names PolyGlue, except for a type its language does not have, the base class of a Swift class and the ABI types of the C and C++ headers.
- The code that connects a type to native code shares its file only where the language hides it: `private` in Kotlin, `package` or `private` in Swift, the package in Java, the namespace `Internal` in C# and the exports of the package in Dart. A header hides nothing, so C, C++ and Objective-C keep that code in files of its own.
- Public APIs use the types of the language: its standard library, or the platform library every app has, such as Foundation. A PolyGlue type appears only when the language has none for the job. Precision or a rare edge case is no reason for a wrapper: convert, and fail with a clear error when a value cannot exist there.
- Generated names never carry PolyGlue. They use the name of the module, such as `ShopCart`, and the user can choose another prefix.
- A generated class, method or file exists only when it does something.
- Code of different languages never shares a folder, and a header never exists only to include others.
- The first level of `generated` holds one folder for each language and `bridge`. New code that connects languages goes inside `bridge`, never in a folder next to it.
- The YAML is the only configuration. Every setting is optional and has a documented default.
- Output is deterministic, without timestamps or absolute paths.
- No generated file, support file, comment or message names a build tool or an IDE. That belongs in `docs/`.
- A comment that only hides a warning of one tool, such as `@vite-ignore`, never enters the generated code or the support. Prove that the code works with that tool, and show in `docs/` how the app or its SDK hides the warning in its own settings. When the warning shows a real failure, fix the code.
- The app binary has the name of the product, without a suffix such as `native`, `core` or `bridge`.
- When the variables, filters or macros of a template family change, or a generated header its templates include moves, raise its version in `src/polyglue/template_catalog.py`, the page of the templates and the example templates.

## Runtime Rules

- No exception crosses the ABI. Validate sizes, ranges, encodings, handles and ABI versions at the boundary. A failure carries the operation, the phase and a safe message.
- No code of the app runs under an internal lock: no callback, executor or destructor.
- Every task, callback, handle, allocation, buffer and lock has a named owner. Copies are explicit, and a borrowed view lives only during a synchronous call.
- Async is not a thread. PolyGlue creates no thread for a call and has no pool. The one call that waits is a native thread that calls code bound to another thread, such as a Dart isolate.
- A cancellation asks the implementation to stop. It does not prove that the work stopped.
- Garbage-collected languages release native references with the collector, and an explicit release is optional.
- Every CPU architecture of a platform works, 32-bit ones included. When one fails, fix it, and never exclude it without the decision of the owner.
- Do not add JSON, Protocol Buffers, network calls or compatibility with other generators.

## Code Rules

- Implement the final contract. Remove dead code, old names and unused dependencies with their callers. No hacks, hidden fallbacks, silent retries or swallowed errors.
- Write code, comments, docs and commits in clear English. Comments are rare, explain intent, use complete sentences and have no semicolons.
- Keep every call, signature and string literal on one line. Fix the width of the formatter instead of wrapping: Ruff, swift-format, SwiftLint, ktlint and Prettier use 320, and clang-format uses `ColumnLimit: 0`.
- Separate validation, computation, mutation, I/O and return with blank lines. Prefer early returns and named intermediate values.
- One class or enum per file. File names use hyphens, except where a language or tool requires another form.
- Four spaces of indentation. Two in handwritten Dart, JSON, YAML, HTML, CSS and Markdown, and tabs in Makefiles.
- A name says what the thing does or represents, in the output too: a `Proxy` calls an object of another language, a `Codec` converts a value and a `Bridge` connects a type to native code.
- Names never start or end with an underscore, except where the language gives it a meaning, and never use `m_`. Members use camelCase in every language except Python. C types and functions use snake_case with a prefix. A member that clashes with an accessor is `stored<Name>`.
- The support uses the prefixes `polyglue_`, `POLYGLUE_` and `PolyGlue`. Never use `pg_`, `PG_` or `PG`.

| Language | Rules |
| --- | --- |
| Python | Typed, focused classes, `pathlib`, explicit encodings and narrow exceptions. Empty `__init__.py` files, no `TYPE_CHECKING` and no shell strings. |
| C | C11 headers that also compile as C++, fixed-width types and checked size arithmetic |
| C++ | C++20, RAII and unique ownership. Every function belongs to a class in a named namespace, except `main` and `extern "C"` functions. No anonymous namespace. Put `clang-format off` and `on` around lambdas. |
| Kotlin and Java | Structured coroutines, no `GlobalScope`, no `!!`, bounded JNI references and the `JNIEnv` of the current thread |
| Swift and Objective-C | Structured concurrency, deliberate `Sendable`, no force casts or unwraps, ARC and nullability |
| Dart | An isolate owns its objects. A synchronous call never becomes fire-and-forget work. |
| C# | `SafeHandle`, rooted callbacks and cancellation. Only async operations end with `Async`. |
| JavaScript and WebAssembly | ES modules, strict TypeScript, exact `BigInt`, checked memory bounds and no stale views |

## Documentation Rules

- Write simple English in short sentences, for a reader who only wants to use PolyGlue. State only what exists now, without history.
- Every feature shows every language, with the implementation and the usage. Code comes first, and prose explains what the code does not show.
- One label line goes before each code block and names the language and the action, such as `🍎 **Swift · Create a Cart**`. Headings and labels use Title Case and an emoji.
- Examples use terms of real apps, such as Shop and Cart. Interfaces show a `static create()` factory and a `static shared()` singleton, and async examples use a common case, such as an HTTP request.
- Show ordinary code first, without `use`, `with`, `using` or `try`. The form with one of them comes in a separate block.
- C names such as `polyglue_status` appear only in C and Python code and in `extern "C"` functions.
- `tools/check-snippets.py` compiles every code block. A block that cannot compile is listed with its reason in `conformance/snippets/`.
- `README.md` stays short: logo, definition, features, images of languages and platforms, links, license and author. It has no version and no tutorial.
- Write the product name as PolyGlue, and `polyglue` only for the package, the command and paths.

## Security and Privacy

- Treat IDL, YAML and native input as untrusted. They never run code or choose an output path. Bound nesting and resources, and reject path traversal and symlink writes.
- Start processes with argument lists and time limits.
- Give CI the least permissions, pin actions to a commit and keep secrets, logs and build outputs out of commits.
- Never name a company, client or app that uses PolyGlue, anywhere, chat included. Say "a consumer", and use invented names in examples.

## Tests and CI

- The Python code keeps 100% statement and branch coverage, without exclusions.
- Generated code is proven only when it compiles and runs with the real toolchain. Say apart what only compiled and what ran on a host, a simulator, an emulator, a browser or a device.
- Every test protects a real rule. Before you add a test or a job, name what it catches that nothing else does, and remove the ones that became a repeat.
- Linux runs every example once. Another system or version repeats a check only when it can fail there for its own reason. Python runs on the oldest and the newest version, and Android on the oldest and a current one.
- Use local machines and the runners of GitHub. No paid cloud.
- A hang or a flaky failure is a defect. Find its cause before you run it again.

## Dependencies

Use the newest stable releases, checked at the official source, and no beta without the approval of the owner. Update coupled tools together, such as Kotlin, AGP, Gradle and the JDK. Lockfiles stay committed.

## Git and Releases

- Load the `git` skill of the [owner's collection](https://github.com/paulocoutinhox/skills) before you stage, commit or push, and the skill of an area before you change it, such as `code-developer`, `code-review`, `markdown-docs` or `pypi-library`. The rules of this file win over a skill.
- Work on `main`, without branches or pull requests unless the owner asks. Use one short conventional subject and no trailers.
- `main` holds one commit without a parent. A delivery amends it and runs `git push --force-with-lease=refs/heads/main:<observed-sha>` after a check that the remote tip is the one last reviewed. No other history rewrite is authorized.
- A delivery with only Markdown, `docs/` or `extras/` ends its subject with ` [skip ci]`, and the next one with code removes it. Run the docs checks locally first, because CI does not. Never put a path filter on `push`, which starts nothing here.
- After each delivery, delete the old runs of GitHub Actions. Keep the ones of the last commit that started CI and of the releases.
- Do not change the version, create a tag or a GitHub Release, or publish without the approval of the owner for that version. PyPI never accepts a version twice.
- To publish, start `publish.yml` by hand on a commit whose workflows all passed. It uploads the package that the Python workflow tested.
