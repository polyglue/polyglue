import random
import struct

import pytest

from polyglue.float_literal import parse_float_token
from polyglue.semantic_error import SemanticError
from polyglue.source_span import SourceSpan

SPAN = SourceSpan("float.idl", 1, 1, 1, 2, 0, 1)


@pytest.mark.parametrize(
    ("width", "token", "expected"),
    [
        (32, "0", 0),
        (64, "-0.0e999999999999999999999", 1 << 63),
        (32, "1", 0x3F800000),
        (32, "-1", 0xBF800000),
        (32, "1.000000059604644775390625", 0x3F800000),
        (32, "1.00000005960464477539062500000000001", 0x3F800001),
        (32, "1.000000178813934326171875", 0x3F800002),
        (32, "0.1", 0x3DCCCCCD),
        (64, "0.1", 0x3FB999999999999A),
        (32, "1.401298464324817e-45", 1),
        (32, "7e-46", 0),
        (32, "-7e-46", 1 << 31),
        (32, "1.1754943508222875e-38", 0x00800000),
        (64, "5e-324", 1),
        (64, "-1e-325", 1 << 63),
        (64, "2.2250738585072014e-308", 0x0010000000000000),
        (64, "1.7976931348623157e308", 0x7FEFFFFFFFFFFFFF),
        (32, "340282346638528859811704183484516925440", 0x7F7FFFFF),
        (64, "1e-" + "9" * 5000, 0),
        (32, "1e+" + "0" * 5000, 0x3F800000),
        (32, "1.000000059604644775390625" + "0" * 1000 + "1", 0x3F800001),
        (32, "1.000000059604644775390624" + "9" * 1000, 0x3F800000),
        (32, "1.99999999", 0x40000000),
    ],
)
def test_exact_ieee_bits(width, token, expected):
    assert parse_float_token(token, width, SPAN) == expected


@pytest.mark.parametrize(("width", "token"), [(32, str((1 << 128) - (1 << 103))), (32, "-3.5e38"), (64, "1.8e308"), (64, str((1 << 1024) - (1 << 970))), (64, "1e" + "9" * 5000)])
def test_finite_overflow(width, token):
    with pytest.raises(SemanticError) as raised:
        parse_float_token(token, width, SPAN)
    assert raised.value.code == "FLOAT_RANGE"
    assert raised.value.span == SPAN


def test_binary64_matches_independent_host_conversion():
    generator = random.Random(341)
    for _ in range(300):
        token = f"{generator.randint(-(10**18), 10**18)}e{generator.randint(-340, 280)}"
        expected = int.from_bytes(struct.pack(">d", float(token)), "big")
        assert parse_float_token(token, 64, SPAN) == expected
