from pathlib import Path

import pytest

from polyglue.compiler import Compiler
from polyglue.semantic_error import SemanticError

SOURCE = """
const Smallest: int64 = -9223372036854775808;
const Largest: int64 = 9223372036854775807;
const AboveDouble: int64 = 9007199254740993;
const Widest: uint64 = 18446744073709551615;

record Sample {
    count: int64 = -9223372036854775808;
    total: uint64 = 18446744073709551615;
    above: int64 = 9007199254740993;
    history: array<int64>;
    steps: list<int64>;
    maybe: optional<int64>;
}

interface Counter {
    add(sample: Sample, delta: int64): int64;
}
"""


def generate(path: Path, profile: str | None) -> Path:
    path.mkdir()
    (path / "demo.idl").write_text(SOURCE, encoding="utf-8")
    setting = f"\n    integer_profile: {profile}" if profile is not None else ""
    (path / "module.yaml").write_text(f"module: {{name: demo}}\nsources: [demo.idl]\ntargets:\n  dart:{setting or ' {}'}\n", encoding="utf-8")
    Compiler.from_file(path / "module.yaml").generate("dart", path / "out")
    return path / "out/dart/lib/src"


def test_the_portable_profile_keeps_every_64_bit_integer_as_big_int(tmp_path):
    src = generate(tmp_path / "portable", None)
    record = (src / "polyglue_demo_value_sample.dart").read_text(encoding="utf-8")
    constants = (src / "constants.dart").read_text(encoding="utf-8")

    assert "final BigInt count;" in record
    assert "final List<BigInt> history;" in record
    assert "final BigInt smallest = BigInt.parse('-9223372036854775808');" in constants
    assert "final BigInt aboveDouble = BigInt.parse('9007199254740993');" in constants


def test_the_native_profile_maps_only_signed_int64_to_int_at_both_extremes(tmp_path):
    src = generate(tmp_path / "native", "native")
    record = (src / "polyglue_demo_value_sample.dart").read_text(encoding="utf-8")
    adapter = (src / "polyglue_demo_interface_counter_adapter.dart").read_text(encoding="utf-8")
    interface = (src / "polyglue_demo_interface_counter.dart").read_text(encoding="utf-8")
    constants = (src / "constants.dart").read_text(encoding="utf-8")

    assert "final int count;" in record
    assert "final BigInt total;" in record
    assert "final Int64List history;" in record
    assert "final List<int> steps;" in record
    assert "final int? maybe;" in record
    assert "int count = -9223372036854775807 - 1" in record
    assert "int above = 9007199254740993" in record
    assert "_polyglueArray.int64NativeArray" in record
    assert "_polyglueArray.int64NativeList" in record
    assert "BigInt.parse('18446744073709551615')" in record
    assert "const int smallest = -9223372036854775807 - 1;" in constants
    assert "const int largest = 9223372036854775807;" in constants
    assert "const int aboveDouble = 9007199254740993;" in constants
    assert "final BigInt widest = BigInt.parse('18446744073709551615');" in constants
    assert "int add(Sample sample, int delta)" in interface
    assert "toSigned(64).toInt()" not in adapter


@pytest.mark.parametrize(("profile", "message"), [("wide", "Invalid targets.dart.integer_profile: wide"), ("native\n    web: true", "targets.dart.web needs targets.dart.integer_profile portable")])
def test_an_unknown_profile_and_native_with_web_are_rejected(tmp_path, profile, message):
    with pytest.raises(SemanticError) as raised:
        generate(tmp_path / "bad", profile)

    assert message in str(raised.value)
