from enum import StrEnum


class LiteralKind(StrEnum):
    STRING = "string_literal"
    FLOAT = "float_literal"
    INTEGER = "integer_literal"
    TRUE = "true_literal"
    FALSE = "false_literal"
    NULL = "null_literal"
    REFERENCE = "reference_literal"
    SEQUENCE = "sequence_literal"
    MAP = "map_literal"
    MAP_ENTRY = "map_entry"
