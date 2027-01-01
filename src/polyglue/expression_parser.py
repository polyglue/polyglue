from lark import Token, Tree

from polyglue.literal_expression import LiteralExpression
from polyglue.literal_kind import LiteralKind
from polyglue.source_span import SourceSpan
from polyglue.type_expression import TypeExpression

# This built-in type is a common member name, so the grammar keeps it an ordinary identifier and only a type position reads it as the type.
CONTEXTUAL_TYPE = "time"


def parse_type(node: Tree, source_name: str) -> TypeExpression:
    resolved: dict[int, TypeExpression] = {}

    for subtree in node.iter_subtrees():
        if subtree.data not in ("type_expr", "specialization_target"):
            continue

        name = subtree.children[0]
        identity = (str(name),) if isinstance(name, Token) else tuple(str(part) for part in name.children)
        builtin = isinstance(name, Token) or identity == (CONTEXTUAL_TYPE,)
        arguments = subtree.children[1].children if len(subtree.children) > 1 else ()
        types = tuple(resolved[id(argument)] for argument in arguments)
        resolved[id(subtree)] = TypeExpression(identity, builtin, types, SourceSpan.from_tree(source_name, subtree))

    return resolved[id(node)]


def parse_literal(node: Tree, source_name: str) -> LiteralExpression:
    resolved: dict[int, LiteralExpression] = {}

    for subtree in node.iter_subtrees():
        if subtree.data == "qualified_name":
            continue

        kind = LiteralKind(subtree.data)
        token = None
        reference = ()
        children = ()

        if kind in (LiteralKind.STRING, LiteralKind.INTEGER, LiteralKind.FLOAT):
            token = str(subtree.children[0])
        elif kind == LiteralKind.REFERENCE:
            reference = tuple(str(part) for part in subtree.children[0].children)
        else:
            children = tuple(resolved[id(child)] for child in subtree.children)

        resolved[id(subtree)] = LiteralExpression(kind, token, reference, children, SourceSpan.from_tree(source_name, subtree))

    return resolved[id(node)]
