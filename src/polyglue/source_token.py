from typing import NamedTuple


# One token of a rendered source. The texts of all tokens of a source, joined, are the source again.
class SourceToken(NamedTuple):
    kind: str
    text: str
