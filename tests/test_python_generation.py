import ast
import dataclasses
import enum
import os
import subprocess
import sys
from pathlib import Path

import pytest

from polyglue.compiler import Compiler
from polyglue.semantic_error import SemanticError

ROOT = Path(__file__).resolve().parents[1]
EXAMPLES = ROOT / "examples"
RUNTIME = ROOT / "support/python/runtime"


def project(path: Path, source: str, settings: str = "") -> Path:
    path.mkdir()
    (path / "demo.idl").write_text(source, encoding="utf-8")
    config = path / "module.yaml"
    config.write_text(f"module: {{name: demo}}\nsources: [demo.idl]\n{settings}", encoding="utf-8")
    return config


# Runs a script against a generated package in its own process, which never needs the app binary until a native call.
def run_package(bundle: Path, script: str) -> None:
    environment = os.environ | {"PYTHONPATH": str(bundle / "python")}
    completed = subprocess.run([sys.executable, "-B", "-c", script], env=environment, capture_output=True, text=True, timeout=60, check=False)
    assert completed.returncode == 0, completed.stderr


def test_python_bundle_holds_the_package_the_runtime_and_one_extension_source(tmp_path):
    Compiler.from_file(EXAMPLES / "python/module.yaml").generate("python", tmp_path / "python")
    bundle = tmp_path / "python"
    bindings = (bundle / "python/atelier/bindings.py").read_text(encoding="utf-8")
    api = (bundle / "python/atelier/api.py").read_text(encoding="utf-8")
    extension = (bundle / "atelier-python.cpp").read_text(encoding="utf-8")
    integration = (bundle / "polyglue-integration.cmake").read_text(encoding="utf-8")

    ast.parse(bindings)
    ast.parse(api)
    assert (bundle / "python/atelier/__init__.py").read_bytes() == b""
    assert (bundle / "python/polyglue_support/__init__.py").read_bytes() == b""
    assert (bundle / "python/polyglue_support/status.py").is_file()
    assert (bundle / "support/python/include/polyglue/python-provider.hpp").is_file()
    assert not (bundle / "support/python/runtime").exists()
    assert "polyglue_attach_support(${target} COMPONENTS cpp python)" in integration
    assert '"${CMAKE_CURRENT_FUNCTION_LIST_DIR}/atelier-python.cpp"' in integration

    # Records are frozen dataclasses, enums use SCREAMING_SNAKE_CASE members and flags reject unknown bits.
    assert "@polyglue_dataclasses.dataclass(frozen=True, slots=True)\nclass Profile:" in bindings
    assert "class Mood(polyglue_enum.Enum):\n    CALM = 0\n    BUSY = 1" in bindings
    assert "class Sharing(polyglue_enum.IntFlag, boundary=polyglue_enum.STRICT):" in bindings
    assert "class ShapeCircle(Shape):\n    value: float" in bindings
    assert "# A profile that carries every value kind the Python bindings support." in bindings

    # An interface Python may implement is an ABC with a proxy, and one only C++ implements is a call-only class with its static factories.
    assert "class Guest(polyglue_abc.ABC):" in bindings
    assert "class GuestProxy(Guest, polyglue_held_reference.HeldReference):" in bindings
    assert "class Studio(polyglue_held_reference.HeldReference):" in bindings
    assert '    @staticmethod\n    def create(prefix: str) -> "Studio":' in bindings
    assert "Store.polyglue_service = polyglue_native_slot.NativeSlot(" in bindings
    assert "polyglue_service_notify_atelier_store" in bindings and "polyglue_service_notify, atelier_store_service_key(), nullptr)" in extension
    assert "    async def hold(self, token: polyglue_cancellation_token.CancellationToken) -> str:" in bindings
    assert '    def fire(self, count: int) -> "polyglue_stream.PolyGlueStream[Point]":' in bindings
    assert "    def invert(self, photo: polyglue_data.PolyGlueData) -> None:" in bindings
    assert "def polyglue_write_atelier_list_tool(value: object, exchange: polyglue_exchange.Exchange, transfer: bool) -> bytes:" in bindings
    assert "// Each reference is retained for the managed side, which adopts it, and a failed list releases the references it already retained." in extension
    assert 'return polyglue::python::Creators::create("atelier.Postman", "atelier_postman.PythonPostman", "atelier.bindings", "Postman", true, details);' in extension
    assert "polyglue::detail::DataLease::write(argument1, [&](::polyglue::abi::MutableBytesView view1) noexcept {" in extension
    assert "polyglue_async_job.AsyncJob.start(loop, job, implementation.deliver(polyglue_words.Words.decode_text(values[0])), encode_deliver)" in bindings
    assert "static ::polyglue::abi::Status finishProvideAtelierCourierDeliver(" in extension
    assert "def polyglue_write_atelier_shelf(value: object, words: list[int], values: list[bytes | None], offset: int, exchange: polyglue_exchange.Exchange, transfer: bool) -> None:" in bindings
    assert "words[offset + 1 : offset + 1 + 4] = (polyglue_transfer_atelier_tool if transfer else polyglue_lend_atelier_tool)(value.tool, exchange)" in bindings
    assert "call = polyglue_async_call.AsyncCall(lambda words, values: polyglue_words.Words.decode_text(values[0]), token)" in bindings
    assert (
        "from .bindings import Agenda, Aisle, Booking, Borrow, Brand, Brush, Cabinet, Caption, Courier, Crowd, Cupboard, Darkroom, DEFAULT_MOOD, Easel, Engraver, FilmLab, FilmValue, Forge, FRAMES, Gallery, Grip, GripBlob, GripBoard, GripEmpty, GripHeld, Gripper, GripPick, GripRack, GripShelved, GripSpare, GripTiers, Guest, Inventory, Kettle, Kiln, LabeledCrate, LARGEST, MAX_CANVASES, Mood, Mount, NO_DISCOUNT, NO_SIZES, OPEN_ON_SUNDAY, Order, PagePoint, Palette, Pegboard, Plaque, PlaqueCaptioned, PlaqueMany, PlaquePlain, PlaqueSpare, Point, PointPage, Postman, Potter, Printer, Profile, Progress, Projector, Proof, Rail, Reel, Reservation, Retoucher, Rigger, Ruler, SCALE, SeatError, Shape, ShapeCircle, ShapeEmpty, ShapeLabel, Sharing, Shelf, Sighting, SIZES, Spinner, STAMP, Steward, Store, Studio, Survey, TallyDataRef, TallyHanger, TallyListPoint, TallyOptionalPoint, TallyPoint, TeaKettle, Tint, Tool, Toolbox, Voucher, WELCOME"
        in api
    )

    # Constants keep exact literals, and a record with defaults takes its fields by keyword because a dataclass cannot put a field without a default after one with a default.
    assert "# The most canvases one order may ask for.\nMAX_CANVASES: polyglue_typing.Final[int] = 12" in bindings and 'WELCOME: polyglue_typing.Final[str] = "Ol\u00e1, atelier"' in bindings
    assert 'STAMP: polyglue_typing.Final[bytes] = b"\\x50\\x47\\xff"' in bindings and "NO_DISCOUNT: polyglue_typing.Final[int | None] = None" in bindings and "OPEN_ON_SUNDAY: polyglue_typing.Final[bool] = False" in bindings and 'DEFAULT_MOOD: polyglue_typing.Final["Mood"] = Mood.BUSY' in bindings
    # Lists and arrays are sequences that read back as tuples, and lists of records, sets and maps cross as packed byte values through generated codecs.
    assert "import collections.abc as polyglue_collections\n" in bindings and "SIZES: polyglue_typing.Final[polyglue_collections.Sequence[int]] = (30, 40, 60)\n" in bindings and 'FRAMES: polyglue_typing.Final[polyglue_collections.Sequence[str]] = ("oak",)\n' in bindings
    assert '    points: "polyglue_collections.Sequence[Point]"\n' in bindings and "    tags: polyglue_collections.Set[str]\n    stock: polyglue_collections.Mapping[str, int]\n" in bindings
    assert "return polyglue_words.Words.pack_records(polyglue_words.Words.map_items(value), 2, (0,), write)" in bindings and "return polyglue_words.Words.distinct_set(polyglue_words.Words.unpack_records(data, 1, (0,), read))" in bindings
    # A generic record instance is named after its type arguments, and its specialize name is an alias of the same class.
    assert "class PagePoint:\n" in bindings and "# The `specialize` name of PagePoint.\nPointPage = PagePoint\n" in bindings

    # A derived interface subclasses its base, also one of an imported module, and a call-only class over a base Python implements answers the inherited calls itself.
    assert "class Brush(Tool):\n" in bindings and "class BrushProxy(Brush, ToolProxy):\n" in bindings and "class Ruler(Tool, polyglue_held_reference.HeldReference):\n" in bindings
    assert "class Rail(polyglue_import_framing.Hanger):\n" in bindings and "class RailProxy(Rail, polyglue_import_framing.HangerProxy):\n" in bindings
    # A callback is a callable type alias, a Python function is bound as a provider for the call, and an implementation retains only a retained callback.
    assert "type Progress = polyglue_collections.Callable[[int, int], bool]\n" in bindings and "class ProgressProxy(polyglue_held_reference.HeldReference):\n" in bindings
    assert "polyglue_receive_atelier_progress(polyglue_retained(polyglue_token(words, 0)), True)" in bindings and "polyglue_receive_atelier_caption(polyglue_token(words, 1), False)" in bindings
    assert "polyglue_service_get_atelier_progress" not in bindings

    # A caller lends its own cancellation token, and an implementation borrows the token native code lends.
    assert "from polyglue_support import cancellation_token as polyglue_cancellation_token\n" in bindings and "= polyglue_cancellation_token.CancellationToken.lend(token)" in bindings and "polyglue_cancellation_token.CancellationToken(polyglue_token(words, 1), False)" in bindings

    # A Python implementation returns any async iterable for a stream, which a pump on the loop it was set on offers to a new native stream.
    assert '    def pieces(self, count: int) -> "polyglue_collections.AsyncIterable[Point]": ...\n' in bindings and "from polyglue_support import stream_producer as polyglue_stream_producer\n" in bindings
    assert "type Spinner = polyglue_collections.Callable[[int], polyglue_collections.AsyncIterable[int]]\n" in bindings
    assert "words[0 : 0 + 4] = polyglue_stream_producer.StreamProducer.produce(loop, result, polyglue_offer_atelier_stream_point)" in bindings
    assert '{"offer_atelier_stream_point", Module::offerAtelierStreamPoint, METH_VARARGS, nullptr},' in extension
    # A reference or DataRef item is retained before its event is cleared, so Python owns its own reference.
    assert "polyglue_provider_retain(taken.value, &retained, nullptr)" in extension and "polyglue_data_retain(taken.value, &retained, nullptr)" in extension

    # A business result is the Success or Failure support value, even inside a record or a list.
    assert "from polyglue_support import success as polyglue_success\n" in bindings and "from polyglue_support import failure as polyglue_failure\n" in bindings
    assert '    outcome: "polyglue_success.Success[str] | polyglue_failure.Failure[SeatError]"\n' in bindings and "polyglue_tag, polyglue_branch = polyglue_words.Words.result_branch(value.outcome)" in bindings
    # A date and a uuid are Python's own types, and an instant and a duration use the exact support wrappers.
    assert "import datetime as polyglue_datetime\n" in bindings and "import uuid as polyglue_uuid\n" in bindings and "from polyglue_support import timestamp as polyglue_timestamp\n" in bindings and "from polyglue_support import duration as polyglue_duration\n" in bindings
    assert "    id: polyglue_uuid.UUID\n    day: polyglue_datetime.date\n    start: polyglue_timestamp.PolyGlueTimestamp\n    length: polyglue_duration.PolyGlueDuration\n    reminder: polyglue_timestamp.PolyGlueTimestamp | None\n" in bindings
    assert "words[offset + 0 : offset + 0 + 2] = polyglue_words.Words.encode_uuid(value.id)" in bindings and "day=polyglue_words.Words.decode_date(words[offset + 2])" in bindings
    assert '@polyglue_dataclasses.dataclass(frozen=True, slots=True, kw_only=True)\nclass Order:\n    canvas: str\n    count: int = 1\n    mood: "Mood" = Mood.CALM\n    note: str = "none"\n' in bindings
    assert "GuestProxy" not in api

    # The extension decodes on the interpreter lock, runs native code without it and binds Python providers through one dispatcher.
    assert 'const bool Registration::added = polyglue::python::Modules::add("atelier", &Module::definition);' in extension and "PyMODINIT_FUNC" not in extension
    assert 'return polyglue_native_binary.NativeBinary.module("atelier", POLYGLUE_CONTRACT)' in bindings
    assert 'NAME = "atelier_native"' in (bundle / "python/polyglue_support/binary.py").read_text(encoding="utf-8")
    assert 'PyMODINIT_FUNC PyInit_atelier_native() {\n    return ::polyglue::python::Modules::create("atelier_native");' in (bundle / "support/python/polyglue-binary.cpp").read_text(encoding="utf-8")
    assert 'polyglue_attach_binary(${target} atelier_native "${CMAKE_CURRENT_FUNCTION_LIST_DIR}/support/python/polyglue-binary.cpp")' in integration
    assert "polyglue::python::Unlocked::call(Module::runAtelierStudioCreate, call.arguments()" in extension
    assert "polyglue::python::Provider::bind(dispatcher, WordBridge::atelier_guest_python_table, atelier_guest_bind, &owner)" in extension
    assert '{"invoke_atelier_studio_create", Module::invokeAtelierStudioCreate, METH_VARARGS, nullptr},' in extension
    assert "service_set_atelier_studio" not in extension


