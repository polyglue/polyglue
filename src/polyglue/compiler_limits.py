from dataclasses import dataclass, fields, replace


@dataclass(frozen=True, slots=True)
class CompilerLimits:
    max_text_input_bytes: int = 16_777_216
    max_total_input_bytes: int = 268_435_456
    max_syntax_depth: int = 256
    max_declarations: int = 100_000
    max_specializations: int = 10_000
    max_specialization_depth: int = 128

    # Every manifest in an invocation may only tighten a limit, so the effective value is the smallest one declared.
    def tighten(self, settings: dict[str, int]) -> "CompilerLimits":
        return replace(self, **{name: min(getattr(self, name), value) for name, value in settings.items()})


LIMIT_KEYS = frozenset(field.name for field in fields(CompilerLimits))
DEFAULT_LIMITS = CompilerLimits()
