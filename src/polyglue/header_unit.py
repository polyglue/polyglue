from dataclasses import dataclass

from polyglue.native_plan import NativePlan


# One generated header with its built-in name: the part of the plan it declares and the headers of the same module it needs first. A header that only forwards to the one holding its declaration has no plan.
@dataclass(frozen=True, slots=True)
class HeaderUnit:
    name: str
    guard: str
    includes: tuple[str, ...]
    plan: NativePlan | None = None
