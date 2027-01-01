import pytest
from dart_files import dart_files

from polyglue.semantic_error import SemanticError

SOURCE = """
const SMALLEST: int64 = -9223372036854775808;
const ABOVE_DOUBLE: int64 = 9007199254740993;
const WIDEST: uint64 = 18446744073709551615;

record Sample {
    count: int64 = -9223372036854775808;
    total: uint64;
    history: array<int64>;
    steps: list<int64>;
    maybe: optional<int64>;
}

interface Counter {
    add(sample: Sample, delta: int64, numbers: array<int64>): int64;
}
"""


def test_the_portable_profile_keeps_every_64_bit_integer_as_big_int(tmp_path):
    files = dart_files(tmp_path, SOURCE)

    assert "final BigInt count;" in files["src/sample.dart"] and "final List<BigInt> history;" in files["src/sample.dart"]
    assert "final BigInt smallest = BigInt.parse('-9223372036854775808');" in files["src/constants.dart"] and "final BigInt aboveDouble = BigInt.parse('9007199254740993');" in files["src/constants.dart"]


def test_the_native_profile_maps_only_signed_int64_to_int_at_both_extremes(tmp_path):
    files = dart_files(tmp_path, SOURCE, "{integer_profile: native}")
    record, constants = files["src/sample.dart"], files["src/constants.dart"]

    assert "const Sample(this.total, this.history, this.steps, {this.count = -9223372036854775807 - 1, this.maybe});" in record
    assert "final int count;\n    final BigInt total;\n    final Int64List history;\n    final List<int> steps;\n    final int? maybe;" in record
    assert "const int smallest = -9223372036854775807 - 1;" in constants and "const int aboveDouble = 9007199254740993;" in constants
    assert "final BigInt widest = BigInt.parse('18446744073709551615');" in constants
    assert "int add(Sample sample, int delta, Int64List numbers);" in files["src/counter.dart"]
    assert "[SampleCodec(), Codecs.word, Codecs.wordArray], Codecs.word)" in files["src/counter.dart"]


def test_an_unknown_profile_is_rejected(tmp_path):
    with pytest.raises(SemanticError) as raised:
        dart_files(tmp_path, SOURCE, "{integer_profile: wide}")

    assert "Invalid targets.dart.integer_profile: wide" in str(raised.value)


# An int of Dart Web cannot hold 64 bits, so a package that also runs there keeps BigInt.
def test_dart_web_refuses_the_native_integer_profile(tmp_path):
    with pytest.raises(SemanticError) as raised:
        dart_files(tmp_path, SOURCE, "{web: true, integer_profile: native}")

    assert raised.value.code == "CONFIG_VALUE" and "targets.dart.web needs targets.dart.integer_profile portable" in str(raised.value)
