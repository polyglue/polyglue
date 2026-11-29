# Generate C and C++ bindings

PolyGlue's native backend accepts one source module with public records and synchronous interface operations. Fields and arguments use fixed-width integers or nonempty records made from those values. Operations can also return `void`. Unsupported declarations produce a diagnostic before publication.

Use the [calculator IDL](../examples/native/idl/calculator.idl) to try the implementation.

```bash
uv sync --locked
mkdir -p build
uv run --locked polyglue validate --config examples/native/module.yaml --target cpp
uv run --locked polyglue generate --config examples/native/module.yaml --target cpp --output build/generated-native
cmake -S examples/native -B build/consumer -DPOLYGLUE_GENERATED_DIR="$PWD/build/generated-native" -DPOLYGLUE_CPP_SAMPLE=ON -DCMAKE_BUILD_TYPE=Release
cmake --build build/consumer --parallel
ctest --test-dir build/consumer --output-on-failure
```

The C target emits `polyglue-native.h` with record layouts, typed provider tables and calls. The C++ target includes that header and adds `polyglue-native.hpp` with native records, abstract provider classes and consumers under the IDL module namespace. C++ providers implement the declared abstract class. `bind` transfers the provider on success. `connect` retains an independent ticket for the returned proxy. C wrappers return `pg_status`. C++ proxies translate unsuccessful invocation statuses to `polyglue::RuntimeError`.

The output bundle includes the native [support sources](native-support.md) from the installed generator and a manifest with SHA-256 hashes. Use the bundled `support/CMakeLists.txt` from your native project and link `PolyGlue::runtime` for C or `PolyGlue::cpp` for C++. Native compilation can run independently of the generator.

Choose a dedicated output directory under an existing parent. PolyGlue replaces a bundle only when its manifest identifies the same module and target and its contents are owned. Identical runs preserve existing files. Review edited artifacts before passing `--overwrite-owned`. Use a separate directory when selecting a different target.

This is the initial native profile. Managed target adapters, async operations, collections, generic records, and the full naming and template configuration remain open.
