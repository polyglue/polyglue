from collections.abc import Callable
from dataclasses import fields, is_dataclass, replace

from polyglue.native_plan import NativePlan


# Gives new public names to parts of a plan. The function returns the name of one part, or None to keep it, and every part that holds a renamed one is copied with it.
def rename_plan(plan: NativePlan, name_of: Callable[[object], str | None]) -> NativePlan:
    memo: dict[int, object] = {}

    def rename(value: object) -> object:
        if id(value) in memo:
            return memo[id(value)]

        renamed = value

        if isinstance(value, tuple):
            renamed = tuple(rename(item) for item in value)
        elif is_dataclass(value) and not isinstance(value, type):
            changes = {field.name: rename(getattr(value, field.name)) for field in fields(value)}
            name = name_of(value)

            if name is not None:
                changes["cpp_name"] = name

            if any(changes[key] is not getattr(value, key) for key in changes):
                renamed = replace(value, **changes)

        memo[id(value)] = renamed
        return renamed

    result = rename(plan)
    assert isinstance(result, NativePlan)
    return result