def test_python_names_documentation_and_deprecation_follow_pep_8(tmp_path):
    source = '/// A user.\n@deprecated("Use Member")\nrecord UserProfile { display_name: string; }\ninterface Lookup +cpp { static open_store(): Lookup; find_user(user_id: int64): UserProfile; }\n'
    config = project(tmp_path / "demo", source, "targets:\n  python:\n    package: users\n")
    Compiler.from_file(config).generate("python", tmp_path / "out")
    bindings = (tmp_path / "out/python/users/bindings.py").read_text(encoding="utf-8")

    assert "from polyglue_support import deprecation as polyglue_deprecation\n" in bindings
    assert '# A user.\n@polyglue_deprecation.deprecated("Use Member")\n@polyglue_dataclasses.dataclass(frozen=True, slots=True)\nclass UserProfile:\n    display_name: str' in bindings
    assert 'def find_user(self, user_id: int) -> "UserProfile":' in bindings
    assert 'def open_store() -> "Lookup":' in bindings
    assert "import abc" not in bindings and "import enum" not in bindings
    assert (tmp_path / "out/python/users/bindings.py").read_text(encoding="utf-8").startswith("# Generated by PolyGlue")


def test_python_default_package_is_the_module_name(tmp_path):
    config = project(tmp_path / "demo", "interface Clock +cpp { static now(): int64; }\n")
    Compiler.from_file(config).generate("python", tmp_path / "out")
    bindings = (tmp_path / "out/python/demo/bindings.py").read_text(encoding="utf-8")
    api = (tmp_path / "out/python/demo/api.py").read_text(encoding="utf-8")

    assert "class Clock:\n" in bindings
    assert "polyglue_service" not in bindings
    assert 'from .bindings import Clock\n\n__all__ = ["Clock"]' in api


