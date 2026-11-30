from lark import Token, Tree

from polyglue.callable_signature import CallableSignature
from polyglue.constant_body import ConstantBody
from polyglue.declaration import Declaration
from polyglue.declaration_kind import DeclarationKind
from polyglue.enum_body import EnumBody
from polyglue.enum_member import EnumMember
from polyglue.expression_parser import parse_literal, parse_type
from polyglue.field_declaration import FieldDeclaration
from polyglue.generic_parameter import GenericParameter
from polyglue.import_declaration import ImportDeclaration
from polyglue.interface_body import InterfaceBody
from polyglue.metadata_parser import parse_metadata
from polyglue.module_header import ModuleHeader
from polyglue.parameter import Parameter
from polyglue.parser import parse_idl
from polyglue.record_body import RecordBody
from polyglue.source_span import SourceSpan
from polyglue.source_unit import SourceUnit
from polyglue.specialization_body import SpecializationBody
from polyglue.type_expression import TypeExpression
from polyglue.variant_body import VariantBody
from polyglue.variant_case import VariantCase


def parse_source(source: str, source_name: str, module: tuple[str, ...], *, max_bytes: int = 16 * 1024 * 1024, max_depth: int = 256) -> SourceUnit:
    tree = parse_idl(source, max_bytes=max_bytes, max_depth=max_depth)
    imports = tuple(_parse_import(node, source_name) for node in tree.find_data("import_decl"))
    header = ModuleHeader(module, imports, SourceSpan(source_name, 1, 1, 1, 1, 0, 0))
    declarations = tuple(_parse_declaration(node, source_name) for node in tree.find_data("declaration"))

    return SourceUnit(header, declarations)


def _parse_import(node: Tree, source_name: str) -> ImportDeclaration:
    path = [str(node.children[0])]
    alias = None
    members = ()

    for suffix in node.children[1:]:
        if suffix.data == "import_segment":
            path.append(str(suffix.children[0]))
        elif suffix.data == "import_alias":
            alias = str(suffix.children[0])
        else:
            members = tuple(str(member) for member in suffix.children)

    return ImportDeclaration(tuple(path), alias, members, SourceSpan.from_tree(source_name, node))


def _name(node: Tree) -> str:
    return next(str(child) for child in node.children if isinstance(child, Token) and child.type == "IDENTIFIER")


def _children(node: Tree, kind: str) -> tuple[Tree, ...]:
    return tuple(child for child in node.children if isinstance(child, Tree) and child.data == kind)


def _parse_declaration(node: Tree, source_name: str) -> Declaration:
    body = node.children[-1]
    kind = DeclarationKind(body.data)
    public = not _children(node, "private_visibility")
    metadata = parse_metadata(node, source_name)

    if kind == DeclarationKind.SPECIALIZATION:
        name = str(body.children[-1])
        target = parse_type(body.children[0], source_name)
        value = SpecializationBody(target)
    else:
        name = _name(body)
        value = _parse_body(body, kind, source_name)

    return Declaration(name, kind, public, metadata, value)


def _parse_body(node: Tree, kind: DeclarationKind, source_name: str) -> RecordBody | EnumBody | VariantBody | InterfaceBody | CallableSignature | ConstantBody:
    if kind == DeclarationKind.RECORD:
        parameters = _children(node, "generic_parameters")
        names = tuple(GenericParameter(str(token), SourceSpan.from_token(source_name, token)) for token in parameters[0].children) if parameters else ()
        fields = tuple(_parse_field(field, source_name) for field in _children(node, "field"))
        return RecordBody(names, fields)

    if kind in (DeclarationKind.ENUM, DeclarationKind.FLAGS):
        members = tuple(EnumMember(_name(member), str(member.children[-1]), parse_metadata(member, source_name)) for member in _children(node, "enum_member"))
        return EnumBody(members)

    if kind == DeclarationKind.VARIANT:
        cases = tuple(_parse_case(case, source_name) for case in _children(node, "variant_case"))
        return VariantBody(cases)

    if kind == DeclarationKind.INTERFACE:
        bases = _children(node, "qualified_name")
        base = TypeExpression(tuple(str(part) for part in bases[0].children), False, (), SourceSpan.from_tree(source_name, bases[0])) if bases else None
        methods = tuple(_parse_callable(method, source_name) for method in _children(node, "method"))
        return InterfaceBody(base, methods)

    if kind == DeclarationKind.CALLBACK:
        return _parse_callable(node, source_name)

    return ConstantBody(parse_type(node.children[1], source_name), parse_literal(node.children[2], source_name))


def _parse_field(node: Tree, source_name: str) -> FieldDeclaration:
    type_node = _children(node, "type_expr")[0]
    type_expression = parse_type(type_node, source_name)
    default = parse_literal(node.children[-1], source_name) if node.children[-1] is not type_node else None
    return FieldDeclaration(_name(node), type_expression, default, parse_metadata(node, source_name))


def _parse_case(node: Tree, source_name: str) -> VariantCase:
    types = _children(node, "type_expr")
    payload = parse_type(types[0], source_name) if types else None
    return VariantCase(_name(node), payload, parse_metadata(node, source_name))


def _parse_callable(node: Tree, source_name: str) -> CallableSignature:
    groups = _children(node, "parameters")
    parameters = tuple(_parse_parameter(parameter, source_name) for parameter in groups[0].children) if groups else ()
    return_type = parse_type(node.children[-1], source_name)
    return CallableSignature(_name(node), parameters, return_type, bool(_children(node, "static_modifier")), bool(_children(node, "async_modifier")), parse_metadata(node, source_name))


def _parse_parameter(node: Tree, source_name: str) -> Parameter:
    return Parameter(_name(node), parse_type(node.children[-1], source_name), parse_metadata(node, source_name))
