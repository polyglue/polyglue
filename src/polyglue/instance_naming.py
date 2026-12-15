from collections.abc import Mapping
from dataclasses import fields, is_dataclass, replace

from polyglue.native_plan import NativePlan
from polyglue.native_type import NativeType
from polyglue.semantic_error import SemanticError
from polyglue.source_span import SourceSpan


class InstanceNaming:
    # A host without generic records names each concrete instance after its C name without the prefix of the module that owns it, such as PageUser for Page<User>, or after the name the host gives it, keyed by C name. The C glue keeps the C names, so only the host-facing names change.
    @staticmethod
    def plan(plan: NativePlan, names: Mapping[str, str] | None = None) -> NativePlan:
        chosen = names or {}
        prefixes = {item.module: item.prefix for item in plan.imports}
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
                    stem = value.c_name.removeprefix(f"{prefixes.get(value.identity[:-1], plan.prefix)}_")
                    changes["cpp_name"] = chosen.get(value.c_name) or "".join(part[:1].upper() + part[1:] for part in stem.split("_"))

                if any(changes[name] is not getattr(value, name) for name in changes):
                    renamed = replace(value, **changes)

            memo[id(value)] = renamed
            return renamed

        result = rename(plan)
        assert isinstance(result, NativePlan)
        return result

    # A host without type aliases names each instance after its specialize name, so one instance cannot take two of them.
    @staticmethod
    def alias_names(plan: NativePlan, language: str, span: SourceSpan) -> dict[str, str]:
        named: dict[str, str] = {}

        for alias in (*plan.aliases, *(alias for item in plan.imports for alias in item.aliases)):
            earlier = named.setdefault(alias.type.c_name, alias.cpp_name)

            if earlier != alias.cpp_name:
                raise SemanticError("NATIVE_UNSUPPORTED", f"{language} names a generic instance after its specialize name, so {alias.cpp_name} and {earlier} cannot name the same instance", span)

        return named
