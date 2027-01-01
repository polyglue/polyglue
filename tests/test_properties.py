import json
import math
import re
import struct
from datetime import timedelta
from pathlib import Path

import pytest
from hypothesis import example, given, settings
from hypothesis import strategies as st

from polyglue.float_literal import parse_float_token
from polyglue.integer_literal import parse_integer_token
from polyglue.literal_expression import LiteralExpression
from polyglue.literal_kind import LiteralKind
from polyglue.name_words import NAME_WORDS, NameWords
from polyglue.naming_policy import CASES, NamingPolicy
from polyglue.naming_rule import NamingRule
from polyglue.native_constants import c_string
from polyglue.native_names import camel_from_snake
from polyglue.scalar_literal import INTEGER_RANGES, parse_scalar_literal
from polyglue.semantic_error import SemanticError
from polyglue.source_span import SourceSpan

ROOT = Path(__file__).resolve().parents[1]
SPAN = SourceSpan("main.idl", 1, 1, 1, 1, 0, 0)
STRING_TOKEN = re.compile(re.search(r"^STRING: /(.*)/$", (ROOT / "src/polyglue/idl.lark").read_text(encoding="utf-8"), re.MULTILINE).group(1))
BOUNDED = settings(max_examples=300, deadline=timedelta(milliseconds=500))
WORD = st.from_regex(r"[a-z][a-z0-9]{1,6}", fullmatch=True)
NAME = st.from_regex(r"[A-Za-z][A-Za-z0-9_]{0,12}", fullmatch=True)
TEXT = st.text(st.characters(exclude_categories=("Cs",)), max_size=40)


def integer_token(value: int, zeros: int, plus: bool) -> str:
    sign = "-" if value < 0 else ("+" if plus else "")
    return f"{sign}{'0' * zeros}{abs(value)}"


@BOUNDED
@given(st.sampled_from(sorted(INTEGER_RANGES)), st.integers(-(1 << 70), 1 << 70), st.integers(0, 3), st.booleans())
def test_integer_literals_parse_exactly_inside_their_range_and_reject_outside(name, value, zeros, plus):
    minimum, maximum = INTEGER_RANGES[name]
    token = integer_token(value, zeros, plus)

    if minimum <= value <= maximum:
        assert parse_integer_token(token, minimum, maximum, SPAN) == value
        return

    with pytest.raises(SemanticError) as raised:
        parse_integer_token(token, minimum, maximum, SPAN)

    assert raised.value.code == "INTEGER_RANGE"


@BOUNDED
@given(st.booleans(), st.from_regex(r"[0-9]{1,30}", fullmatch=True), st.from_regex(r"[0-9]{0,30}", fullmatch=True), st.integers(-400, 400))
def test_decimal_float64_literals_round_like_correctly_rounded_conversion(negative, whole, fraction, exponent):
    token = f"{'-' if negative else ''}{whole}{'.' + fraction if fraction else ''}e{exponent}"
    expected = float(token)

    if math.isinf(expected):
        with pytest.raises(SemanticError) as raised:
            parse_float_token(token, 64, SPAN)

        assert raised.value.code == "FLOAT_RANGE"
        return

    assert parse_float_token(token, 64, SPAN) == struct.unpack("<Q", struct.pack("<d", expected))[0]


@BOUNDED
@given(st.floats(width=32, allow_nan=False, allow_infinity=False))
def test_float32_values_round_trip_through_their_shortest_decimal(value):
    token = repr(value)

    assert parse_float_token(token, 32, SPAN) == struct.unpack("<I", struct.pack("<f", value))[0]


def escape(text: str, unicode_mask: list[bool]) -> str:
    named = {'"': '\\"', "\\": "\\\\", "\n": "\\n", "\r": "\\r", "\t": "\\t"}
    pieces = []

    for character, as_unicode in zip(text, unicode_mask, strict=False):
        if character in named:
            pieces.append(named[character])
        elif ord(character) < 0x20 or (as_unicode and ord(character) <= 0xFFFF):
            pieces.append(f"\\u{ord(character):04x}")
        elif ord(character) > 0xFFFF and as_unicode:
            high, low = divmod(ord(character) - 0x10000, 0x400)
            pieces.append(f"\\u{0xD800 + high:04x}\\u{0xDC00 + low:04x}")
        else:
            pieces.append(character)

    return '"' + "".join(pieces) + '"'


