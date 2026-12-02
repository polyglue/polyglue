# Python

PolyGlue generates a Python package and one CPython extension module. Python code calls interfaces implemented in C++, and C++ calls interfaces implemented in Python, inside one process. The generated bindings need CPython 3.12 or newer and no third-party package.

The code on this page comes from [examples/python](../../examples/python), which CI builds and runs on Linux and Windows.

## Generate and build

Add a `python` target to `module.yaml`. `package` is the name you import, and it defaults to the module name in snake_case.

```yaml
module:
  name: atelier
sources: [atelier.idl]
targets:
  cpp:
    namespace: atelier
  python:
    package: atelier
```

Generate the Python bundle and the C++ bundle that holds the C++ implementation side:

```bash
polyglue generate --config examples/python/module.yaml --target python --output build/python
polyglue generate --config examples/python/module.yaml --target cpp --output build/cpp
```

The Python bundle contains:

| Path | What it is |
| --- | --- |
| `python/atelier/` | The generated package: `api.py` with the public names, `bindings.py` with the types and an empty `__init__.py` |
| `python/polyglue_support/` | The PolyGlue Python runtime: `PolyGlueStatus`, `PolyGlueError` and `ServiceRegistry` |
| `atelier-python.cpp` | The source of the CPython extension module `atelier_native`, named after the package |
| `polyglue-integration.cmake` | Attaches the extension source and the support it needs to a CMake target |

Build the extension module with CMake. It holds the generated glue, your C++ implementation and the static factories, so all of them share one PolyGlue core. `Python3_add_library` gives the module the file name CPython expects. Build it outside the generated bundle, so generating again never finds files it does not own.

```cmake
find_package(Python3 3.12 REQUIRED COMPONENTS Interpreter Development.Module)
include("${POLYGLUE_PYTHON_BUNDLE}/polyglue-integration.cmake")

Python3_add_library(atelier_native MODULE WITH_SOABI cpp/studio.cpp "${POLYGLUE_CPP_BUNDLE}/atelier.cpp")
polyglue_attach_atelier(atelier_native)
target_include_directories(atelier_native PRIVATE "${POLYGLUE_CPP_BUNDLE}")
set_target_properties(atelier_native PROPERTIES LIBRARY_OUTPUT_DIRECTORY "$<1:${CMAKE_BINARY_DIR}/modules>")
```

Put the bundle's `python` folder and the folder of the extension module on the import path, for example with `PYTHONPATH=build/python/python:build/extension/modules`. Importing the package checks that the extension module was built from the same generation, and it raises `PolyGlueError` with `INCOMPATIBLE_CONTRACT` when it was not. Run Python with `-B` or `PYTHONDONTWRITEBYTECODE=1` while it imports from the generated bundle, because a `__pycache__` folder inside the bundle is a file PolyGlue does not own, and the next generation stops with `OUTPUT_UNOWNED`. An installed copy of the package has no such limit.

## Call C++ from Python

An interface implemented only in C++, such as `interface Studio +cpp`, becomes a class you call. Its static operations are static methods, so a C++ factory is an ordinary call:

```python
from atelier.api import Studio

studio = Studio.create("Hello")
print(studio.greet("Ana"))
```

## Release a reference

A reference to a C++ object keeps that object alive. You do not need to free it. When your code no longer uses the reference, Python collects it and PolyGlue releases the C++ object.

Call `release()` only when the object holds something heavy, such as a camera, a file or a network connection, and you want it freed now instead of whenever Python collects the reference:

```python
camera = Studio.create("Camera")
print(camera.greet("Ana"))
camera.release()
```

`release()` frees the native reference at once. Calling it again does nothing. A call through a released reference raises `PolyGlueError` with `STALE_HANDLE`.

A `with` block is the same as calling `release()` when the block ends:

```python
with Studio.create("Scoped") as studio:
    print(studio.greet("Ana"))
```

## Implement an interface in Python

An interface Python may implement, such as `interface Listener +cpp +python`, becomes an abstract base class. Subclass it and pass your object to C++ as an ordinary argument:

```python
from atelier.api import Listener, Profile


class PythonListener(Listener):
    def heard(self, profile: Profile) -> int:
        return profile.age


studio.announce(PythonListener(), profile)
```

C++ calls `heard` on the thread it runs on. PolyGlue takes the interpreter lock for the call and releases it while native code runs, so a C++ call that calls back into Python never deadlocks. When C++ keeps the object, it stays alive until C++ releases it.

An interface without markers can be implemented in any language, so it is both a base class you subclass and a type C++ objects come back as.

## Errors

A failed call raises `PolyGlueError`. Its `status` is a `PolyGlueStatus`, such as `PolyGlueStatus.MISSING_SERVICE`, and its `message` carries the details the failing side published, when there are any.

A Python implementation raises `PolyGlueError` to report a specific status. Any other exception reaches the caller as `PROVIDER_FAILED`, with the exception text as the message. Python exceptions never cross into C++.

```python
from polyglue_support.error import PolyGlueError
from polyglue_support.status import PolyGlueStatus

raise PolyGlueError(PolyGlueStatus.NOT_READY)
```

A wrong argument type raises `TypeError` before the call reaches native code. A value out of range raises `PolyGlueError` with `INVALID_ARGUMENT`, and a `float32` that would lose precision raises it with `PRECISION_LOSS`.

## Services

Service slots hold one implementation per interface, shared by every language in the process. `ServiceRegistry` takes the interface class:

```python
from atelier.api import Store
from polyglue_support.services import ServiceRegistry

ServiceRegistry.set(Store, PythonStore())
store = ServiceRegistry.get(Store)
store.put("tea", 2)
```

`get` returns a reference that reaches whatever the slot holds at each call. A call made while the slot is empty raises `PolyGlueError` with `MISSING_SERVICE`. `set` exists only for interfaces Python may implement, `clear` empties the slot and `contains` tells you whether it holds an implementation.

## Types

| IDL | Python |
| --- | --- |
| `bool` | `bool`. An `int` is rejected |
| `int8` to `int64`, `uint8` to `uint64` | `int`, checked against the range. A `bool` is rejected |
| `float32`, `float64` | `float`. A `float32` must be exactly representable |
| `string` | `str` |
| `bytes` | `bytes`. `bytearray` and `memoryview` are copied |
| `optional<T>` | `T \| None` |
| `record` | Frozen dataclass with slots |
| `enum` | `enum.Enum` with `SCREAMING_SNAKE_CASE` members |
| `flags` | `enum.IntFlag` that rejects undeclared bits |
| `variant` | A base class and one frozen dataclass per case, such as `ShapeCircle(value)` for `Shape.Circle` |
| `interface` | An abstract base class when Python may implement it, otherwise a class you call |

Names follow PEP 8: methods, fields and parameters are snake_case, and enum members are `SCREAMING_SNAKE_CASE`. `targets.python.naming` changes them, and `@python.name` renames one declaration. A name that is a Python keyword fails with `PYTHON_NAME_COLLISION`.

## Not available yet

These fail with `NATIVE_UNSUPPORTED` instead of generating partial bindings:

- Lists, arrays, sets and maps, `Result`, `uuid`, dates and times.
- Async operations, callbacks and streams.
- Interface inheritance, interface references inside records or optionals, cancellation tokens and weak references.
- Constants, field defaults and modules that import other modules.

## Next steps

- [IDL feature guide](../idl-feature-guide.md) lists every IDL feature.
- [Call code across languages](../cross-layer-calls.md) explains service slots in depth.
- [Configuration](../configuration.md) lists every `module.yaml` setting.
