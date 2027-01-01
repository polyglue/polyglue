from polyglue.semantic_error import SemanticError
from polyglue.source_span import SourceSpan


def parse_integer_token(token: str, minimum: int, maximum: int, span: SourceSpan) -> int:
    # The IDL grammar has already validated the signed decimal token. Strip leading
    # zeroes and bound its significant digits before invoking Python's int conversion.
    digits = token.lstrip("+-").lstrip("0") or "0"
    max_digits = len(str(max(abs(minimum), abs(maximum))))

    if len(digits) <= max_digits:
        value = int(digits) * (-1 if token.startswith("-") else 1)
        if minimum <= value <= maximum:
            return value

    raise SemanticError("INTEGER_RANGE", f"Integer literal is outside [{minimum}, {maximum}]", span)