C_ESCAPES = {"n": 0x0A, "t": 0x09, '"': 0x22, "\\": 0x5C, "?": 0x3F}


def unescape_c(literal: str) -> bytes:
    body = literal[1:-1]
    payload = bytearray()
    index = 0

    while index < len(body):
        if body[index] == "\\" and body[index + 1] in C_ESCAPES:
            payload.append(C_ESCAPES[body[index + 1]])
            index += 2
            continue

        if body[index] == "\\":
            payload.append(int(body[index + 1 : index + 4], 8))
            index += 4
            continue

        payload.append(ord(body[index]))
        index += 1

    return bytes(payload)


@BOUNDED
@given(TEXT, st.lists(st.booleans(), min_size=40, max_size=40))
@example('a???="\n1', [False] * 40)
def test_string_escapes_decode_to_the_utf8_text_and_reencode_for_c(text, unicode_mask):
    token = escape(text, unicode_mask)

    assert STRING_TOKEN.fullmatch(token)
    payload = parse_scalar_literal("string", LiteralExpression(LiteralKind.STRING, token, (), (), SPAN))
    assert payload == text.encode("utf-8")
    assert json.loads(token) == text

    literal = c_string(payload)

    assert all(0x20 <= ord(character) < 0x7F for character in literal) and "??" not in literal
    assert unescape_c(literal) == payload


@BOUNDED
@given(NAME, st.sampled_from(CASES), st.sampled_from(CASES), st.from_regex(r"[A-Za-z]{0,3}", fullmatch=True), st.from_regex(r"[A-Za-z]{0,3}", fullmatch=True))
def test_the_casing_resolver_is_idempotent_and_keeps_affixes(source, source_case, case, prefix, suffix):
    name = NamingPolicy({"types": NamingRule(source_case, "", "")}).apply("types", source)
    policy = NamingPolicy({"types": NamingRule(case, "", "")})
    styled = policy.apply("types", name)
    affixed = NamingPolicy({"types": NamingRule(case, prefix, suffix)}).apply("types", name)

    assert policy.apply("types", styled) == styled
    assert NAME_WORDS.split(NAME_WORDS.resolve(styled, "snake_case")) == NAME_WORDS.split(styled)
    assert affixed == f"{prefix}{styled}{suffix}"


@BOUNDED
@given(NAME, st.lists(st.from_regex(r"[A-Za-z][A-Za-z0-9]{1,5}", fullmatch=True), max_size=4), st.sampled_from(CASES))
def test_resolving_with_any_acronyms_keeps_every_letter_and_digit(source, acronyms, case):
    resolved = NameWords(tuple(acronyms)).resolve(source, case)

    assert resolved.lower().replace("_", "") == source.lower().replace("_", "")


@BOUNDED
@given(st.lists(WORD, min_size=1, max_size=5), st.sampled_from(CASES))
def test_every_case_spells_the_same_words(words, case):
    name = "_".join(words)
    styled = NamingPolicy({"methods": NamingRule(case, "", "")}).apply("methods", name)
    separated = {"PascalCase": "", "camelCase": "", "snake_case": "_", "SCREAMING_SNAKE_CASE": "_"}[case]

    assert styled.lower().replace("_", "") == name.replace("_", "")
    assert ("_" in styled) == (bool(separated) and len(NAME_WORDS.split(name)) > 1)
    assert NAME_WORDS.split(NamingPolicy({"methods": NamingRule("snake_case", "", "")}).apply("methods", styled)) == NAME_WORDS.split(styled)
    assert camel_from_snake(name) == NamingPolicy({"methods": NamingRule("camelCase", "", "")}).apply("methods", name)