def test_python_package_cannot_take_the_name_of_the_app_binary(tmp_path):
    config = project(tmp_path / "demo", "interface Clock +cpp { static now(): int64; }\n")
    config.write_text(config.read_text(encoding="utf-8").replace("module: {name: demo}", "module: {name: demo, binary: demo}"), encoding="utf-8")

    with pytest.raises(SemanticError, match="The Python package demo has the name of the app binary") as raised:
        Compiler.from_file(config).validate("python")

    assert raised.value.code == "PYTHON_NAME_COLLISION"


@pytest.mark.parametrize(
    ("source", "code", "message"),
    [
        ("interface Animal +cpp { name(): string; } interface Dog : Animal +python { bark(): string; }", "NATIVE_UNSUPPORTED", "Python can implement Dog only when it can also implement every interface it inherits"),
        ("interface Clock +cpp { release(): void; }", "PYTHON_NAME_COLLISION", "Clock.release collides with a member of the generated Python proxy"),
        ("interface Clock +cpp { write(self: int32): void; }", "PYTHON_NAME_COLLISION", "The parameter self of Clock.write collides with the receiver of a Python method"),
        ("callback Watch(self: int32): void;", "PYTHON_NAME_COLLISION", "collides with the receiver of a Python method"),
        ("record Item { pass: int32; }", "PYTHON_NAME_COLLISION", "pass is a Python keyword"),
        ("interface Listener +python { heard(): void; } record ListenerProxy { x: int32; }", "PYTHON_NAME_COLLISION", "The generated Python name ListenerProxy collides"),
        ("variant Shape { Circle; } record ShapeCircle { x: int32; }", "PYTHON_NAME_COLLISION", "The generated Python name ShapeCircle collides"),
        ("interface Clock +cpp { weaken(): void; }", "PYTHON_NAME_COLLISION", "Clock.weaken collides with a member of the generated Python proxy"),
        ('enum Order { @python.name("mro") First = 0, }', "PYTHON_NAME_COLLISION", "Order.mro is a name no Python enum member can have"),
        ('@python.name("isinstance") record Item { x: int32; }', "PYTHON_NAME_COLLISION", "isinstance is a Python built-in the generated code uses"),
    ],
)
def test_python_rejects_what_it_does_not_implement_before_writing(tmp_path, source, code, message):
    config = project(tmp_path / "demo", source)

    with pytest.raises(SemanticError) as raised:
        Compiler.from_file(config).generate("python", tmp_path / "out")

    assert raised.value.code == code
    assert message in str(raised.value)
    assert not (tmp_path / "out").exists()


