import re
from collections.abc import Callable
from dataclasses import dataclass

NEVER = re.compile(r"(?!)")


@dataclass(frozen=True, slots=True)
class Syntax:
    """The patterns that recognize the top-level chunks of one language."""

    imports: re.Pattern[str]
    declarations: re.Pattern[str]
    # Each pattern captures the names that a declaration or a statement gives to the code after it.
    bindings: tuple[re.Pattern[str], ...]
    # Lines that belong to the chunk below them, such as annotations and comments.
    prefix: re.Pattern[str]
    # Lines at the first column that continue the chunk above them, such as a closing brace.
    continuation: re.Pattern[str]
    comment: re.Pattern[str] = re.compile(r"//.*")
    # Methods that a page shows without the class around them.
    methods: re.Pattern[str] = NEVER
    opening: re.Pattern[str] = NEVER
    closing: re.Pattern[str] = NEVER
    imported: Callable[[str], list[str]] = lambda code: re.findall(r"\w+", code)
