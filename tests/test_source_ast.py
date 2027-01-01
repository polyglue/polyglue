from dataclasses import FrozenInstanceError

import pytest

from polyglue.callable_signature import CallableSignature
from polyglue.constant_body import ConstantBody
from polyglue.enum_body import EnumBody
from polyglue.interface_body import InterfaceBody
from polyglue.literal_kind import LiteralKind
from polyglue.record_body import RecordBody
from polyglue.source_parser import parse_source
from polyglue.source_span import SourceSpan
from polyglue.specialization_body import SpecializationBody
from polyglue.variant_body import VariantBody


def test_header_uses_owner_module_and_preserves_import_spans():
    source = """import common.User;
import common.Page as UserPage;
import common as shared;
import app.domain.{User, State};
"""
    header = parse_source(source, "models.idl", ("app", "models")).header
    assert header.name == ("app", "models")
    assert header.span == SourceSpan("models.idl", 1, 1, 1, 1, 0, 0)
    assert [(item.path, item.alias, item.members) for item in header.imports] == [(("common", "User"), None, ()), (("common", "Page"), "UserPage", ()), (("common",), "shared", ()), (("app", "domain"), None, ("User", "State"))]
    for item, expected in zip(header.imports, source.splitlines(), strict=True):
        assert item.span.source_name == "models.idl"
        assert source[item.span.start_offset : item.span.end_offset] == expected
        assert item.span.column == 1


def test_long_import_path_is_flat():
    names = ("app",) + ("nested",) * 3000 + ("User",)
    source = "import " + ".".join(names) + ";"
    assert parse_source(source, "example.idl", ("example",)).header.imports[0].path == names


def test_typed_declaration_bodies_and_exact_spans():
    source = """/// Page documentation.
@deprecated("old")
private record Page<T, U> {
    /// Stored values.
    @custom.name(value: "items")
    items: list<optional<domain.User>>;
    count: uint64 = 18446744073709551615;
    next: optional<T> = null;
}
enum State { /// Ready.
    @label Ready = +1, Busy = -2 }
flags Permission { Read = 1, Write = 2, Both = 3 }
variant Response { Empty; Success: Page<domain.User, State>; }
interface Base {}
interface Service : app.Base {
    static async create(): Service;
    /// Lookup.
    @swift.main_actor
    async find(@ownership("retained") callbackValue: Changed, id: int64): optional<domain.User>;
    find(id: string): void;
}
async callback Changed(value: domain.User): void;
callback Notify(): void;
const Default: State = State.Ready;
specialize app.Page<domain.User, State> as UserPage;
"""
    unit = parse_source(source, "app.idl", ("app",))
    page, state, flags, variant, base, service, changed, notify, constant, specialization = unit.declarations
    assert isinstance(page.body, RecordBody)
    assert page.metadata.documentation == ("/// Page documentation.",)
    assert page.metadata.annotations[0].arguments[0].value.token == '"old"'
    assert not page.public
    assert [parameter.name for parameter in page.body.parameters] == ["T", "U"]
    parameter = page.body.parameters[0]
    assert source[parameter.span.start_offset : parameter.span.end_offset] == "T"
    items, count, next_field = page.body.fields
    assert items.metadata.documentation == ("/// Stored values.",)
    annotation = items.metadata.annotations[0]
    assert annotation.name == ("custom", "name")
    assert annotation.arguments[0].name == "value"
    assert annotation.arguments[0].value.token == '"items"'
    assert source[annotation.span.start_offset : annotation.span.end_offset] == '@custom.name(value: "items")'
    assert items.type.name == ("list",) and items.type.builtin
    optional = items.type.arguments[0]
    assert optional.name == ("optional",)
    user = optional.arguments[0]
    assert user.name == ("domain", "User") and not user.builtin
    assert user.arguments == ()
    assert source[items.type.span.start_offset : items.type.span.end_offset] == "list<optional<domain.User>>"
    assert items.default is None
    assert count.default.kind == LiteralKind.INTEGER
    assert count.default.token == "18446744073709551615"
    assert next_field.default.kind == LiteralKind.NULL
    assert isinstance(state.body, EnumBody) and isinstance(flags.body, EnumBody)
    assert [(member.name, member.integer_token) for member in state.body.members] == [("Ready", "+1"), ("Busy", "-2")]
    assert state.body.members[0].metadata.documentation == ("/// Ready.",)
    assert state.body.members[0].metadata.annotations[0].name == ("label",)
    assert [member.name for member in flags.body.members] == ["Read", "Write", "Both"]
    assert isinstance(variant.body, VariantBody)
    assert [case.name for case in variant.body.cases] == ["Empty", "Success"]
    assert variant.body.cases[0].payload is None
    assert variant.body.cases[1].payload.name == ("Page",)
    assert isinstance(base.body, InterfaceBody) and base.body.base is None and base.body.methods == ()
    assert service.body.base.name == ("app", "Base")
    assert source[service.body.base.span.start_offset : service.body.base.span.end_offset] == "app.Base"
    factory, find, overload = service.body.methods
    assert factory.static and factory.asynchronous and factory.parameters == ()
    assert find.name == overload.name == "find"
    assert not find.static and find.asynchronous and not overload.asynchronous
    assert find.metadata.documentation == ("/// Lookup.",)
    assert [p.name for p in find.parameters] == ["callbackValue", "id"]
    assert find.parameters[0].metadata.annotations[0].arguments[0].value.token == '"retained"'
    assert overload.return_type.name == ("void",)
    assert isinstance(changed.body, CallableSignature) and changed.body.asynchronous
    assert not notify.body.asynchronous and notify.body.parameters == ()
    assert isinstance(constant.body, ConstantBody)
    assert constant.body.value.kind == LiteralKind.REFERENCE
    assert constant.body.value.reference == ("State", "Ready")
    assert isinstance(specialization.body, SpecializationBody)
    target = specialization.body.target
    assert target.name == ("app", "Page") and len(target.arguments) == 2
    assert source[target.span.start_offset : target.span.end_offset] == "app.Page<domain.User, State>"
    with pytest.raises(FrozenInstanceError):
        items.name = "changed"