# A call keeps its words, byte values and exchange in locals, so an argument with one of these names is read before they exist.
def test_python_arguments_may_have_the_names_of_the_locals_of_a_call(tmp_path):
    config = project(tmp_path / "demo", "callback Watch(exchange: int32, words: string): void; interface Clock +cpp { static zone(self: string): string; write(words: list<string>, values: bytes, exchange: string): void; }")
    Compiler.from_file(config).generate("python", tmp_path / "out")
    bindings = (tmp_path / "out/python/demo/bindings.py").read_text(encoding="utf-8")

    compile(bindings, "bindings.py", "exec")
    assert "        polyglue_argument_words = words\n        polyglue_argument_values = values\n        polyglue_argument_exchange = exchange\n        with polyglue_exchange.Exchange(polyglue_native().release) as exchange:\n" in bindings
    assert "values[0] = polyglue_words.Words.encode_text_list(polyglue_argument_words)" in bindings
    assert "values[1] = polyglue_words.Words.encode_bytes(polyglue_argument_values)" in bindings
    assert "values[2] = polyglue_words.Words.encode_text(polyglue_argument_exchange)" in bindings


def test_python_refers_to_the_declarations_of_an_imported_module_through_its_package(tmp_path):
    shared = project(tmp_path / "shared", "record Item { x: int32; }")
    shared.write_text("module: {name: shared}\nsources: [demo.idl]\ntargets:\n  cpp:\n    include_prefix: shared\n", encoding="utf-8")
    config = project(tmp_path / "app", "import shared.Item;\ninterface Clock +cpp { static item(): Item; }", "dependencies:\n  shared: {path: ../shared/module.yaml}\n")

    Compiler.from_file(config).generate("python", tmp_path / "out")
    bindings = (tmp_path / "out/python/demo/bindings.py").read_text(encoding="utf-8")
    extension = (tmp_path / "out/demo-python.cpp").read_text(encoding="utf-8")

    assert "import shared.bindings as polyglue_import_shared" in bindings
    assert 'def item() -> "polyglue_import_shared.Item":' in bindings
    assert "return polyglue_import_shared.polyglue_read_shared_item(words, values, 0)" in bindings
    assert "shared_item" in extension


