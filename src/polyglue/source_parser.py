from lark import Token, Tree

from polyglue.declaration_header import DeclarationHeader
from polyglue.declaration_kind import DeclarationKind
from polyglue.module_parser import parse_module_header
from polyglue.parser import parse_idl
from polyglue.source_span import SourceSpan
from polyglue.source_unit import SourceUnit


def parse_source(source: str, source_name: str, *, max_bytes: int = 16 * 1024 * 1024, max_depth: int = 256) -> SourceUnit:
    tree = parse_idl(source, max_bytes=max_bytes, max_depth=max_depth)
    header = parse_module_header(tree, source_name)
    declarations = tuple(_parse_declaration(node, source_name) for node in tree.find_data("declaration"))

    return SourceUnit(header, declarations)


def _parse_declaration(node: Tree, source_name: str) -> DeclarationHeader:
    body = node.children[-1]
    kind = DeclarationKind(body.data)
    public = not any(isinstance(child, Tree) and child.data == "private_visibility" for child in node.children[:-1])

    if kind == DeclarationKind.SPECIALIZATION:
        name = str(body.children[-1])
    else:
        name = next(str(token) for token in body.children if isinstance(token, Token) and token.type == "IDENTIFIER")

    span = SourceSpan.from_tree(source_name, node)
    return DeclarationHeader(name, kind, public, span)