def test_literal_syntax_preserves_order_and_raw_tokens():
    source = r"""// An ordinary comment.
/* An ordinary block. */
const Mapping: map<string, list<bool>> = {"z": [true, false], "a": []};
const Real: float64 = -1.25e+3;
const Text: string = "a\n\uD83D\uDE00";
const Empty: map<string, bool> = {};
"""
    mapping, real, text, empty = parse_source(source, "values.idl", ("values",)).declarations
    value = mapping.body.value
    assert value.kind == LiteralKind.MAP
    first, second = value.children
    assert first.kind == second.kind == LiteralKind.MAP_ENTRY
    assert [entry.children[0].token for entry in value.children] == ['"z"', '"a"']
    assert [child.kind for child in first.children[1].children] == [LiteralKind.TRUE, LiteralKind.FALSE]
    assert second.children[1].kind == LiteralKind.SEQUENCE and second.children[1].children == ()
    assert real.body.value.token == "-1.25e+3"
    assert text.body.value.token == r'"a\n\uD83D\uDE00"'
    assert empty.body.value.kind == LiteralKind.MAP and empty.body.value.children == ()
    assert source[value.span.start_offset : value.span.end_offset] == '{"z": [true, false], "a": []}'


def test_deep_types_and_map_literals_are_normalized_without_recursive_conversion():
    depth = 250
    type_source = "list<" * depth + "int32" + ">" * depth
    literal_source = '{"key":' * depth + "0" + "}" * depth
    source = f"const Nested: {type_source} = {literal_source};"
    declaration = parse_source(source, "deep.idl", ("values",)).declarations[0]
    type_node = declaration.body.type
    literal_node = declaration.body.value
    for _ in range(depth):
        assert type_node.name == ("list",)
        type_node = type_node.arguments[0]
        assert literal_node.kind == LiteralKind.MAP
        literal_node = literal_node.children[0].children[1]
    assert type_node.name == ("int32",)
    assert literal_node.token == "0"
