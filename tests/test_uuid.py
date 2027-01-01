from pathlib import Path

from native_headers import read_api
from objc_output import objc_text
from swift_output import swift_text

from polyglue.compiler import Compiler

EXAMPLE = Path(__file__).resolve().parents[1] / "examples/native-uuid/module.yaml"


def generate(tmp_path: Path, target: str) -> Path:
    bundle = tmp_path / target
    Compiler.from_file(EXAMPLE).generate(target, bundle)
    return bundle


def test_c_and_cpp_name_the_uuid_of_the_support(tmp_path):
    bundle = generate(tmp_path, "c")
    header = read_api(bundle, "ledger")
    cpp = read_api(bundle, "ledger", "cpp")

    assert "#include <polyglue/uuid.h>" in header and "(*echo)(void *cookie, polyglue_uuid id, polyglue_reply *reply, polyglue_error_details **details);" in header
    assert "#include <polyglue/uuid.hpp>" in cpp and "virtual polyglue::Uuid echo(polyglue::Uuid id) = 0;" in cpp and "std::set<polyglue::Uuid> tags;" in cpp


def test_kotlin_maps_a_uuid_to_the_class_of_java(tmp_path):
    kotlin = "".join(path.read_text(encoding="utf-8") for path in (generate(tmp_path, "kotlin") / "kotlin").rglob("*.kt"))
    assert "import java.util.UUID\n" in kotlin and "fun echo(id: UUID): UUID" in kotlin


def test_apple_targets_map_a_uuid_to_foundation(tmp_path):
    swift = swift_text(generate(tmp_path, "swift"))
    objc = objc_text(generate(tmp_path, "objc"))

    assert "    func echo(id: UUID) throws -> UUID\n" in swift
    assert "(nullable NSUUID *)echo:(NSUUID *)idValue error:" in objc