def test_python_needs_the_cpp_include_prefix_of_an_imported_module(tmp_path):
    shared = project(tmp_path / "shared", "record Item { x: int32; }")
    shared.write_text("module: {name: shared}\nsources: [demo.idl]\n", encoding="utf-8")
    config = project(tmp_path / "app", "import shared.Item;\ninterface Clock +cpp { static item(): Item; }", "dependencies:\n  shared: {path: ../shared/module.yaml}\n")

    with pytest.raises(SemanticError, match="Set targets.cpp.include_prefix in module shared"):
        Compiler.from_file(config).generate("python", tmp_path / "out")


@pytest.mark.parametrize("package", ["Not_Valid", "class", "two__parts"])
def test_python_package_must_be_an_importable_name(tmp_path, package):
    config = project(tmp_path / "demo", "interface Clock +cpp { static now(): int64; }", f"targets:\n  python:\n    package: {package}\n")

    with pytest.raises(SemanticError) as raised:
        Compiler.from_file(config).generate("python", tmp_path / "out")

    assert "targets.python.package" in str(raised.value)


def test_python_runtime_checks_values_at_the_boundary():
    sys.path.insert(0, str(RUNTIME))

    try:
        from polyglue_support.error import PolyGlueError
        from polyglue_support.status import PolyGlueStatus
        from polyglue_support.words import Words
    finally:
        sys.path.remove(str(RUNTIME))

    assert Words.encode_integer(-1, 64, True) == (1 << 64) - 1
    assert Words.decode_integer((1 << 64) - 1, 64, True) == -1
    assert Words.decode_float(Words.encode_float(1.5, 32), 32) == 1.5
    assert PolyGlueStatus.of(99) is PolyGlueStatus.INTERNAL_ERROR

    with pytest.raises(TypeError):
        Words.encode_integer(True, 8, False)

    with pytest.raises(PolyGlueError) as raised:
        Words.encode_integer(256, 8, False)

    assert raised.value.status is PolyGlueStatus.INVALID_ARGUMENT

    with pytest.raises(PolyGlueError) as raised:
        Words.encode_float(0.1, 32)

    assert raised.value.status is PolyGlueStatus.PRECISION_LOSS
    assert str(PolyGlueError(PolyGlueStatus.NOT_READY, "later")) == "PolyGlue status NOT_READY (16): later"


