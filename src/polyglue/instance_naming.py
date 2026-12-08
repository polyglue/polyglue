from collections.abc import Mapping
from dataclasses import fields, is_dataclass, replace

from polyglue.native_plan import NativePlan
from polyglue.native_type import NativeType


class InstanceNaming:
    # A host without generic records names each concrete instance after its C name, such as PageUser for Page<User>, or after the name the host gives it, keyed by C name. The C glue keeps the C names, so only the host-facing names change.
    @staticmethod
    def plan(plan: NativePlan, names: Mapping[str, str] | None = None) -> NativePlan:
        chosen = names or {}
        memo: dict[int, object] = {}

        def rename(value: object) -> object:
            if id(value) in memo:
                return memo[id(value)]

            renamed = value

            if isinstance(value, tuple):
                renamed = tuple(rename(item) for item in value)
            elif is_dataclass(value) and not isinstance(value, type):
                changes = {field.name: rename(getattr(value, field.name)) for field in fields(value)}

                if isinstance(value, NativeType) and value.instance:
                    stem = value.c_name.removeprefix(f"{plan.prefix}_")
                    changes["cpp_name"] = chosen.get(value.c_name) or "".join(part[:1].upper() + part[1:] for part in stem.split("_"))

                if any(changes[name] is not getattr(value, name) for name in changes):
                    renamed = replace(value, **changes)

            memo[id(value)] = renamed
            return renamed

        result = rename(plan)
        assert isinstance(result, NativePlan)
        return result
