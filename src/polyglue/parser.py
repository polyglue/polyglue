import json
import re
from importlib.resources import files

from lark import Lark, Tree

from polyglue.idl_token_error import IdlTokenError

PARSER = Lark(files("polyglue").joinpath("idl.lark").read_text(encoding="utf-8"), parser="lalr", lexer="basic", propagate_positions=True)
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

    return PARSER.parse(source)
