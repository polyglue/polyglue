from pathlib import Path

import pytest
from native_headers import read_header

from polyglue.compiler import Compiler
from polyglue.semantic_error import SemanticError


def modules(root: Path, domain_swift: str = "{module: AppDomain}") -> Path:
    domain = root / "domain"
    repository = root / "repository"
    domain.mkdir(parents=True)
    repository.mkdir()
    (domain / "module.yaml").write_text(f"module: {{name: domain}}\nsources: [domain.idl]\ntargets:\n  swift: {domain_swift}\n", encoding="utf-8")
    (domain / "domain.idl").write_text("record User { id: uint64; name: string; } record Frame { name: string; data: DataRef; } enum Role { Admin = 1 } interface Clock +cpp +swift { now(): int64; }", encoding="utf-8")
    (repository / "module.yaml").write_text("module: {name: repository}\nsources: [repository.idl]\ndependencies:\n  domain: {path: ../domain/module.yaml}\ntargets:\n  swift: {}\n", encoding="utf-8")
    (repository / "repository.idl").write_text("import domain.{User, Role, Clock}; record Account { owner: User; role: Role; } interface Users +cpp { static create(clock: Clock): Users; find(id: uint64): User; save(account: Account): Role; rename(users: list<User>): list<User>; clock(): Clock; }", encoding="utf-8")
    return repository / "module.yaml"


def test_a_swift_module_imports_its_dependency_and_names_its_types_through_it(tmp_path):
    files = Compiler.from_file(modules(tmp_path)).generate("swift", tmp_path / "out")
    source = (tmp_path / "out/repository.swift").read_text(encoding="utf-8")
    header = read_header(tmp_path / "out/native-abi/RepositoryNativeABI.h")

    assert "native-abi/RepositoryNativeABI.h" in files
    assert "import RepositoryNativeABI\nimport AppDomain\n" in source
    assert "public let owner: AppDomain.User" in source
    assert "public let role: AppDomain.Role" in source
    assert "public static func create(clock: any AppDomain.Clock & Swift.Sendable) throws -> Users {" in source
    assert "public func clock() throws -> any AppDomain.Clock & Swift.Sendable {" in source
    assert "#include <AppDomainNativeABI.h>" in header


def test_a_list_of_imported_records_converts_through_the_arena_conversion_of_the_owning_module(tmp_path):
    repository = modules(tmp_path)
    Compiler.from_file(tmp_path / "domain/module.yaml").generate("swift", tmp_path / "domain-out")
    Compiler.from_file(repository).generate("swift", tmp_path / "out")
    domain = (tmp_path / "domain-out/domain.swift").read_text(encoding="utf-8")
    source = (tmp_path / "out/repository.swift").read_text(encoding="utf-8")

    assert "package func polyglueToNative(_ value: User, in arena: PolyGlueSupport.Arena) throws -> domain_user {" in domain
    assert "in arena: PolyGlueSupport.Arena) throws -> domain_user {" not in source
    assert "throws -> domain_user in try polyglueToNative(item, in: arena) }" in source
    assert "in arena: PolyGlueSupport.Arena) throws -> domain_frame {" not in domain


def test_renaming_the_dependency_swift_module_updates_the_import(tmp_path):
    source_path = modules(tmp_path, "{}")
    Compiler.from_file(source_path).generate("swift", tmp_path / "out")
    source = (tmp_path / "out/repository.swift").read_text(encoding="utf-8")

    assert "import Domain\n" in source and "public let owner: Domain.User" in source
    assert "#include <DomainNativeABI.h>" in read_header(tmp_path / "out/native-abi/RepositoryNativeABI.h")


def test_a_swift_module_name_must_be_an_identifier(tmp_path):
    with pytest.raises(SemanticError, match="targets.swift.module"):
        Compiler.from_file(modules(tmp_path, '{module: "App Domain"}')).generate("swift", tmp_path / "out")


# The module that declares an interface generates its weaken and open functions, so a WeakRef to an imported interface calls them and generates none of its own.
def test_a_swift_weak_reference_to_an_imported_interface_uses_the_declaring_module(tmp_path):
    config = modules(tmp_path)
    (config.parent / "repository.idl").write_text("import domain.Clock; interface Users +cpp { watch(clock: WeakRef<Clock>): void; watched(): WeakRef<Clock>; }", encoding="utf-8")
    Compiler.from_file(config).generate("swift", tmp_path / "out")
    source = (tmp_path / "out/repository.swift").read_text(encoding="utf-8")

    assert "return try polyglueWeak_domain_clock(taking: result)" in source
    assert "package func polyglueWeak_domain_clock" not in source


def test_a_closure_of_an_imported_callback_names_every_module_its_signature_reaches(tmp_path):
    sources = {"sizes": ("enum Size { Small = 1 }", ""), "ticks": ("import sizes.Size; callback Tick(size: Size): int32; callback Relay(first: Tick, second: Tick): int32;", "sizes"), "shop": ("import ticks.Relay; interface Shop { run(relay: Relay): int32; }", "ticks")}

    for name, (source, dependency) in sources.items():
        folder = tmp_path / name
        folder.mkdir()
        (folder / "main.idl").write_text(source, encoding="utf-8")
        dependencies = f"dependencies:\n  {dependency}: {{path: ../{dependency}/module.yaml}}\n" if dependency else ""
        (folder / "module.yaml").write_text(f"module: {{name: {name}}}\nsources: [main.idl]\n{dependencies}targets:\n  swift: {{}}\n", encoding="utf-8")

    Compiler.from_file(tmp_path / "shop/module.yaml").generate("swift", tmp_path / "out")
    swift = (tmp_path / "out/shop.swift").read_text(encoding="utf-8")

    assert "import Sizes\n" in swift and "import Ticks\n" in swift and "Sizes.Size" in swift


# The importer writes an imported type as Module.Type, which Swift reads as a member of a type with the module's name.
def test_an_imported_swift_module_cannot_have_the_name_of_a_type(tmp_path):
    with pytest.raises(SemanticError, match=r"The Swift module User has the name of the type domain\.User, so no other module can name its types\. Rename the module with targets\.swift\.module") as raised:
        Compiler.from_file(modules(tmp_path, "{module: User}")).generate("swift", tmp_path / "swift")

    assert raised.value.code == "SWIFT_NAME_COLLISION"


# A Swift error type conforms to Error in the module that declares it, because only that module can add the conformance for every importer.
def test_every_swift_enum_can_be_an_error_of_another_module(tmp_path):
    config = modules(tmp_path)
    Compiler.from_file(config).generate("swift", tmp_path / "swift")
    Compiler.from_file(tmp_path / "domain/module.yaml").generate("swift", tmp_path / "domain-swift")
    source = (tmp_path / "domain-swift/domain.swift").read_text(encoding="utf-8")

    assert "public enum Role: Swift.Int32, Swift.Sendable, PolyGlue.PolyGlueStructural, Swift.Error {" in source
