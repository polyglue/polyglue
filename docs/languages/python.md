# 🐍 PolyGlue for Python

PolyGlue generates a Python package and one CPython extension module. Python code calls interfaces implemented in C++, and C++ calls interfaces implemented in Python, inside one process. The generated bindings need CPython 3.12 or newer and no third-party package.

The code on this page comes from [examples/python](../../examples/python), which CI builds and runs on Linux and Windows.

## 🛠️ Generate and Build

Add a `python` target to `module.yaml`. `package` is the name you import, and it defaults to the module name in snake_case.

📄 **YAML · Declare the Atelier Module**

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

💻 **Shell · Generate the Python and C++ Code**

```bash
polyglue generate --config examples/python/module.yaml --target python --output build/python
polyglue generate --config examples/python/module.yaml --target cpp --output build/cpp
```

The Python bundle contains:

| Path | What it is |
| --- | --- |
| `python/atelier/` | The generated package: `api.py` with the public names, `bindings.py` with the types and an empty `__init__.py` |
| `python/polyglue_support/` | The PolyGlue Python runtime: `PolyGlueStatus`, `PolyGlueError` and `ServiceRegistry` |
| `atelier-python.cpp` | The glue of the `atelier` module, which becomes a submodule of the app binary |
| `support/python/polyglue-binary.cpp` | The init function of the app binary, the extension module `atelier_native` |
| `polyglue-integration.cmake` | Attaches the glue, the init function and the support they need to a CMake target |

