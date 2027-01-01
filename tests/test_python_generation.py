import ast
import dataclasses
import enum
import os
import re
import subprocess
import sys
from importlib.machinery import EXTENSION_SUFFIXES
from pathlib import Path

import pytest

from polyglue.compiler import Compiler
from polyglue.semantic_error import SemanticError

ROOT = Path(__file__).resolve().parents[1]
EXAMPLES = ROOT / "examples"
RUNTIME = ROOT / "support/python/runtime"


def project(path: Path, source: str, settings: str = "targets: {python: {}}\n") -> Path:
    path.mkdir()
    (path / "demo.idl").write_text(source, encoding="utf-8")
    config = path / "module.yaml"
    config.write_text(f"module: {{name: demo}}\nsources: [demo.idl]\n{settings}", encoding="utf-8")
    return config


# Runs a script against a generated package and the support folder of its project in its own process, which never needs the app binary until a native call.
def run_package(config: Path, bundle: Path, script: str) -> None:
    support, _ = Compiler.from_file(config).copy_support()
    environment = os.environ | {"PYTHONPATH": os.pathsep.join((str(bundle / "python"), str(support / "python")))}
    completed = subprocess.run([sys.executable, "-B", "-c", script], env=environment, capture_output=True, text=True, timeout=60, check=False)
    assert completed.returncode == 0, completed.stderr


def test_the_python_package_shows_only_the_api_of_the_module(tmp_path):
    compiler = Compiler.from_file(EXAMPLES / "python/module.yaml")
    compiler.generate("python", tmp_path / "out")
    package = tmp_path / "out/python/atelier"
    texts = {path.stem: path.read_text(encoding="utf-8").split("\n", 1)[1] for path in package.glob("*.py") if path.stem != "__init__"}

    # The support appears only as the types a signature needs, and no file has a proxy, a word, a token or a binding.
    for name, text in texts.items():
        ast.parse(text)
        assert set(re.findall(r"polyglue\w*", text)) <= {"polyglue_support"}, name
        assert not re.search(r"(?i)proxy|words|token|binding|dispatch|codec|contract", re.sub(r'""".*?"""|#[^\n]*', "", text, flags=re.DOTALL)), name

    assert "\n\nclass Mood(Enum):\n    CALM = 0\n    BUSY = 1\n" in texts["mood"] and "class Sharing(IntFlag, boundary=STRICT):\n" in texts["sharing"]
    assert "class ShapeCircle(Shape):\n    value: float\n" in texts["shape"]
    assert '@dataclass(frozen=True, slots=True, kw_only=True)\nclass Order:\n    """An order whose fields after the first have defaults."""\n\n    canvas: str\n    count: int = 1\n    mood: Mood = Mood.CALM\n' in texts["order"]
    assert "class Page[T]:\n    items: Sequence[T]\n" in texts["page"] and texts["point_page"].endswith("PointPage = Page[Point]\n")
    assert "class Brush(Tool):\n" in texts["brush"] and "from framing.hanger import Hanger\n\n\nclass Rail(Hanger):\n" in texts["rail"]
    assert texts["progress"].endswith("type Progress = Callable[[int, int], bool]\n") and texts["spinner"].endswith("type Spinner = Callable[[int], AsyncIterator[int]]\n")
    assert "    async def hold(self) -> str: ...\n" in texts["gallery"] and "    def fire(self, count: int) -> AsyncIterator[Point]: ...\n" in texts["kiln"]
    assert "    id: UUID\n    day: date\n    start: datetime\n    length: timedelta\n    reminder: datetime | None\n" in texts["booking"]
    assert "MAX_CANVASES: Final[int] = 12\n" in texts["constants"] and 'STAMP: Final[bytes] = b"\\x50\\x47\\xff"\n' in texts["constants"] and "DEFAULT_MOOD: Final[Mood] = Mood.BUSY\n" in texts["constants"]


def test_the_python_support_holds_the_binary_and_its_headers():
    support, _ = Compiler.from_file(EXAMPLES / "python/module.yaml").shared_support

    assert support["python/polyglue_support/__init__.py"] == b"" and not any(name.startswith("python/runtime/") for name in support)
    assert "python/polyglue_support/status.py" in support and "python/include/polyglue/python.hpp" in support
    assert 'NAME = "atelier"' in support["python/polyglue_support/binary.py"].decode("utf-8")
    assert "PyInit_atelier()" in support["python/polyglue-binary.cpp"].decode("utf-8")


