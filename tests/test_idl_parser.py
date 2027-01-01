import pytest
from lark import UnexpectedInput

from polyglue.idl_token_error import IdlTokenError
from polyglue.parser import parse_idl
from polyglue.source_parser import parse_source


def test_module_is_an_ordinary_identifier():
    tree = parse_idl("record module { module: string; }")
    identifiers = [str(token) for token in tree.scan_values(lambda token: token.type == "IDENTIFIER")]
    assert identifiers == ["module", "module"]


@pytest.mark.parametrize("source", ["module a;", "import b.*;", "import b;", "record string {}", "record Café {}", "interface A { async static create(): A; }", "interface A : B, C {}", "interface A { m<T>(): T; }", "variant V { A = 1; }", "const N: int32 = 1 + 2;", r'const S: string = "\x41";', "record A { x: int32;"])
def test_invalid_syntax(source):
    with pytest.raises(UnexpectedInput):
        parse_idl(source)


@pytest.mark.parametrize(("source", "error"), [(r'const S: string = "\uD800";', IdlTokenError), ('const S: string = "\ud800";', UnicodeEncodeError)])
def test_invalid_unicode(source, error):
    with pytest.raises(error):
        parse_idl(source)


@pytest.mark.parametrize("options", [{"max_bytes": 0}, {"max_depth": 0}])
def test_invalid_limits(options):
    with pytest.raises(ValueError, match="positive"):
        parse_idl("", **options)


def test_utf8_byte_limit():
    source = 'const S: string = "é";'
    assert parse_idl(source, max_bytes=len(source.encode("utf-8")))
    with pytest.raises(ValueError, match="byte limit"):
        parse_idl(source, max_bytes=len(source))
    with pytest.raises(ValueError, match="byte limit"):
        parse_idl(source, max_bytes=1)


def test_nesting_limit_and_unmatched_delimiter():
    source = "record A { value: list<int32>; }"
    assert parse_idl(source, max_depth=2)
    with pytest.raises(ValueError, match="nesting limit"):
        parse_idl(source, max_depth=1)
    with pytest.raises(ValueError, match="Unmatched closing delimiter"):
        parse_idl("}")


# A member is never in the position of a type, so every built-in type is also a valid member name, and a declaration still cannot take one.
@pytest.mark.parametrize("name", ["duration", "uuid", "string", "list", "Result", "DataRef"])
def test_a_member_can_have_the_name_of_a_built_in_type(name):
    source = f"record A {{ {name}: {name}; }} enum E {{ {name} = 1 }} variant V {{ {name}: A; }} interface I {{ {name}({name}: int32): void; }} record B {{ e: E = E.{name}; }}"
    unit = parse_source(source, "names.idl", ("names",))
    record, enum, variant, interface, default = (declaration.body for declaration in unit.declarations)

    assert (record.fields[0].name, record.fields[0].type.name, record.fields[0].type.builtin) == (name, (name,), True)
    assert enum.members[0].name == variant.cases[0].name == interface.methods[0].name == interface.methods[0].parameters[0].name == name
    assert default.fields[0].default.reference == ("E", name)

    with pytest.raises(UnexpectedInput):
        parse_idl(f"record {name} {{}}")