Build the app binary with CMake. It is one CPython extension module that holds the glue of every module of your app, your C++ implementation and the static factories, so all of them share one PolyGlue core. Its name comes from the YAML: `atelier_native` for the `atelier` module by default, or the name you set in `project.binary` or `module.binary`. See [The App Binary](../configuration.md#-the-app-binary). `Python3_add_library` gives the module the file name CPython expects. Build it outside the generated bundle, so generating again never finds files it does not own.

🛠️ **CMake · Build the Python Extension Module**

```cmake
find_package(Python3 3.12 REQUIRED COMPONENTS Interpreter Development.Module)
include("${POLYGLUE_PYTHON_BUNDLE}/polyglue-integration.cmake")

Python3_add_library(atelier_native MODULE WITH_SOABI cpp/studio.cpp "${POLYGLUE_CPP_BUNDLE}/atelier.cpp")
polyglue_attach_atelier(atelier_native)
target_include_directories(atelier_native PRIVATE "${POLYGLUE_CPP_BUNDLE}")
set_target_properties(atelier_native PROPERTIES LIBRARY_OUTPUT_DIRECTORY "$<1:${CMAKE_BINARY_DIR}/modules>")
```

To add a second module, generate it from a project file with `--module`, include its `polyglue-integration.cmake` too and call its attach function on the same target. The [example](../../examples/python) builds `atelier` and `framing` into one `atelier_native`.

Put the bundle's `python` folder and the folder of the extension module on the import path, for example with `PYTHONPATH=build/python/python:build/extension/modules`. The first call imports the app binary. When it is missing, that call and every later one raise `PolyGlueError` with `MISSING_BINARY`, and the message names it. When the binary does not link this module, or links it from another generation, the call raises `PolyGlueError` with `INCOMPATIBLE_CONTRACT`. Run Python with `-B` or `PYTHONDONTWRITEBYTECODE=1` while it imports from the generated bundle, because a `__pycache__` folder inside the bundle is a file PolyGlue does not own, and the next generation stops with `OUTPUT_UNOWNED`. An installed copy of the package has no such limit. The app binary loads only in the main Python interpreter, so a call from a subinterpreter fails with `MISSING_BINARY` and a message that says so.

## 🔌 Call C++ from Python

An interface implemented only in C++, such as `interface Studio +cpp`, becomes a class you call. Its static operations are static methods, so a C++ factory is an ordinary call:

🐍 **Python · Create a Studio and Greet Someone**

```python
from atelier.api import Studio

studio = Studio.create("Hello")
print(studio.greet("Ana"))
```

## ♻️ Release a Reference

A reference to a C++ object keeps that object alive. You do not need to free it. When your code no longer uses the reference, Python collects it and PolyGlue releases the C++ object.

Call `release()` only when the object holds something heavy, such as a camera, a file or a network connection, and you want it freed now instead of whenever Python collects the reference:

🐍 **Python · Release a Camera Studio Right Away**

```python
camera = Studio.create("Camera")
print(camera.greet("Ana"))
camera.release()
```

`release()` frees the native reference at once. Calling it again does nothing. A call through a released reference raises `PolyGlueError` with `STALE_HANDLE`.

A `with` block can release the object for you. Python releases it as soon as the code leaves the indented block: when the block ends normally, when the code returns from inside it, and when an error is raised inside it. Use it for an object you need only for a short task. After the block, a call through the object raises `PolyGlueError` with `STALE_HANDLE`.

🐍 **Python · Release a Studio When the Block Ends**

```python
with Studio.create("Scoped") as studio:
    print(studio.greet("Ana"))
```

The `with` block does the same work as calling `release()` in a `finally` block, which runs even after an error:

🐍 **Python · Release a Studio in a Finally Block**

```python
studio = Studio.create("Scoped")

try:
    print(studio.greet("Ana"))
finally:
    studio.release()
```

## 🧩 Implement an Interface in Python

An interface Python may implement, such as `interface Guest +cpp +python`, becomes an abstract base class. Subclass it and pass your object to C++ as an ordinary argument:

🐍 **Python · Implement the Guest in Python**

```python
from atelier.api import Guest, Profile


class PythonGuest(Guest):
    def heard(self, profile: Profile) -> int:
        return profile.age


studio.announce(PythonGuest(), profile)
```

C++ calls `heard` on the thread it runs on. PolyGlue takes the interpreter lock for the call and releases it while native code runs, so a C++ call that calls back into Python never deadlocks. When C++ keeps the object, it stays alive until C++ releases it.

An interface without markers can be implemented in any language, so it is both a base class you subclass and a type C++ objects come back as.

## 🚨 Errors

A failed call raises `PolyGlueError`. Its `status` is a `PolyGlueStatus`, such as `PolyGlueStatus.MISSING_SERVICE`, and its `message` carries the details the failing side published, when there are any.

A Python implementation raises `PolyGlueError` to report a specific status. Any other exception reaches the caller as `PROVIDER_FAILED`, with the exception text as the message, also when the exception has a `status` of its own. Text that is not valid Unicode, such as a file name with unknown bytes, arrives with those characters escaped. Python exceptions never cross into C++.

🐍 **Python · Raise a PolyGlue Error With a Status**

```python
from polyglue_support.error import PolyGlueError
from polyglue_support.status import PolyGlueStatus

raise PolyGlueError(PolyGlueStatus.NOT_READY)
```

A wrong argument type raises `TypeError` before the call reaches native code. A value out of range raises `PolyGlueError` with `INVALID_ARGUMENT`, such as an integer too large for a `float64` or a text or bytes value over 64 MiB. A `float32` that would lose precision raises it with `PRECISION_LOSS`, and a list over 64 MiB raises it with `RESOURCE_EXHAUSTED`.

## 🗂️ Services

Service slots hold one implementation per interface, shared by every language in the process. `ServiceRegistry` takes the interface class:

🐍 **Python · Set and Get the Store Service**

```python
from atelier.api import Store
from polyglue_support.services import ServiceRegistry

ServiceRegistry.set(Store, PythonStore())
store = ServiceRegistry.get(Store)
store.put("tea", 2)
```

`get` returns a reference that reaches whatever the slot holds at each call. A call made while the slot is empty raises `PolyGlueError` with `MISSING_SERVICE`. `set` exists only for interfaces Python may implement, `clear` empties the slot and `contains` tells you whether it holds an implementation.

`observe` calls a function after every `set`, `clear` and notify of the slot, on a thread the runtime chooses. Signals carry no value and may be merged. An exception in the function is reported the way Python reports any failing callback.

🐍 **Python · Observe the Store Service**

```python
observation = ServiceRegistry.observe(Store, lambda: print("Store changed"))
ServiceRegistry.set(Store, PythonStore())
observation.release()
```

The collector closes the observation when nothing refers to it. `release()` closes it at once, which is useful when the function must stop before the object is collected. `examples/python/check.py` checks it.

`notify` tells every observer, in every language, that the data of the service changed. The slot keeps its implementation.

🐍 **Python · Notify the Observers of the Store**

```python
ServiceRegistry.notify(Store)
```

`close` detaches Python from the app binary. It clears the services Python set, ends its observations and waits until native code has released every Python object. The number is the longest wait in milliseconds. Every reference Python still holds then fails with `CLOSED_ATTACHMENT`, and the next use attaches Python again. Most programs never call it, because the process ends. [Detach a Language](../threading.md#-detach-a-language) explains when to use it.

🐍 **Python · Detach Python**

```python
ServiceRegistry.close(5_000)
```

## 🗂️ Create a Service on First Use

Name your Python class in the IDL with its module path, and PolyGlue creates it the first time any language calls the service. You never call `set` for it.

📄 **IDL · Name the Python Printer**

```idl
@python.implementation("atelier_app.PythonPrinter")
interface Printer +python {
    label(text: string): string;
}
```

🐍 **Python · Implement the Printer**

```python
from atelier.api import Printer


class PythonPrinter(Printer):
    def label(self, text: str) -> str:
        return f"[{text}]"
```

PolyGlue imports `atelier_app`, creates `PythonPrinter()` and checks that it is a `Printer`, holding the interpreter lock on the calling thread. The module must be importable from `sys.path`. An import error or an exception in the constructor fails the call with `PROVIDER_FAILED` and the exception's text, and the class is not created again.

## 🔢 Types

| IDL | Python |
| --- | --- |
| `bool` | `bool`. An `int` is rejected |
| `int8` to `int64`, `uint8` to `uint64` | `int`, checked against the range. A `bool` is rejected |
| `float32`, `float64` | `float`. A `float32` must be exactly representable |
| `string` | `str` |
| `bytes` | `bytes`. `bytearray` and `memoryview` are copied |
| `optional<T>` | `T \| None` |
| `date` | `datetime.date`. A `datetime` is rejected, because it names an instant |
| `timestamp` | `polyglue_support.timestamp.PolyGlueTimestamp`, exact microseconds since 1970 in UTC. `from_datetime` takes an aware `datetime` and rejects a naive one, and `to_datetime` returns it in UTC |
| `duration` | `polyglue_support.duration.PolyGlueDuration`, exact nanoseconds. `from_timedelta` converts a `timedelta`, and `to_timedelta` raises `ValueError` instead of rounding nanoseconds |
| `uuid` | `uuid.UUID` |
| `list<T>`, `array<T>` | `collections.abc.Sequence[T]`. A `list` or `tuple` goes in, a `tuple` comes back, and a `str` is not a list |
| `set<T>` | `collections.abc.Set[T]`. Any set goes in, a `frozenset` comes back |
| `Result<T, E>` | `Success[T] \| Failure[E]` from `polyglue_support.success` and `polyglue_support.failure`. `Result<void, E>` succeeds with `Success(None)`. It works as an argument, a result, a record field and inside optionals and lists |
| `map<K, V>` | `collections.abc.Mapping[K, V]`. Any mapping goes in, a read-only `types.MappingProxyType` comes back |
| `record` | Frozen dataclass with slots |
| `enum` | `enum.Enum` with `SCREAMING_SNAKE_CASE` members |
| `flags` | `enum.IntFlag` that rejects undeclared bits |
| `record Page<T>` | One frozen dataclass per instance, such as `PageProduct` for `Page<Product>`. A `specialize` name is the same class, such as `ProductPage = PageProduct` |
| `variant` | A base class and one frozen dataclass per case, such as `ShapeCircle(value)` for `Shape.Circle` |
| `interface` | An abstract base class when Python may implement it, otherwise a class you call. A reference works as an argument, a result, a record field, a variant case and inside optionals, lists and results |
| `callback` | A `collections.abc.Callable` type alias, such as `type Progress = Callable[[int, int], bool]`. Pass any function or lambda. A Python implementation receives a callable that works during the call, or after it too when the parameter is `@ownership("retained")` |
| `CancellationToken` | `polyglue_support.cancellation_token.CancellationToken`, made by `CancellationSource().token()`. `cancel()` on the source requests cancellation once, and `is_cancelled` reads it. A token a Python implementation receives is lent for the call, and `retain()` keeps observing after it. A call to an implementation with a token that is already cancelled fails with `CANCELLED` |
| `interface Child : Parent` | `class Child(Parent)`. A received reference is the most derived interface its provider offers, so `isinstance` casts it, and a Python object passed or stored as a `Parent` keeps its `Child` operations. `Parent` can come from an imported module. Python can implement `Child` only when it can also implement `Parent` |

Names follow PEP 8: methods, fields and parameters are snake_case, and enum members are `SCREAMING_SNAKE_CASE`. `targets.python.naming` changes them, and `@python.name` renames one declaration. A name that is a Python keyword, or a parameter named `self` in an operation or a callback, fails with `PYTHON_NAME_COLLISION`.

### 🔁 Overloads

Python has no overloads, so every overload of an operation needs its own `@python.name`. Generation fails when one is missing. When a derived interface overloads an operation it inherits, the new operation needs its own `@python.name`, and the inherited one keeps its name.

📄 **IDL · Describe a Pantry With Two Ways to Find**

```idl
interface Pantry +cpp {
    static create(): Pantry;
    @python.name("find_by_id")
    find(id: uint64): string;
    @python.name("find_by_name")
    find(name: string): string;
}
```

🐍 **Python · Find an Item by Id and by Name**

```python
pantry = Pantry.create()
by_id = pantry.find_by_id(7)
by_name = pantry.find_by_name("rice")
```

## 📌 Constants and Defaults

A `const` becomes a `typing.Final` value of the package, such as `MAX_CANVASES` and `WELCOME`, with its exact value. A list or array constant is a `tuple`, so it cannot change. A record field with a default keeps it as the dataclass default. A dataclass cannot put a field without a default after one with a default, so a record with defaults takes its fields by keyword.

🐍 **Python · Use Constants and Defaults**

```python
from atelier.api import MAX_CANVASES, Order, Studio

summary = Studio.summarize(Order(canvas="sea", count=MAX_CANVASES))
```

## 🔌 References Inside Values

A record, a variant case, an optional or a `Result` can hold interface references. A caller lends the references it passes for the call, and keeps the ones it receives until the collector frees them. A Python implementation may keep the references it receives, and it hands over the ones it returns.

🐍 **Python · Put Tools on a Shelf**

```python
from atelier.api import Shelf, Studio

shelf = Studio.stock(Shelf(label="top", tool=Studio.ruler(), spare=Studio.brush()))
print(shelf.tool.name())
```

A list of interface references, or of records that hold them, and a map whose values hold them, cross as an argument or result of a synchronous operation and inside a record, an optional or a result. A list takes any `list` or `tuple` and reads back as a tuple, a map reads back as a read-only mapping, and each reference keeps its own provider.

🐍 **Python · Rack Tools**

```python
racked = Studio.rack([Studio.ruler(), Studio.brush()])
print([tool.name() for tool in racked])
```

🐍 **Python · Sort Tools in a Toolbox**

```python
from collections.abc import Sequence

from atelier.api import Tool, Toolbox


class NameToolbox(Toolbox):
    def sort(self, tools: Sequence[Tool]) -> Sequence[Tool]:
        return tuple(sorted(tools, key=lambda tool: tool.name()))
```

📄 **IDL · Describe a Cabinet of Tools**

```idl
record Cabinet {
    tools: list<Tool>;
    spare: optional<list<Tool>>;
    picked: Result<list<Tool>, SeatError>;
}

interface Cupboard +python {
    fill(cabinet: Cabinet): Cabinet;
}
```

🐍 **Python · Fill a Cupboard**

```python
from atelier.api import Cabinet, Cupboard
from polyglue_support.success import Success


class ToolCupboard(Cupboard):
    def fill(self, cabinet: Cabinet) -> Cabinet:
        return Cabinet(tools=cabinet.tools, spare=cabinet.tools, picked=Success(tuple(reversed(cabinet.tools))))
```

## 🌊 Read Streams

An operation that returns `Stream<T>` returns a `polyglue_support.stream.PolyGlueStream[T]`, an async iterator. It asks C++ for one item at a time, so the producer never runs ahead of Python. A stream that ends with a failure raises `PolyGlueError` with its status, and its `message` is the message the producer gave.

🐍 **Python · Read Fired Pieces**

```python
kiln = Kiln.create()

async for piece in kiln.fire(3):
    print(piece)
```

Keep the object that produces the stream, `kiln` here, while you read it. To stop early, call `await stream.aclose()` or use `async with`. Stopping cancels the subscription, so the producer's next item fails and it stops, and a task that waits for an item leaves its loop. A read that ends early, such as one inside `asyncio.wait_for`, keeps its place, so the next read returns the same item. One task reads a stream at a time, and a second one gets `INVALID_STATE`. A stream subscribes once, and the collector releases a stream nobody finished.

🐍 **Python · Stop a Stream Early**

```python
async with kiln.fire(1000) as pieces:
    first = await anext(pieces)
```

## 🌊 Send Streams

A Python implementation returns any async iterable for a `Stream<T>`, usually an async generator. Set the implementation inside a running event loop. The generator runs on that loop at most one item ahead of the reader, and it waits there until the reader wants that item. When the reader cancels, the generator stops at once, also while it waits for its own work, and its `finally` blocks run. A loop that closes first ends the stream with `HOST_LOST`. A generator that raises `PolyGlueError` ends the stream with its status, and any other exception ends it with `PROVIDER_FAILED`. Either way the reader receives the text of the exception. An `async` operation that returns a stream is a coroutine that returns the async iterable. This code comes from [examples/python](../../examples/python).

🐍 **Python · Send Pieces as a Stream**

```python
import asyncio
from collections.abc import AsyncIterator

from atelier.api import Point, Potter


class PythonPotter(Potter):
    async def pieces(self, count: int) -> AsyncIterator[Point]:
        for index in range(count):
            await asyncio.sleep(0)
            yield Point(index, index * 10)
```

C++ reads the stream with a blocking loop, so call it on a worker thread with `asyncio.to_thread`. Blocking the loop's own thread would stop the generator it waits for.

🐍 **Python · Let C++ Read the Stream**

```python
ServiceRegistry.set(Potter, PythonPotter())
thrown = await asyncio.to_thread(Studio.throw_pots)
```

A callback can return a stream too. Pass an async generator function while an event loop is running. Each stream it returns runs on that loop.

📄 **IDL · Declare a Callback That Returns a Stream**

```idl
callback Spinner(count: int32): Stream<int32>;

interface Gallery +cpp {
    async spin(count: int32, spinner: Spinner): int64;
}
```

🟦 **C++ · Read the Stream a Callback Returns**

```cpp
void spin(std::int32_t count, Spinner spinner, polyglue::Completion<std::int64_t> completion) override {
    workers.emplace_back([count, spinner = std::move(spinner), completion = std::move(completion)]() mutable {
        auto pieces = spinner(count).subscribe();
        std::int64_t spun = 0;

        while (const auto piece = pieces.next()) {
            spun += *piece;
        }

        (void)completion.complete(spun);
    });
}
```

🐍 **Python · Pass an Async Generator as the Callback**

```python
import asyncio
from collections.abc import AsyncIterator


async def spinner(count: int) -> AsyncIterator[int]:
    for piece in range(1, count + 1):
        await asyncio.sleep(0)
        yield piece * 10


spun = await gallery.spin(3, spinner)
```

A stream can also carry interface references and `PolyGlueData` buffers in both directions, directly or inside a record, an optional, a list, a map, a `Result` or a variant. Each item holds its own references, so you can keep an item after the loop moves on.

🐍 **Python · Read Rulers and Frames**

```python
names = [tool.name() async for tool in kiln.rulers(2)]
frames = [frame.to_bytes() async for frame in kiln.frames(3)]
```

📄 **IDL · Stream Proofs in Both Directions**

```idl
interface Potter +python {
    proofs(): Stream<Proof>;
}

interface Kiln +cpp {
    prints(count: int32): Stream<Proof>;
}
```

🐍 **Python · Stream New Proofs to C++**

```python
from collections.abc import AsyncIterator

from atelier.api import Potter, Proof
from polyglue_support.data import PolyGlueData


class PythonPotter(Potter):
    async def proofs(self) -> AsyncIterator[Proof]:
        for index, content in enumerate((b"\x01\x02", b"\x03\x04\x05")):
            yield Proof(photo=PolyGlueData.copy(content), caption=f"proof {index}")
```

🐍 **Python · Read the Proofs C++ Streams**

```python
prints = [proof async for proof in kiln.prints(2)]
```

## 🧱 Share Buffers

`DataView`, `MutableDataView` and `DataRef` map to `polyglue_support.data.PolyGlueData`, which owns one reference to shared native bytes. A call lends the buffer, and C++ reads or writes the bytes in place without a copy. A returned `DataRef` is a new `PolyGlueData` that shares the same bytes.

🐍 **Python · Invert a Photo**

```python
darkroom = Darkroom.create()
photo = PolyGlueData.copy(bytes([1, 2, 3, 250]))
darkroom.invert(photo)
print(photo.to_bytes())
```

`PolyGlueData.copy()`, `to_bytes()` and `write()` are the only copies, and `PolyGlueData.copy_count()` counts them. `allocate(size)` makes zero-filled bytes and `slice(offset, length)` shares a range. Bytes that another owner also holds, such as a `DataRef` that C++ kept, are read-only, and `write()` fails with `INVALID_STATE`.

The collector releases the bytes when nothing uses the `PolyGlueData`. Call `release()` to free a large buffer at once, for example after you send a photo.

A Python implementation receives buffers too. A `DataView` or `MutableDataView` is a `PolyGlueData` that lives only for the call: read or write it there, because any use after the call returns fails with `STALE_HANDLE`. A `DataRef` it receives is its own reference, so it can keep it. A `DataRef` it returns goes to C++ without a copy. A `DataRef` inside a record, an optional, a list, a map value or a `Result` follows the same rules in both directions.

📄 **IDL · Retouch a Photo in Python**

```idl
interface Retoucher +python {
    measure(photo: DataView): uint32;
    brighten(photo: MutableDataView): void;
    pin(photo: DataRef): void;
    print(size: int32): DataRef;
}
```

🐍 **Python · Retouch the Photo C++ Lends**

```python
from atelier.api import Retoucher
from polyglue_support.data import PolyGlueData


class PythonRetoucher(Retoucher):
    def measure(self, photo: PolyGlueData) -> int:
        return sum(photo.to_bytes())

    def brighten(self, photo: PolyGlueData) -> None:
        photo.write(bytes(byte + 10 for byte in photo.to_bytes()))

    def pin(self, photo: PolyGlueData) -> None:
        self.pinned = photo

    def print(self, size: int) -> PolyGlueData:
        printed = PolyGlueData.allocate(size)
        printed.write(bytes(range(7, 7 + size)))
        return printed
```

A Python function passed as a callback receives buffers the same way.

🐍 **Python · Tint a Photo in a Function**

```python
def tint(photo: PolyGlueData, negative: PolyGlueData) -> PolyGlueData:
    offset = negative.to_bytes()[0]
    photo.write(bytes(byte + offset for byte in photo.to_bytes()))
    return PolyGlueData.copy(bytes([4, 2]))


tinted = Darkroom.tint(tint)
```

An async operation takes and returns a `DataRef` too, in both directions. The operation keeps its own reference until it completes, so a coroutine can read it after an `await`.

📄 **IDL · Develop a Photo Asynchronously**

```idl
interface Courier +python {
    async develop(photo: DataRef): DataRef;
}
```

🐍 **Python · Develop the Photo C++ Passes**

```python
import asyncio

from atelier.api import Courier
from polyglue_support.data import PolyGlueData


class PythonCourier(Courier):
    async def develop(self, photo: PolyGlueData) -> PolyGlueData:
        await asyncio.sleep(0)
        return PolyGlueData.copy(bytes(byte + 1 for byte in photo.to_bytes()))
```

🐍 **Python · Develop a Photo in C++**

```python
developed = await gallery.develop(PolyGlueData.copy(bytes([1, 2, 3])))
```

A `DataRef` also crosses inside the records, lists and optionals of an async operation, in both directions. The operation keeps every one of them until it ends, so an implementation may keep them too.

📄 **IDL · Mount Proofs Asynchronously**

```idl
record Proof {
    photo: DataRef;
    caption: string;
}

interface Courier +python {
    async mount(proofs: list<Proof>): optional<Proof>;
}

interface Gallery +cpp {
    async album(proof: Proof): list<Proof>;
}
```

🐍 **Python · Mount the Proofs C++ Passes**

```python
import asyncio
from collections.abc import Sequence

from atelier.api import Courier, Proof


class PythonCourier(Courier):
    async def mount(self, proofs: Sequence[Proof]) -> Proof | None:
        await asyncio.sleep(0)
        return None if not proofs else Proof(photo=proofs[-1].photo, caption=proofs[-1].caption + " mounted")
```

🐍 **Python · Build an Album in C++**

```python
album = await gallery.album(Proof(photo=PolyGlueData.copy(bytes([4, 5, 6])), caption="noon"))
```

## 📥 Import Another Module

A module can import the declarations of another module it depends on. Each module keeps its own Python package, and the importing package uses the dependency's classes, so a `framing.api.Mat` passes straight to an atelier operation. The dependency sets `targets.cpp.include_prefix`, because the glue of the importing module includes its C header.

📄 **YAML · Depend on the Framing Module**

```yaml
module:
  name: atelier
sources: [atelier.idl]
dependencies:
  framing: {path: framing/module.yaml}
```

🐍 **Python · Pass a Record of Another Module**

```python
from atelier.api import Studio
from framing.api import Mat, Tone

wider = Studio.widen(Mat(width=3, tone=Tone.IVORY))
```

## ⏳ Await Async Operations

An `async` operation of a C++ interface becomes an `async def` method. Await it in a coroutine on a running event loop. The thread that finishes the C++ work hands the result to that loop, so no thread is blocked while C++ works.

As with every Python coroutine, calling the method does not start it. The arguments are copied when the coroutine starts, which is at its `await` or when its task first runs. If you change a list after you create a task, pass a copy of it.

🐍 **Python · Await a Price**

```python
import asyncio

from atelier.api import Gallery


async def main() -> None:
    gallery = Gallery.create()
    price = await gallery.price("Dawn")
    print(price)


asyncio.run(main())
```

A failure raises `PolyGlueError` with its status and message. Cancelling the task ends the await at once with `asyncio.CancelledError` and asks C++ to cancel the work. A declared `CancellationToken` argument also cancels the call, and C++ can read it to stop its work.

A `static async` operation of a C++ interface becomes an `async def` static method, so you await it without creating an instance.

🐍 **Python · Await a Static Bake**

```python
from atelier.api import Kiln


async def main() -> None:
    print(await Kiln.bake("vase", 3))
```

A static operation can return an interface with async operations that Python only calls. `create()` returns a new C++ object, and `shared()` returns the one object the C++ code keeps. The [C++ guide](cpp.md#-static-factories) shows both factories.

📄 **IDL · Describe an HTTP Client**

```idl
interface HttpClient +cpp {
    static create(): HttpClient;
    static shared(): HttpClient;
    async fetch(url: string): HttpResponse;
}
```

🐍 **Python · Fetch a Page With the Shared Client**

```python
from shop.api import HttpClient


async def main() -> None:
    client = HttpClient.shared()
    response = await client.fetch("https://example.com")
    print(response.status)
```

## ⏳ Implement Async Operations

A Python class implements an `async` operation with an `async def` method. Set it in its service slot inside a running event loop. Its coroutines run on that loop, whichever thread starts them. A `PolyGlueError` keeps its status, and any other exception reaches the caller as `PROVIDER_FAILED`. A loop that closes before a coroutine ends fails its caller with `HOST_LOST`.

🐍 **Python · Implement a Courier**

```python
import asyncio

from atelier.api import Courier, Studio
from polyglue_support.services import ServiceRegistry


class PythonCourier(Courier):
    async def deliver(self, parcel: str) -> str:
        await asyncio.sleep(0)
        return f"{parcel} delivered"


async def main() -> None:
    ServiceRegistry.set(Courier, PythonCourier())
    print(await asyncio.to_thread(Studio.send, "box"))
```

C++ waits for the result with `.get()`, so `Studio.send` runs on a worker thread through `asyncio.to_thread`. Blocking the loop's own thread would stop the coroutine it waits for. Setting the implementation outside a running loop fails with `INVALID_STATE`.

An `@python.implementation` class can have async operations and return streams too. Its coroutines and generators run on the event loop of the thread whose call creates it, so make the first call from the loop. A first call from a thread without a running loop fails with `NOT_READY` and creates nothing, so a later call from the loop still works.

🐍 **Python · Create a Named Postman From the Loop**

```python
async def main() -> None:
    print(await ServiceRegistry.get(Postman).post("note"))
    print(await asyncio.to_thread(Studio.mail, "card"))
```

### 🔧 Interfaces in Callbacks

A callback takes and returns interface references. A Python function may keep a reference it receives after the call, like an implementation. This code comes from [examples/python](../../examples/python).

📄 **IDL · Describe Callbacks That Pass Tools**

```idl
callback Borrow(tool: Tool): string;

callback Forge(name: string): Tool;

interface Easel +cpp {
    lend(borrow: Borrow): string;
    forge(forge: Forge): string;
}
```

🐍 **Python · Borrow and Forge Tools**

```python
named = easel.lend(lambda tool: tool.name())
forged = easel.forge(lambda name: PythonPencil())
```

🐍 **Python · Name the Tool a C++ Function Returns**

```python
def craft(self, forge: Forge) -> str:
    return forge("ruler").name()
```

### ↩️ Returned Callbacks

An operation can return a callback. The caller owns it, so it may keep the function and call it later. This code comes from [examples/python](../../examples/python).

📄 **IDL · Describe a Printer That Returns a Caption**

```idl
callback Caption(title: string): string;

interface Printer +python {
    titler(prefix: string): Caption;
}
```

🐍 **Python · Return a Caption Function**

```python
def titler(self, prefix: str) -> Caption:
    return lambda title: prefix + title
```

🐍 **Python · Call the Returned Pacer Later**

```python
pace = easel.pacer(2)
goes_on = pace(1, 3)
```

### ❔ Optional Callbacks

A synchronous operation can take an optional callback. Pass `None` for no callback. A present callback has the lifetime of its parameter. This code comes from [examples/python](../../examples/python).

📄 **IDL · Describe a Printer That Takes an Optional Caption**

```idl
interface Printer +python {
    recaption(title: string, caption: optional<Caption>): string;
}
```

🐍 **Python · Caption the Title With an Optional Function**

```python
def recaption(self, title: str, caption: Caption | None) -> str:
    return title if caption is None else caption(title)
```

🐍 **Python · Pass No Function, Then One**

```python
quiet = easel.maybe(3, None)
counted = easel.maybe(3, lambda done, total: done != 2)
```

### 🪆 Callbacks That Take Callbacks

A callback can take a callback or return one. A callback it receives lasts for that call, and a callback it returns belongs to the caller.

📄 **IDL · Describe a Survey and a Brand**

```idl
callback Progress(done: int32, total: int32): bool;
callback Caption(title: string): string;
callback Survey(count: int32, progress: Progress): int32;
callback Brand(prefix: string): Caption;

interface Printer +python {
    survey(count: int32, survey: Survey): int32;
    brand(brand: Brand): string;
}
```

🐍 **Python · Hand the Survey a Progress Function**

```python
def survey(self, count: int, survey: Survey) -> int:
    return survey(count, lambda done, total: done % 2 == 1)


def brand(self, brand: Brand) -> str:
    return brand("<")("x")
```

🐍 **Python · Pass a Survey and a Brand**

```python
accepted = easel.survey(4, lambda count, progress: sum(1 for done in range(1, count + 1) if progress(done, count)))
branded = easel.brand(lambda prefix: lambda title: prefix + title)
```

### 🧺 Callbacks in Values

A record, a list, an optional value or a `Result` can hold callbacks, also in async operations. Whoever reads such a value owns its callbacks, so it may keep them and call them later. A record that holds a callback compares its callbacks by identity.

📄 **IDL · Describe a Mount That Holds Caption Callbacks**

```idl
callback Caption(title: string): string;

record Mount {
    name: string;
    caption: Caption;
    spare: optional<Caption>;
}

interface Printer +python {
    mount(prefix: string): Mount;
    hang(mount: Mount): string;
    rehang(title: string): string;
    captions(prefixes: list<string>): list<Caption>;
    attempt(prefix: string): Result<Caption, SeatError>;
}
```

🐍 **Python · Return and Keep Caption Functions Inside Values**

```python
def mount(self, prefix: str) -> Mount:
    return Mount("python", lambda title: prefix + title, lambda title: title + "?")


def hang(self, mount: Mount) -> str:
    self.hung = mount
    return mount.caption("w")


def captions(self, prefixes: Sequence[str]) -> list[Caption]:
    return [self.titler(prefix) for prefix in prefixes]


def attempt(self, prefix: str) -> Success[Caption] | Failure[SeatError]:
    return Success(self.titler(prefix)) if prefix else Failure(SeatError.CLOSED)
```

🐍 **Python · Pass a Mount and Call the Callbacks a Value Holds**

```python
easel.hang(Mount("python", lambda title: title + "!", None))
mount = easel.mount("#")
captioned = mount.caption("x")
captions = easel.captions(["a", "b"])
attempted = easel.attempt("t")
```

A variant case and a map value hold callbacks the same way, and their reader owns them.

📄 **IDL · Describe a Plaque and a Board of Captions**

```idl
variant Plaque {
    Plain: string;
    Captioned: Caption;
}

interface Printer +python {
    plaqueOf(prefix: string): Plaque;
    boards(prefixes: list<string>): map<string, Caption>;
}
```

🐍 **Python · Return Captions in a Variant and a Map**

```python
def plaque_of(self, prefix: str) -> Plaque:
    return PlaqueCaptioned(self.titler(prefix))


def boards(self, prefixes: Sequence[str]) -> dict[str, Caption]:
    return {prefix: self.titler(prefix) for prefix in prefixes}
```

🐍 **Python · Call the Captions a Variant and a Map Hold**

```python
plaque_of = easel.plaque_of("#")
captioned = plaque_of.value("x") if isinstance(plaque_of, PlaqueCaptioned) else ""
boards = easel.boards(["m", "n"])
boarded = boards["m"]("x")
```

### 🔁 Callbacks in Async Operations

An async operation takes callbacks too. The operation keeps a plain callback until the implementation finishes the operation, so the implementation may call it from another thread meanwhile, and a call after that fails with `STALE_HANDLE`. A one-shot callback works once until the operation completes. An async operation also takes optional callbacks and completes with a callback that the caller owns.

📄 **IDL · Describe a Sketch That Reports Progress Later**

```idl
callback Progress(done: int32, total: int32): bool;

interface Gallery +cpp {
    async sketch(strokes: int32, progress: Progress): int32;
}

interface Courier +python {
    async track(legs: int32, progress: Progress): int32;
}
```

🐍 **Python · Sketch While Checking the Progress**

```python
strokes = await gallery.sketch(4, lambda done, total: done < 3)
```

🐍 **Python · Report Each Leg From a Coroutine**

```python
async def track(self, legs: int, progress: Progress) -> int:
    done = 0

    while done < legs and progress(done + 1, legs):
        await asyncio.sleep(0)
        done += 1

    return done
```

📄 **IDL · Describe a Pace That Arrives Later**

```idl
interface Gallery +cpp {
    async pacing(step: int32): Progress;
}
```

🐍 **Python · Keep the Progress Callback**

```python
pacing = await gallery.pacing(2)
print(pacing(1, 3))
```

🐍 **Python · Complete With a Progress Callback**

```python
async def pacing(self, step: int) -> Progress:
    await asyncio.sleep(0)
    return lambda done, total: done + step <= total
```

### 🧬 Inherit an Interface with Async Operations

An interface that inherits an async operation is async too, and its base may be async or synchronous.

📄 **IDL · Describe a Tea Kettle That Is Also a Kettle**

```idl
interface Kettle +cpp +python {
    async boil(cups: int32): int32;
}

interface TeaKettle : Kettle +cpp +python {
    async whistle(): string;
    spouts(): int32;
}
```

🐍 **Python · Implement a Tea Kettle**

```python
from atelier.api import TeaKettle


class PythonTeaKettle(TeaKettle):
    async def boil(self, cups: int) -> int:
        return cups * 3

    async def whistle(self) -> str:
        return "lit"

    def spouts(self) -> int:
        return 2
```

🐍 **Python · Store a Tea Kettle as the Kettle**

```python
async def main() -> None:
    ServiceRegistry.set(Kettle, PythonTeaKettle())
    print(await ServiceRegistry.get(Kettle).boil(4))
```

The slot binds the object as a tea kettle, so the boiling it inherits reaches it and C++ casts it down with `TeaKettle::cast`. A C++ tea kettle returned as a kettle is a `TeaKettle` in Python. [check.py](../../examples/python/check.py) also checks a `Palette` that inherits the synchronous `Tool`.

### ⏳ Interfaces Inside Async Values

An async operation also takes and returns interfaces inside a list, a record, an optional, a map, a `Result` or a variant, in both directions. PolyGlue keeps each one alive until the operation ends, so you do not need to hold them. [check.py](../../examples/python/check.py) checks both directions.

📄 **IDL · Describe a Gallery and a Courier That Pass Tools**

```idl
record Shelf {
    label: string;
    tool: Tool;
    spare: optional<Brush>;
}

interface Gallery +cpp {
    async rack(shelves: list<Shelf>): optional<Shelf>;
}

interface Courier +python {
    async stock(shelf: Shelf): list<Tool>;
}
```

🐍 **Python · Rack Two Shelves**

```python
shelf = await gallery.rack([Shelf(label="a", tool=pencil, spare=None), Shelf(label="b", tool=ruler, spare=None)])
```

🐍 **Python · Stock a Shelf With a Coroutine**

```python
from atelier.api import Courier, Shelf, Tool


class PythonCourier(Courier):
    async def stock(self, shelf: Shelf) -> list[Tool]:
        return [shelf.tool]
```

## 🪶 Weak References

`WeakRef<T>` names an implementation without keeping it alive. It becomes `PolyGlueWeakRef[T]`, and `lock()` returns the implementation while some owner still holds it, or `None` after the last owner has gone. A weak reference crosses as a parameter, a result, a record field, an optional value, a list element, a map value and a `Result` value of a synchronous operation, in both directions. This code comes from [examples/python](../../examples/python).

📄 **IDL · Remember a Darkroom Weakly**

```idl
interface Darkroom +cpp {
    static create(): Darkroom;
    remember(room: WeakRef<Darkroom>): void;
    recall(): WeakRef<Darkroom>;
}

interface Retoucher +python {
    notice(room: WeakRef<Darkroom>): WeakRef<Darkroom>;
}
```

🟦 **C++ · Keep a Weak Darkroom**

```cpp
void remember(polyglue::WeakRef<Darkroom> room) override {
    storedRemembered = std::move(room);
}

polyglue::WeakRef<Darkroom> recall() override {
    return storedRemembered;
}
```

🐍 **Python · Hand C++ a Weak Darkroom**

```python
room = Darkroom.create()
keeper = Darkroom.create()
weak = Darkroom.weaken(room)
keeper.remember(weak)
locked = keeper.recall().lock()
```

🐍 **Python · Receive and Return a Weak Darkroom in an Implementation**

```python
def notice(self, room: PolyGlueWeakRef[Darkroom]) -> PolyGlueWeakRef[Darkroom]:
    self.noticed = room
    return room
```

Each interface has a static `weaken()`, which weakens a reference that another language implements, such as the darkroom C++ created. Weakening a Python implementation fails with `PolyGlueStatus.INVALID_ARGUMENT`, because it has no native owner to weaken. The object `lock()` returns is a strong reference, so the implementation stays alive until Python frees it or you call its `release()`. The weak reference has its own `release()`, which frees the weak ticket at once and never affects the implementation.

A record field or an optional value holds a weak reference the same way, and an absent optional is `None`.

📄 **IDL · Hold a Weak Darkroom in a Record**

```idl
record Sighting {
    name: string;
    target: WeakRef<Darkroom>;
    backup: optional<WeakRef<Darkroom>>;
}

interface Darkroom +cpp {
    resight(sighting: Sighting): Sighting;
}

interface Retoucher +python {
    pickSighted(sighting: Sighting): WeakRef<Darkroom>;
    redirect(room: WeakRef<Darkroom>, sighting: Sighting): Sighting;
}
```

🐍 **Python · Pass a Weak Darkroom Inside a Record**

```python
backup = Darkroom.weaken(keeper)
sighted = keeper.resight(Sighting("door", weak, backup))
locked = sighted.target.lock()
```

🐍 **Python · Receive and Return Records That Hold Weak References**

```python
def pick_sighted(self, sighting: Sighting) -> PolyGlueWeakRef[Darkroom]:
    return sighting.backup if sighting.backup is not None else sighting.target


def redirect(self, room: PolyGlueWeakRef[Darkroom], sighting: Sighting) -> Sighting:
    return Sighting(f"{sighting.name} redirected", room, sighting.target)
```

Lists, dicts and results hold weak references too, and each one stays weak.

📄 **IDL · Line Up Darkrooms Weakly**

```idl
interface Retoucher +python {
    line(rooms: list<WeakRef<Darkroom>>): list<WeakRef<Darkroom>>;
    first(rooms: list<WeakRef<Darkroom>>): Result<WeakRef<Darkroom>, string>;
}

interface Darkroom +cpp {
    occupant(named: map<string, WeakRef<Darkroom>>, name: string): Result<WeakRef<Darkroom>, string>;
}
```

🐍 **Python · Find the Darkroom of a Name**

```python
occupant = keeper.occupant({"attic": weak}, "attic")

if isinstance(occupant, Success):
    locked = occupant.value.lock()
```

🐍 **Python · Receive and Return Lists and Results of Weak References**

```python
def line(self, rooms: Sequence[PolyGlueWeakRef[Darkroom]]) -> list[PolyGlueWeakRef[Darkroom]]:
    return list(reversed(rooms))


def first(self, rooms: Sequence[PolyGlueWeakRef[Darkroom]]) -> Success[PolyGlueWeakRef[Darkroom]] | Failure[str]:
    return Success(rooms[0]) if rooms else Failure("nobody")
```

A record field holds lists, maps and results of weak references the same way.

📄 **IDL · Group Darkrooms Weakly in a Record**

```idl
record Crowd {
    members: list<WeakRef<Darkroom>>;
    rooms: map<string, WeakRef<Darkroom>>;
    lead: Result<WeakRef<Darkroom>, string>;
}
```

🐍 **Python · Regroup a Crowd**

```python
crowd = Crowd([weak, backup], {"attic": weak}, Success(backup))
regrouped = keeper.regroup(crowd)
first = regrouped.members[0].lock()
```

Async operations pass weak references the same way, directly and inside records, in both directions.

📄 **IDL · Await Weak Darkrooms**

```idl
interface Gallery +cpp {
    async noticeLater(room: WeakRef<Darkroom>): WeakRef<Darkroom>;
    async regroupLater(lead: WeakRef<Darkroom>, crowd: Crowd): Crowd;
}

interface Courier +python {
    async regroupLater(lead: WeakRef<Darkroom>, crowd: Crowd): Crowd;
}
```

🐍 **Python · Regroup a Crowd Later**

```python
async def regroup_later(self, lead: PolyGlueWeakRef[Darkroom], crowd: Crowd) -> Crowd:
    await asyncio.sleep(0)
    return Crowd(list(reversed(crowd.members)), crowd.rooms, Success(lead))
```

🐍 **Python · Await Weak Darkrooms**

```python
gallery = Gallery.create()
noticed = await gallery.notice_later(weak)
regrouped = await gallery.regroup_later(weak, crowd)
```

Streams pass weak references the same way, as items and inside the records they stream, in both directions.

📄 **IDL · Stream Weak Darkrooms**

```idl
interface Gallery +cpp {
    members(crowd: Crowd): Stream<WeakRef<Darkroom>>;
}

interface Courier +python {
    members(crowd: Crowd): Stream<WeakRef<Darkroom>>;
}
```

🐍 **Python · Stream the Members**

```python
async def members(self, crowd: Crowd) -> AsyncIterator[PolyGlueWeakRef[Darkroom]]:
    for member in crowd.members:
        yield member
```

🐍 **Python · Read Weak Darkrooms**

```python
members = [member async for member in gallery.members(crowd)]
```

## 🚀 Next Steps

- [IDL feature guide](../idl-feature-guide.md) lists every IDL feature.
- [Call code across languages](../cross-layer-calls.md) explains service slots in depth.
- [Configuration](../configuration.md) lists every `module.yaml` setting.
