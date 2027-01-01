from hashlib import sha256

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
from polyglue.implementation_marker import ImplementationMarker
from polyglue.import_declaration import ImportDeclaration
from polyglue.interface_body import InterfaceBody
from polyglue.interface_constant import InterfaceConstant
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
    imports = tuple(parse_import(node, source_name) for node in tree.find_data("import_decl"))
    header = ModuleHeader(module, imports, SourceSpan(source_name, 1, 1, 1, 1, 0, 0))
    declarations = tuple(parse_declaration(node, source_name) for node in tree.find_data("declaration"))

    return SourceUnit(header, declarations, sha256(source.encode("utf-8")).hexdigest())


def parse_import(node: Tree, source_name: str) -> ImportDeclaration:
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


def name_of(node: Tree) -> str:
    return next(str(child) for child in node.children if isinstance(child, Token) and child.type in ("IDENTIFIER", "BUILTIN"))


def children_of(node: Tree, kind: str) -> tuple[Tree, ...]:
    return tuple(child for child in node.children if isinstance(child, Tree) and child.data == kind)


def parse_declaration(node: Tree, source_name: str) -> Declaration:
    body = node.children[-1]
    kind = DeclarationKind(body.data)
    public = not children_of(node, "private_visibility")
    metadata = parse_metadata(node, source_name)

    if kind == DeclarationKind.SPECIALIZATION:
        name = str(body.children[-1])
        target = parse_type(body.children[0], source_name)
        value = SpecializationBody(target)
    else:
        name = name_of(body)
        value = parse_body(body, kind, source_name)

    return Declaration(name, kind, public, metadata, value)


def parse_body(node: Tree, kind: DeclarationKind, source_name: str) -> RecordBody | EnumBody | VariantBody | InterfaceBody | CallableSignature | ConstantBody:
    if kind == DeclarationKind.RECORD:
        parameters = children_of(node, "generic_parameters")
        names = tuple(GenericParameter(str(token), SourceSpan.from_token(source_name, token)) for token in parameters[0].children) if parameters else ()
        fields = tuple(parse_field(field, source_name) for field in children_of(node, "field"))
        return RecordBody(names, fields)

    if kind in (DeclarationKind.ENUM, DeclarationKind.FLAGS):
        members = tuple(EnumMember(name_of(member), str(member.children[-1]), parse_metadata(member, source_name)) for member in children_of(node, "enum_member"))
        return EnumBody(members)

    if kind == DeclarationKind.VARIANT:
        cases = tuple(parse_case(case, source_name) for case in children_of(node, "variant_case"))
        return VariantBody(cases)

    if kind == DeclarationKind.INTERFACE:
        bases = children_of(node, "qualified_name")
        base = TypeExpression(tuple(str(part) for part in bases[0].children), False, (), SourceSpan.from_tree(source_name, bases[0])) if bases else None
        methods = tuple(parse_callable(method, source_name) for method in children_of(node, "method"))
        implementations = tuple(ImplementationMarker(str(marker.children[0]), SourceSpan.from_tree(source_name, marker)) for marker in children_of(node, "implementation_marker"))
        constants = tuple(InterfaceConstant(name_of(constant), parse_metadata(constant, source_name), parse_constant(constant, source_name)) for constant in children_of(node, "interface_constant"))
        return InterfaceBody(base, methods, implementations, constants)

    if kind == DeclarationKind.CALLBACK:
        return parse_callable(node, source_name)

    return parse_constant(node, source_name)


def parse_constant(node: Tree, source_name: str) -> ConstantBody:
    return ConstantBody(parse_type(node.children[-2], source_name), parse_literal(node.children[-1], source_name))


def parse_field(node: Tree, source_name: str) -> FieldDeclaration:
    type_node = children_of(node, "type_expr")[0]
    type_expression = parse_type(type_node, source_name)
    default = parse_literal(node.children[-1], source_name) if node.children[-1] is not type_node else None
    return FieldDeclaration(name_of(node), type_expression, default, parse_metadata(node, source_name))


def parse_case(node: Tree, source_name: str) -> VariantCase:
    types = children_of(node, "type_expr")
    payload = parse_type(types[0], source_name) if types else None
    return VariantCase(name_of(node), payload, parse_metadata(node, source_name))


def parse_callable(node: Tree, source_name: str) -> CallableSignature:
    groups = children_of(node, "parameters")
    parameters = tuple(parse_parameter(parameter, source_name) for parameter in groups[0].children) if groups else ()
    return_type = parse_type(node.children[-1], source_name)
    return CallableSignature(name_of(node), parameters, return_type, bool(children_of(node, "static_modifier")), bool(children_of(node, "async_modifier")), parse_metadata(node, source_name))


def parse_parameter(node: Tree, source_name: str) -> Parameter:
    return Parameter(name_of(node), parse_type(node.children[-1], source_name), parse_metadata(node, source_name))
