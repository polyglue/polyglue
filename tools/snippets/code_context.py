from dataclasses import dataclass, field


@dataclass(frozen=True, slots=True)
class CodeContext:
    """What a fragment of one language may use without declaring it: typed variables and extra source."""

    variables: dict[str, str] = field(default_factory=dict)
    source: str = ""
