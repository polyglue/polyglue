# Native support prototype

The C11 header `polyglue/abi.h` and C++20 library provide explicit context controls, native provider ownership tickets and synchronous invocation pins. The repository builds the prototype as the CMake target `PolyGlue::runtime`. C++ callers can link `PolyGlue::cpp` for typed RAII invocation pins. The ABI remains a candidate until the representative foreign-host tests in [the specification](../PROJECT.md#127-physical-abi-baseline-and-compatibility-gates) pass.

## Ownership and invocation

1. Open a context to acquire its unique control ticket. Control tickets authorize closing admission and releasing the drained context.
2. Create a provider with a native function table whose first member is `pg_abi_header`. Supply a contract digest, a cookie and a nonthrowing destruction callback. Successful creation takes the cookie's ownership. On failure the caller retains ownership. The table stays immutable and alive until the callback completes.
3. Retain a provider for each independent owner. A copied token preserves the original ticket, so only one release can consume it.
4. Enter an invocation with the expected contract and table size. Success yields a pinned table and cookie for the typed synchronous call. The native caller invokes the function and leaves the pin, or lets the C++ pin leave at scope exit. Borrow the table and cookie for that pin's lifetime.
5. Close the context to revoke admission. It reports `PG_DRAIN_PENDING` while any provider owner, invocation pin or destruction callback remains. Release the control after the context drains.

A provider destruction callback runs on the caller of the last provider or invocation release. Its native owner selects a provider that can be destroyed on any participating thread. The runtime releases its internal lock before destruction, so callbacks can reenter it. The consumer supplies valid, aligned, nonoverlapping output storage and closes contexts before unloading code.

The candidate token has a 128-bit runtime origin, a 64-bit context ID and a 64-bit ticket field. The field uses two low bits for kind and a monotonically increasing sequence in the remaining bits. Zero is invalid. Externally owning tickets and internal invocation pins are validated separately and IDs are never reissued within one runtime instance. The prototype uses an origin initialized from native C++ entropy. Cross-image bootstrap and the portable WASM representation still require proof.

## Execute the native tests

```bash
cmake -S tests/native -B build/native -DCMAKE_BUILD_TYPE=Release
cmake --build build/native --parallel
ctest --test-dir build/native --output-on-failure
```

The C test uses a handwritten typed function table to exercise the ABI directly. The C++ test uses coordinated threads to verify that closing admission does not interrupt an invocation that already holds a pin, and that draining includes actual callback completion. See [native generation](native-generation.md) for the independent generated C and C++ consumer fixtures. Managed host adapters remain open.
