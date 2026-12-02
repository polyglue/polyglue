from pathlib import Path

import pytest

from polyglue.compiler import Compiler
from polyglue.semantic_error import SemanticError


def modules(root: Path, domain_swift: str = "{module: AppDomain}") -> Path:
    domain = root / "domain"
    repository = root / "repository"
    domain.mkdir(parents=True)
    repository.mkdir()
    (domain / "module.yaml").write_text(f"module: {{name: domain}}\nsources: [domain.idl]\ntargets:\n  swift: {domain_swift}\n", encoding="utf-8")
    (domain / "domain.idl").write_text("record User { id: uint64; } enum Role { Admin = 1 } interface Clock +cpp +swift { now(): int64; }", encoding="utf-8")
    (repository / "module.yaml").write_text("module: {name: repository}\nsources: [repository.idl]\ndependencies:\n  domain: {path: ../domain/module.yaml}\ntargets:\n  swift: {}\n", encoding="utf-8")
    (repository / "repository.idl").write_text("import domain.{User, Role, Clock}; record Account { owner: User; role: Role; } interface Users +cpp { static create(clock: Clock): Users; find(id: uint64): User; save(account: Account): Role; clock(): Clock; }", encoding="utf-8")
    return repository / "module.yaml"


def test_a_swift_module_imports_its_dependency_and_names_its_types_through_it(tmp_path):
    files = Compiler.from_file(modules(tmp_path)).generate("swift", tmp_path / "out")
    source = (tmp_path / "out/repository.swift").read_text(encoding="utf-8")
    header = (tmp_path / "out/native-abi/RepositoryNativeABI.h").read_text(encoding="utf-8")

    assert "native-abi/RepositoryNativeABI.h" in files
    assert "import RepositoryNativeABI\nimport AppDomain\n" in source
    assert "public let owner: AppDomain.User" in source
    assert "public let role: AppDomain.Role" in source
    assert "public static func create(clock polyglueArg1: any AppDomain.Clock & Swift.Sendable) throws -> Users {" in source
    assert "public func clock() throws -> any AppDomain.Clock & Swift.Sendable {" in source
    assert "#include <AppDomainNativeABI.h>" in header


def test_renaming_the_dependency_swift_module_updates_the_import(tmp_path):
    source_path = modules(tmp_path, "{}")
    Compiler.from_file(source_path).generate("swift", tmp_path / "out")
    source = (tmp_path / "out/repository.swift").read_text(encoding="utf-8")

    assert "import Domain\n" in source and "public let owner: Domain.User" in source
    assert "#include <DomainNativeABI.h>" in (tmp_path / "out/native-abi/RepositoryNativeABI.h").read_text(encoding="utf-8")


def test_a_swift_module_name_must_be_an_identifier(tmp_path):
    with pytest.raises(SemanticError, match="targets.swift.module"):
        Compiler.from_file(modules(tmp_path, '{module: "App Domain"}')).generate("swift", tmp_path / "out")