def test_python_runtime_marks_deprecated_classes_on_every_supported_version():
    sys.path.insert(0, str(RUNTIME))

    try:
        from polyglue_support.deprecation import deprecated
    finally:
        sys.path.remove(str(RUNTIME))

    @deprecated("Use Member")
    @dataclasses.dataclass(frozen=True, slots=True)
    class Profile:
        name: str

    @deprecated("Use Order")
    class Sort(enum.Enum):
        NAME = 1

    with pytest.warns(DeprecationWarning, match="Use Member"):
        profile = Profile("Ana")

    assert profile.name == "Ana" and Profile.__deprecated__ == "Use Member"
    assert Sort.NAME.value == 1 and Sort.__deprecated__ == "Use Order"


def test_python_names_follow_python_annotations_and_the_target_naming(tmp_path):
    source = 'interface Clock +cpp {\n    @python.name("read_now")\n    static now(): int64;\n}\n'
    config = project(tmp_path / "demo", source, "targets:\n  python:\n    naming:\n      types: {suffix: Api}\n")
    Compiler.from_file(config).generate("python", tmp_path / "out")
    bindings = (tmp_path / "out/python/demo/bindings.py").read_text(encoding="utf-8")

    assert "class ClockApi:\n" in bindings
    assert "    def read_now() -> int:" in bindings


# The generated module imports what it needs under reserved names, so a declaration or a member may take the name of a standard module, an exception or a built-in type.
def test_python_declarations_may_have_the_names_the_generated_code_uses(tmp_path):
    modules = ("abc", "collections", "dataclasses", "datetime", "enum", "types", "typing", "uuid", "TypeError", "ValueError", "Callable")
    records = "".join(f'@python.name("{name}")\nrecord Item{index} {{ x: int32; }}\n' for index, name in enumerate(modules))
    source = f"""{records}
enum Mood {{ Calm = 0, }}
const LIMITS: list<int32> = [1];
record Parcel {{
    @python.name("str")
    raw: string = "a";
    rest: string = "b";
    day: date;
    code: uuid;
    @python.name("bool")
    flag: bool = true;
    open: bool = true;
}}
interface Reader +python {{
    @python.name("int")
    whole(): int32;
    @python.name("staticmethod")
    fixed(): bool;
    @python.name("object")
    thing(count: int32): list<int32>;
}}
interface Maker +cpp {{ static create(): Maker; @python.name("str") text(): string; name(): string; }}
"""
    Compiler.from_file(project(tmp_path / "demo", source)).generate("python", tmp_path / "out")

    script = """
import datetime, typing, uuid
from demo import bindings
from demo.api import Maker, Mood, Parcel, Reader

parcel = Parcel(day=datetime.date(2026, 1, 1), code=uuid.UUID(int=1))
assert (parcel.str, parcel.rest, parcel.bool, parcel.open) == ("a", "b", True, True)
assert typing.get_type_hints(Parcel) == {"str": str, "rest": str, "day": datetime.date, "code": uuid.UUID, "bool": bool, "open": bool}
assert typing.get_type_hints(Maker.name)["return"] is str and typing.get_type_hints(Reader.staticmethod)["return"] is bool
assert bindings.polyglue_read_demo_mood(0) is Mood.CALM

for action in (lambda: bindings.polyglue_write_demo_mood(3), lambda: bindings.polyglue_write_demo_parcel(3, [], [], 0)):
    try:
        action()
    except TypeError as error:
        assert "got int" in str(error)
    else:
        raise AssertionError("A wrong type raises TypeError")
"""
    run_package(tmp_path / "out", script)