def test_python_names_and_deprecation_follow_pep_8(tmp_path):
    source = '@deprecated("Use Member")\nrecord UserProfile { display_name: string; }\ninterface Lookup +cpp { static open_store(): Lookup; find_user(user_id: int64): UserProfile; }\n'
    config = project(tmp_path / "demo", source, "targets:\n  python:\n    package: users\n")
    Compiler.from_file(config).generate("python", tmp_path / "out")
    package = tmp_path / "out/python/users"

    assert '@deprecated("Use Member")\n@dataclass(frozen=True, slots=True)\nclass UserProfile:\n    display_name: str\n' in (package / "user_profile.py").read_text(encoding="utf-8")
    assert "    def find_user(self, user_id: int) -> UserProfile: ...\n" in (package / "lookup.py").read_text(encoding="utf-8")


def test_each_type_has_a_python_module_of_its_own_and_nothing_else(tmp_path):
    config = project(tmp_path / "demo", "record Item { x: int32; }\ninterface Clock +cpp { static now(): int64; }\n")
    Compiler.from_file(config).generate("python", tmp_path / "out")
    package = tmp_path / "out/python/demo"

    assert sorted(path.relative_to(package).as_posix() for path in package.rglob("*.py")) == ["__init__.py", "clock.py", "internal/__init__.py", "internal/native.py", "item.py"]
    assert [path.name for path in package.rglob("__init__.py") if path.read_bytes()] == []
    assert "polyglue" not in (package / "item.py").read_text(encoding="utf-8").split("\n", 1)[1]
    assert (package / "clock.py").read_text(encoding="utf-8").split("\n\n", 1)[1] == "from demo.internal.native import native\n\n\nclass Clock:\n    @staticmethod\n    def now() -> int:\n        return native.clock_now()\n"


def test_a_package_never_hides_the_app_binary_of_the_same_name(tmp_path):
    config = project(tmp_path / "demo", "interface Clock +cpp { static now(): int64; }\n")
    Compiler.from_file(config).generate("python", tmp_path / "out")
    script = """
from demo.clock import Clock
from polyglue_support.error import PolyGlueError
from polyglue_support.native_binary import NativeBinary

try:
    Clock.now()
except PolyGlueError as error:
    assert error.status.name == "MISSING_BINARY" and "No extension module named 'demo'" in str(error), str(error)
else:
    raise AssertionError("The package was taken for the app binary")
"""
    run_package(config, tmp_path / "out", script)

    extension = tmp_path / "out/python" / f"demo{EXTENSION_SUFFIXES[0]}"
    extension.write_bytes(b"")
    run_package(config, tmp_path / "out", f"import demo\nfrom polyglue_support.native_binary import NativeBinary\nassert NativeBinary.find('demo').origin == {str(extension)!r}\nassert demo.__file__.endswith('__init__.py')")


@pytest.mark.parametrize(
    ("source", "code", "message"),
    [
        ("interface Animal +cpp { name(): string; } interface Dog : Animal +python { bark(): string; }", "NATIVE_UNSUPPORTED", "Python can implement Dog only when it can also implement every interface it inherits"),
        ("interface Clock +cpp { release(): void; }", "PYTHON_NAME_COLLISION", "Clock.release collides with a member of every object of another language"),
        ("interface Clock +cpp { write(self: int32): void; }", "PYTHON_NAME_COLLISION", "The parameter self of Clock.write collides with the receiver of a Python method"),
        ("callback Watch(self: int32): void;", "PYTHON_NAME_COLLISION", "collides with the receiver of a Python method"),
        ("record Item { pass: int32; }", "PYTHON_NAME_COLLISION", "pass is a Python keyword"),
        ("variant Shape { Circle; } record ShapeCircle { x: int32; }", "PYTHON_NAME_COLLISION", "The generated Python name ShapeCircle collides"),
        ('@python.name("Constants") record Values { x: int32; } const LIMIT: int32 = 1;', "PYTHON_NAME_COLLISION", "The constants of the module and Constants need the same Python module constants"),
        ('@python.name("HTTPReply") record First { x: int32; } @python.name("HttpReply") record Second { x: int32; }', "PYTHON_NAME_COLLISION", "HTTPReply and HttpReply need the same Python module http_reply"),
        ('enum Order { @python.name("mro") First = 0, }', "PYTHON_NAME_COLLISION", "Order.mro is a name no Python enum member can have"),
    ],
)
def test_python_rejects_what_it_does_not_implement_before_writing(tmp_path, source, code, message):
    config = project(tmp_path / "demo", source)

    with pytest.raises(SemanticError) as raised:
        Compiler.from_file(config).generate("python", tmp_path / "out")

    assert raised.value.code == code
    assert message in str(raised.value)
    assert not (tmp_path / "out").exists()


