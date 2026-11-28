from lark import Token, Tree

from polyglue.annotation import Annotation
from polyglue.annotation_argument import AnnotationArgument
from polyglue.expression_parser import parse_literal
from polyglue.source_span import SourceSpan
from polyglue.syntax_metadata import SyntaxMetadata


def parse_metadata(node: Tree, source_name: str) -> SyntaxMetadata:
    documentation = tuple(str(child) for child in node.children if isinstance(child, Token) and child.type == "DOC")
    annotations = tuple(_parse_annotation(child, source_name) for child in node.children if isinstance(child, Tree) and child.data == "annotation")
    return SyntaxMetadata(documentation, annotations, SourceSpan.from_tree(source_name, node))


def _parse_annotation(node: Tree, source_name: str) -> Annotation:
    name = tuple(str(part) for part in node.children[0].children)
    arguments = node.children[1].children if len(node.children) > 1 else ()
    values = tuple(_parse_argument(argument, source_name) for argument in arguments)
    return Annotation(name, values, SourceSpan.from_tree(source_name, node))


def _parse_argument(node: Tree, source_name: str) -> AnnotationArgument:
    name = str(node.children[0]) if node.data == "named_argument" else None
    value = parse_literal(node.children[-1], source_name)
    return AnnotationArgument(name, value, SourceSpan.from_tree(source_name, node))
