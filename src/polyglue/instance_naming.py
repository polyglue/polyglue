from collections.abc import Mapping
from dataclasses import replace

from polyglue.native_alias import NativeAlias
from polyglue.native_plan import NativePlan
from polyglue.native_type import NativeType
from polyglue.plan_renaming import rename_plan
from polyglue.semantic_error import SemanticError
from polyglue.source_span import SourceSpan


class InstanceNaming:
    # A host without generic records names each concrete instance after the specialize name its module gives it, the first by name when it gives several, or after its C name without the prefix of that module, such as PageUser for Page<User>. The C bridge keeps the C names, so only the host-facing names change.
    @staticmethod
    def plan(plan: NativePlan, names: Mapping[str, str] | None = None) -> NativePlan:
        chosen = InstanceNaming.specialized(plan) if names is None else names
        prefixes = {item.module: item.prefix for item in plan.imports}

        def name_of(value: object) -> str | None:
            if not isinstance(value, NativeType) or not value.instance:
                return None

            stem = value.c_name.removeprefix(f"{prefixes.get(value.identity[:-1], plan.prefix)}_")
            return chosen.get(value.c_name) or "".join(part[:1].upper() + part[1:] for part in stem.split("_"))

        renamed = rename_plan(plan, name_of)
        return renamed if names is not None else replace(renamed, aliases=InstanceNaming.others(renamed.aliases), imports=tuple(replace(item, aliases=InstanceNaming.others(item.aliases)) for item in renamed.imports))

    # The specialize name of each instance, by C name. Only the module that owns an instance can specialize it.
    @staticmethod
    def specialized(plan: NativePlan) -> dict[str, str]:
        named: dict[str, str] = {}

        for alias in (*plan.aliases, *(alias for item in plan.imports for alias in item.aliases)):
            named.setdefault(alias.type.c_name, alias.cpp_name)

        return named

    # The aliases that still give an instance another name.
    @staticmethod
    def others(aliases: tuple[NativeAlias, ...]) -> tuple[NativeAlias, ...]:
        return tuple(alias for alias in aliases if alias.cpp_name != alias.type.cpp_name)

    # A host without type aliases names each instance after its specialize name, so one instance cannot take two of them.
    @staticmethod
    def alias_names(plan: NativePlan, language: str, span: SourceSpan) -> dict[str, str]:
        named: dict[str, str] = {}

        for alias in (*plan.aliases, *(alias for item in plan.imports for alias in item.aliases)):
            earlier = named.setdefault(alias.type.c_name, alias.cpp_name)

            if earlier != alias.cpp_name:
                raise SemanticError("NATIVE_UNSUPPORTED", f"{language} names a generic instance after its specialize name, so {alias.cpp_name} and {earlier} cannot name the same instance", span)

        return named