def test_python_imports_the_declarations_of_another_module_from_its_package(tmp_path):
    shared = project(tmp_path / "shared", "record Item { x: int32; }")
    shared.write_text("module: {name: shared}\nsources: [demo.idl]\ntargets: {python: {}}\n", encoding="utf-8")
    config = project(tmp_path / "app", "import shared.Item;\ninterface Clock +cpp { static item(): Item; }", "dependencies:\n  shared: {path: ../shared/module.yaml}\n")
    Compiler.from_file(config).generate("python", tmp_path / "out")
    Compiler.from_file(shared).generate("python", tmp_path / "shared-out")

    script = f"import sys\nsys.path.append({str(tmp_path / 'shared-out/python')!r})\nimport typing\nfrom demo.clock import Clock\nfrom shared.item import Item\nassert typing.get_type_hints(Clock.item)['return'] is Item"
    run_package(config, tmp_path / "out", script)
    assert "#include <python/internal/shared/module-types.hpp>\n" in (tmp_path / "out/python/internal/demo/Clock.cpp").read_text(encoding="utf-8")


@pytest.mark.parametrize("package", ["Not_Valid", "class", "two__parts"])
def test_python_package_must_be_an_importable_name(tmp_path, package):
    config = project(tmp_path / "demo", "interface Clock +cpp { static now(): int64; }", f"targets:\n  python:\n    package: {package}\n")

    with pytest.raises(SemanticError) as raised:
        Compiler.from_file(config).generate("python", tmp_path / "out")

    assert "targets.python.package" in str(raised.value)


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
    text = (tmp_path / "out/python/demo/clock_api.py").read_text(encoding="utf-8")

    assert "class ClockApi:\n" in text and "    def read_now() -> int:\n" in text


# Python imports a module by the name of its file, so the file settings leave it alone, and the acronyms of the module shape it like every name.
def test_python_modules_follow_the_acronyms_and_never_the_file_settings(tmp_path):
    config = project(tmp_path / "demo", "record OAuthToken { x: int32; }\nvariant Grant { viaOAuth; }\n", "naming: {files: {case: PascalCase, prefix: Gen}, acronyms: [OAuth]}\ntargets: {python: {}}\n")
    Compiler.from_file(config).generate("python", tmp_path / "out")
    package = tmp_path / "out/python/demo"

    assert sorted(path.name for path in package.glob("*.py")) == ["__init__.py", "grant.py", "oauth_token.py"]
    assert "class GrantViaOauth(Grant):" in (package / "grant.py").read_text(encoding="utf-8")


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
    config = project(tmp_path / "demo", source)
    Compiler.from_file(config).generate("python", tmp_path / "out")

    script = """
import datetime, typing, uuid
from demo.maker import Maker
from demo.parcel import Parcel
from demo.reader import Reader

parcel = Parcel(day=datetime.date(2026, 1, 1), code=uuid.UUID(int=1))
assert (parcel.str, parcel.rest, parcel.bool, parcel.open) == ("a", "b", True, True)
assert typing.get_type_hints(Parcel) == {"str": str, "rest": str, "day": datetime.date, "code": uuid.UUID, "bool": bool, "open": bool}
assert typing.get_type_hints(Maker.name)["return"] is str and typing.get_type_hints(Reader.staticmethod)["return"] is bool
"""
    run_package(config, tmp_path / "out", script)


# Declarations that take the names of built-ins, or of what a file imports, keep the meaning of every hint around them.
def test_a_declaration_with_the_name_of_a_builtin_does_not_hide_it(tmp_path):
    source = """
@python.name("str")
record Text { size: int32; }
@python.name("Sequence")
record Order { position: int32; }
record Page { before: string; text: Text; after: string; orders: list<Order>; }
"""
    config = project(tmp_path / "demo", source)
    Compiler.from_file(config).generate("python", tmp_path / "out")
    script = """
import collections.abc, typing
import demo.str, demo.sequence
from demo.page import Page

assert typing.get_type_hints(Page) == {"before": str, "text": demo.str.str, "after": str, "orders": collections.abc.Sequence[demo.sequence.Sequence]}
"""
    run_package(config, tmp_path / "out", script)


