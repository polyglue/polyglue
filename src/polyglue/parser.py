import json
import re
from importlib.resources import files

from lark import Lark, Token, Tree

from polyglue.expression_parser import CONTEXTUAL_TYPE
from polyglue.idl_token_error import IdlTokenError

PARSER = Lark(files("polyglue").joinpath("idl.lark").read_text(encoding="utf-8"), parser="lalr", lexer="basic", propagate_positions=True)
# The nodes whose direct identifiers name a type.
TYPE_NAMES = frozenset({"record_decl", "enum_decl", "flags_decl", "variant_decl", "interface_decl", "callback_decl", "specialization", "generic_parameters", "import_alias"})
IDENTIFIER = re.compile(PARSER.get_terminal("IDENTIFIER").pattern.to_regexp())


def valid_identifier(text: str) -> bool:
    return IDENTIFIER.fullmatch(text) is not None


def parse_idl(source: str, *, max_bytes: int = 16 * 1024 * 1024, max_depth: int = 256) -> Tree:
    if max_bytes <= 0 or max_depth <= 0:
        raise ValueError("IDL limits must be positive")

    if len(source) > max_bytes or len(source.encode("utf-8")) > max_bytes:
        raise ValueError("IDL input exceeds the byte limit")

    depth = 0

    for token in PARSER.lex(source):
        if token.type == "STRING":
            try:
                json.loads(token).encode("utf-8")
            except UnicodeEncodeError as error:
                raise IdlTokenError("The string contains half of a surrogate pair. Write the character itself or both of its \\u escapes", token) from error
        elif token.value in ("<", "{", "[", "("):
            depth += 1

            if depth > max_depth:
                raise IdlTokenError("IDL nesting limit exceeded", token)
        elif token.value in (">", "}", "]", ")"):
            depth -= 1

            if depth < 0:
                raise IdlTokenError("Unmatched closing delimiter", token)

    tree = PARSER.parse(source)

    for node in tree.find_pred(lambda node: node.data in TYPE_NAMES):
        for child in node.children:
            if isinstance(child, Token) and child == CONTEXTUAL_TYPE:
                raise IdlTokenError(f"{CONTEXTUAL_TYPE} is a built-in type, so no other type can have this name", child)

    return tree
