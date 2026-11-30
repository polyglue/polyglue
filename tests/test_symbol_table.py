import pytest

from polyglue.declaration_kind import DeclarationKind
from polyglue.semantic_error import SemanticError
from polyglue.source_parser import parse_source
from polyglue.symbol_table import index_symbols


def test_all_declaration_kinds_preserve_names_visibility_and_spans():
    source = """/// A page.
@deprecated("Use another page")
private record Page<T> { item: T; }
enum State { Ready = 1 }
flags Permission { Read = 1 }
variant Outcome { Empty; }
interface Store { find(): State; }
async callback Changed(value: State): void;
public const Limit: int32 = 10;
specialize common.Page<example.State> as StatePage;
"""
    unit = parse_source(source, "example.idl", ("example",))
    assert unit.header.name == ("example",)
    assert [(item.name, item.kind, item.public) for item in unit.declarations] == [
        ("Page", DeclarationKind.RECORD, False),
        ("State", DeclarationKind.ENUM, True),
        ("Permission", DeclarationKind.FLAGS, True),
        ("Outcome", DeclarationKind.VARIANT, True),
        ("Store", DeclarationKind.INTERFACE, True),
        ("Changed", DeclarationKind.CALLBACK, True),
        ("Limit", DeclarationKind.CONSTANT, True),
        ("StatePage", DeclarationKind.SPECIALIZATION, True),
    ]
    first = unit.declarations[0].span
    assert first.source_name == "example.idl"
    assert first.line == 1
    assert first.end_line == 3
    assert source[first.start_offset : first.end_offset].endswith("private record Page<T> { item: T; }")
    assert unit.declarations[-1].span.line == 10


def test_index_is_case_sensitive_and_independent_of_input_order():
    first = parse_source("record User {}", "a.idl", ("app",))
    second = parse_source("record user {}", "b.idl", ("app",))
    third = parse_source("record User {}", "c.idl", ("other",))
    symbols = index_symbols([third, second, first], max_declarations=3)
    assert list(symbols) == [("app", "User"), ("app", "user"), ("other", "User")]
    assert symbols == index_symbols([first, second, third])
    assert list(index_symbols([first, second, third])) == list(symbols)
    assert index_symbols([parse_source("", "empty.idl", ("empty",))]) == {}


def test_duplicate_symbols_report_both_locations_deterministically():
    first = parse_source("record User {}", "a.idl", ("app",))
    second = parse_source("enum User { One = 1 }", "b.idl", ("app",))
    for units in ([first, second], [second, first]):
        with pytest.raises(SemanticError, match="Duplicate declaration: app.User") as raised:
            index_symbols(units)
        assert raised.value.code == "DUPLICATE_SYMBOL"
        assert raised.value.span.source_name == "b.idl"
        assert raised.value.related == (first.declarations[0].span,)


def test_duplicate_alias_in_same_file():
    unit = parse_source("record Page {} specialize common.Page<int32> as Page;", "app.idl", ("app",))
    with pytest.raises(SemanticError, match="Duplicate declaration: app.Page") as raised:
        index_symbols([unit])
    assert raised.value.span == unit.declarations[1].span
    assert raised.value.related == (unit.declarations[0].span,)


def test_declaration_limit():
    unit = parse_source("record A {} record B {}", "app.idl", ("app",))
    with pytest.raises(ValueError, match="positive"):
        index_symbols([unit], max_declarations=0)
    with pytest.raises(SemanticError, match="limit exceeded") as raised:
        index_symbols([unit], max_declarations=1)
    assert raised.value.code == "DECLARATION_LIMIT"
    assert raised.value.span == unit.declarations[1].span
    assert raised.value.related == ()


def test_source_parser_respects_input_limits():
    with pytest.raises(ValueError, match="byte limit"):
        parse_source("record A {}", "app.idl", ("app",), max_bytes=1)
    with pytest.raises(ValueError, match="nesting limit"):
        parse_source("record A { x: list<int32>; }", "app.idl", ("app",), max_depth=1)