# A deprecated callback is a type alias, which no decorator can mark, a constant brings the modules its type names, and a module may export nothing.
def test_python_packages_import_with_every_kind_of_declaration(tmp_path):
    source = '@deprecated("Use Report")\ncallback Notice(code: int32): void;\nconst ORDERS: list<string> = ["a"];\n'
    Compiler.from_file(project(tmp_path / "demo", source)).generate("python", tmp_path / "out")

    assert "# Deprecated: Use Report\ntype Notice = " in (tmp_path / "out/python/demo/bindings.py").read_text(encoding="utf-8")
    run_package(tmp_path / "out", "from demo.api import ORDERS, Notice\nassert ORDERS == ('a',)")

    Compiler.from_file(project(tmp_path / "empty", "record Page<T> { items: list<T>; }")).generate("python", tmp_path / "none")
    run_package(tmp_path / "none", "import demo.api\nassert demo.api.__all__ == []")


# Another module may hold a weak reference to an interface or store a callback this module never does, so the package always offers both.
def test_python_offers_what_an_importing_module_may_need(tmp_path):
    shared = project(tmp_path / "shared", "callback Report(code: int32): int32;\ninterface Room +cpp { static create(): Room; size(): int32; }")
    shared.write_text("module: {name: shared}\nsources: [demo.idl]\ntargets:\n  cpp:\n    include_prefix: shared\n", encoding="utf-8")
    source = "import shared.{Report, Room};\nrecord Desk { report: Report; }\ninterface Hall +python { rooms(room: WeakRef<Room>): Desk; }"
    config = project(tmp_path / "app", source, "dependencies:\n  shared: {path: ../shared/module.yaml}\n")
    Compiler.from_file(shared).generate("python", tmp_path / "shared-out")
    Compiler.from_file(config).generate("python", tmp_path / "out")
    script = f"import sys\nsys.path.append({str(tmp_path / 'shared-out/python')!r})\nimport demo.bindings, shared.bindings\nfrom shared.api import Room\nassert callable(Room.weaken) and callable(shared.bindings.polyglue_transfer_shared_report)"

    assert "polyglue_import_shared.polyglue_transfer_shared_report" in (tmp_path / "out/python/demo/bindings.py").read_text(encoding="utf-8")
    run_package(tmp_path / "out", script)


# The pumps of a named implementation need the event loop of the thread that creates it, like its coroutines.
def test_python_creates_an_implementation_that_returns_streams_on_an_event_loop(tmp_path):
    source = '@python.implementation("app.PyFeed")\ninterface Feed +python { items(): Stream<int32>; }\n@python.implementation("app.PyClock")\ninterface Clock +python { now(): int32; }\n'
    Compiler.from_file(project(tmp_path / "demo", source)).generate("python", tmp_path / "out")
    extension = (tmp_path / "out/demo-python.cpp").read_text(encoding="utf-8")

    assert '"app.PyFeed", "demo.bindings", "Feed", true, details);' in extension
    assert '"app.PyClock", "demo.bindings", "Clock", false, details);' in extension


# Each construction warns once and keeps the initializers of every base of the class.
def test_python_runtime_deprecation_keeps_the_initializers_of_a_class():
    sys.path.insert(0, str(RUNTIME))

    try:
        from polyglue_support.deprecation import deprecated
    finally:
        sys.path.remove(str(RUNTIME))

    @deprecated("Use Reader")
    class Listener:
        pass

    class Named:
        def __init__(self, name: str) -> None:
            self.name = name

    class NamedListener(Listener, Named):
        pass

    with pytest.warns(DeprecationWarning, match="Use Reader") as warned:
        listener = NamedListener("Ana")

    assert listener.name == "Ana" and len(warned) == 1 and warned[0].filename == __file__

    with pytest.warns(DeprecationWarning), pytest.raises(TypeError, match="takes no arguments"):
        Listener("extra")
