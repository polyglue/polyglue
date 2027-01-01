import re
from pathlib import Path

import pytest
from swift_output import swift_files

from polyglue.compiler import Compiler
from polyglue.semantic_error import SemanticError
from polyglue.swift_profile import RESERVED_TYPES
from polyglue.swift_spelling import SUPPORT_TYPES

SUPPORT = Path(__file__).parents[1] / "support/swift"


def modules(root: Path, domain_swift: str = "{module: AppDomain}") -> Path:
    domain = root / "domain"
    repository = root / "repository"
    domain.mkdir(parents=True)
    repository.mkdir()
    (domain / "module.yaml").write_text(f"module: {{name: domain}}\nsources: [domain.idl]\ntargets:\n  swift: {domain_swift}\n", encoding="utf-8")
    (domain / "domain.idl").write_text("record User { id: uint64; name: string; } record Frame { name: string; data: DataRef; } enum Role { Admin = 1 } interface Clock +cpp +swift { now(): int64; }", encoding="utf-8")
    (repository / "module.yaml").write_text("module: {name: repository}\nsources: [repository.idl]\ndependencies:\n  domain: {path: ../domain/module.yaml}\ntargets:\n  swift: {}\n", encoding="utf-8")
    (repository / "repository.idl").write_text(
        "import domain.{User, Frame, Role, Clock}; record Account { owner: User; role: Role; } interface Users +cpp { static create(clock: Clock): Users; find(id: uint64): User; save(account: Account): Role; rename(users: list<User>): list<User>; clock(): Clock; frame(frames: list<Frame>): void; }", encoding="utf-8"
    )
    return repository / "module.yaml"


# Writes one module per entry, each with its source and the module it depends on, and returns the last one.
def chain(root: Path, sources: dict[str, tuple[str, str]]) -> Path:
    for name, (source, dependency) in sources.items():
        folder = root / name
        folder.mkdir(parents=True)
        (folder / "main.idl").write_text(source, encoding="utf-8")
        dependencies = f"dependencies:\n  {dependency}: {{path: ../{dependency}/module.yaml}}\n" if dependency else ""
        (folder / "module.yaml").write_text(f"module: {{name: {name}}}\nsources: [main.idl]\n{dependencies}targets:\n  swift: {{}}\n", encoding="utf-8")

    return folder / "module.yaml"


def test_a_swift_module_imports_the_modules_whose_types_it_names(tmp_path):
    files = swift_files(modules(tmp_path), tmp_path / "out")

    assert files["Account.swift"].startswith("import AppDomain\nimport PolyGlue\nimport RepositoryC\n\npublic struct Account: Hashable, Sendable {\n    public var owner: User\n    public var role: Role\n")
    assert "public static func create(clock: any Clock) throws -> Users {" in files["Users.swift"]
    assert "import AppDomain\nimport PolyGlue\nimport RepositoryC\n" in files["Users.swift"]
    assert "Bridge.List<UserBridge>.write(users, memory)" in files["Users.swift"]


def test_the_yaml_names_the_swift_module(tmp_path):
    files = swift_files(modules(tmp_path, "{module: Accounts}"), tmp_path / "out")

    assert files["Account.swift"].startswith("import Accounts\n")


def test_a_swift_module_name_must_be_an_identifier(tmp_path):
    with pytest.raises(SemanticError, match="targets.swift.module"):
        Compiler.from_file(modules(tmp_path, '{module: "my-domain"}')).modules()


# A file that imports Foundation names the module of a type of another module, because Foundation may have a type with its name.
def test_a_name_that_two_modules_declare_has_its_module(tmp_path):
    source = "import first.{Clock, Entry}; record Entry2 { at: timestamp; first: Entry; } record Plain { first: Entry; } "
    config = chain(tmp_path, {"first": ("record Entry { id: int32; } interface Clock { now(): int64; }", ""), "second": (source + "record Clockwork { clock: Clock; }", "first")})
    files = swift_files(config, tmp_path / "out")

    assert "public var first: First.Entry" in files["Entry2.swift"] and "public var first: Entry" in files["Plain.swift"]
    assert "public var clock: any Clock" in files["Clockwork.swift"]
    clash = chain(tmp_path / "clash", {"first": ("record Entry { id: int32; }", ""), "second": ("import first.Entry as Other; record Entry { other: Other; }", "first")})
    files = swift_files(clash, tmp_path / "clash" / "out")
    assert "public var other: First.Entry" in files["Entry.swift"] and "First.EntryBridge.read(value.other)" in files["Entry.swift"]


# A file of a type also imports the support, whose names must not be read as the ones of another module.
def test_a_type_of_another_module_keeps_its_name_beside_the_one_of_the_support(tmp_path):
    config = chain(tmp_path, {"first": ("record Bridge { id: int32; }", ""), "second": ("import first.{Bridge}; interface Users +cpp { cross(way: Bridge): void; }", "first")})
    users = swift_files(config, tmp_path / "out")["Users.swift"]

    assert "public func cross(way: First.Bridge) throws {" in users and "PolyGlue.Bridge.call" in users

    declared = {name for path in SUPPORT.rglob("*.swift") for name in re.findall(r"^(?:public|package|open) (?:final )?(?:class|enum|protocol|struct) (\w+)", path.read_text(encoding="utf-8"), re.MULTILINE)}
    assert declared == SUPPORT_TYPES | (RESERVED_TYPES & {"DerivedInterface", "NativeObject"})


def test_an_interface_of_another_module_is_seen_as_the_interfaces_that_extend_it_here(tmp_path):
    config = chain(tmp_path, {"first": ("interface Clock { now(): int64; }", ""), "second": ("import first.{Clock}; interface Stopwatch : Clock { elapsed(): int64; } interface Users +cpp { clock(): Clock; }", "first")})
    files = swift_files(config, tmp_path / "out")

    assert "enum ClockBridge: Bridge.Extended {\n    typealias Original = First.ClockBridge\n" in files["internal/Clock+Bridge.swift"]
    assert "[StopwatchBridge.self] + Original.derived" in files["internal/Clock+Bridge.swift"]
    assert "Bridge.call(ClockBridge.self)" in files["Users.swift"]


def test_an_imported_swift_module_cannot_have_the_name_of_a_type(tmp_path):
    config = chain(tmp_path, {"clock": ("record Clock { id: int32; }", ""), "second": ("import clock.{Clock}; record Use { clock: Clock; }", "clock")})

    with pytest.raises(SemanticError, match="The Swift module Clock has the name of the type clock.Clock"):
        swift_files(config, tmp_path / "out")


def test_a_type_of_another_module_is_an_error_only_when_its_module_uses_it_as_one(tmp_path):
    first = "enum Fault { One = 1 } enum Kind { Two = 1 } interface Api { run(): Result<int32, Fault>; }"
    config = chain(tmp_path, {"first": (first, ""), "second": ("import first.{Fault, Kind}; interface Use { a(): Result<int32, Fault>; b(): Result<int32, Kind>; }", "first")})
    files = swift_files(config, tmp_path / "out")

    assert "func a() throws -> Result<Int32, Fault>\n    func b() throws -> PolyGlueResult<Int32, Kind>" in files["Use.swift"]