# A deprecated callback is a type alias, which no decorator can mark, and constants have a module of their own.
def test_python_packages_import_with_every_kind_of_declaration(tmp_path):
    source = '@deprecated("Use Report")\ncallback Notice(code: int32): void;\nconst ORDERS: list<string> = ["a"];\nconst RAW: array<uint8> = [1, 255];\nrecord Page<T> { items: list<T>; }\n'
    config = project(tmp_path / "demo", source)
    Compiler.from_file(config).generate("python", tmp_path / "out")

    assert "# Deprecated: Use Report\ntype Notice = Callable[[int], None]\n" in (tmp_path / "out/python/demo/notice.py").read_text(encoding="utf-8")
    run_package(config, tmp_path / "out", "from demo.constants import ORDERS, RAW\nfrom demo.notice import Notice\nfrom demo.page import Page\nassert ORDERS == ('a',) and RAW == b'\\x01\\xff' and Page[int](items=(1,)).items == (1,)\nassert Notice.__value__")


# Two types that name each other load from either side, also when one of them is the base of the other.
@pytest.mark.parametrize("first", ["animal", "dog", "pack"])
def test_types_that_need_each_other_import_in_any_order(tmp_path, first):
    source = "interface Animal +python { mate(): Dog; }\ninterface Dog : Animal +python { pack(): Pack; }\nrecord Pack { leader: Animal; dogs: list<Dog>; }\n"
    config = project(tmp_path / "demo", source)
    Compiler.from_file(config).generate("python", tmp_path / "out")
    script = f"""
import collections.abc, typing
import demo.{first}
from demo.animal import Animal
from demo.dog import Dog
from demo.pack import Pack

assert issubclass(Dog, Animal) and typing.get_type_hints(Animal.mate)["return"] is Dog
assert typing.get_type_hints(Pack) == {{"leader": Animal, "dogs": collections.abc.Sequence[Dog]}}
"""
    run_package(config, tmp_path / "out", script)


# An interface that returns streams or has async methods runs them on an event loop, which its host says so a creation without one can wait.
def test_only_an_interface_that_needs_an_event_loop_asks_for_one(tmp_path):
    source = '@python.implementation("app.PyFeed")\ninterface Feed +python { items(): Stream<int32>; }\n@python.implementation("app.PyClock")\ninterface Clock +python { now(): int32; }\n'
    Compiler.from_file(project(tmp_path / "demo", source)).generate("python", tmp_path / "out")
    feed, clock = ((tmp_path / f"out/python/internal/demo/{name}.cpp").read_text(encoding="utf-8") for name in ("Feed", "Clock"))

    assert "public polyglue::python::Host<Feed, true> {" in feed and 'serviceLanguagePython, "app.PyFeed");' in feed
    assert "public polyglue::python::Host<Clock> {" in clock and 'serviceLanguagePython, "app.PyClock");' in clock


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


def test_the_default_python_package_is_the_module_name_in_snake_case(tmp_path):
    (tmp_path / "module.yaml").write_text("module: {name: MyShop}\nsources: [shop.idl]\n", encoding="utf-8")
    (tmp_path / "shop.idl").write_text("record Item { id: int32; }", encoding="utf-8")
    Compiler.from_file(tmp_path / "module.yaml").generate("python", tmp_path / "out")

    assert (tmp_path / "out/python/my_shop/item.py").is_file()


# C stores a bool and a byte alike, but only an array of uint8 is bytes in Python.
def test_an_array_of_bools_is_a_sequence_and_not_bytes(tmp_path):
    config = project(tmp_path / "module", "const FLAGS: array<bool> = [true, false];\nrecord Mask { marks: array<bool>; data: array<uint8>; }\n")
    Compiler.from_file(config).generate("python", tmp_path / "out")
    package = tmp_path / "out/python/demo"

    assert "    marks: Sequence[bool]\n    data: bytes\n" in (package / "mask.py").read_text(encoding="utf-8")
    assert "= (True, False)" in (package / "constants.py").read_text(encoding="utf-8")
