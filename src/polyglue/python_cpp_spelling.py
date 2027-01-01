from collections.abc import Set as AbstractSet
from dataclasses import replace

from polyglue.cpp_spelling import CppSpelling
from polyglue.native_bundle import NativeBundle
from polyglue.native_plan import NativePlan
from polyglue.native_type import NativeType

# The parts of a type that are types too.
HELD_TYPES = ("optional_payload", "array_element", "list_element", "record_element", "stream_element", "weak_target", "set_key", "map_value", "result_arguments", "generic_arguments")


# Writes the types that Python converts as. A callback and an external type with an adapter are types of their own in the namespace python of their module, and every other type is its C++ type.
class PythonCppSpelling(CppSpelling):
    def __init__(self, bundle: NativeBundle, adapted: AbstractSet[tuple[str, ...]]) -> None:
        super().__init__(bundle.plan, bundle.module.namespace, {name: module.namespace for name, module in bundle.modules.modules.items()})
        self.bundle = bundle
        self.adapted = adapted

    def spell(self, native_type: NativeType, local: bool) -> str:
        if native_type.external in self.adapted:
            return self.tag(native_type.external[:-1], native_type.external[-1])

        if native_type.callback:
            return self.tag(native_type.identity[:-1], native_type.cpp_name)

        # The members of an instance of a generic record follow its arguments.
        if native_type.generic and (types := self.member_types(native_type)):
            return f"polyglue::python::Shape<{self.plain.spell(native_type, False)}, {', '.join(types)}>"

        return super().spell(native_type, local)

    # The python namespace of a module holds only these types, so nothing hides one of them.
    def tag(self, module: tuple[str, ...], name: str) -> str:
        return f"{self.scope(self.namespaces[module])}python::{name}"

    # The same type with its C++ names, for one of a plan that has the names of Python.
    def native(self, native_type: NativeType) -> NativeType:
        def rename(item: NativeType) -> NativeType:
            changes = {name: tuple(rename(child) for child in value) if isinstance(value, tuple) else rename(value) for name in HELD_TYPES if (value := getattr(item, name))}
            owner = self.bundle.modules.owners.get(item.interface or item.c_name)
            name = item.cpp_name if owner is None else owner.names.get(item.interface or item.c_name, item.cpp_name)
            return replace(item, cpp_name=name, **changes)

        return rename(native_type)

    # The callbacks and the adapted types among the given ones, which a header declares ahead by namespace.
    def tags(self, types: tuple[NativeType, ...]) -> dict[str, list[str]]:
        found: dict[str, set[str]] = {}

        for native_type in NativePlan.reached(types):
            if native_type.external in self.adapted or native_type.callback:
                module = native_type.external[:-1] if native_type.external in self.adapted else native_type.identity[:-1]
                found.setdefault(f"{self.namespaces[module]}::python", set()).add(native_type.external[-1] if native_type.external in self.adapted else native_type.cpp_name)
            elif native_type.generic:
                for namespace, names in self.tags(native_type.generic_arguments).items():
                    found.setdefault(namespace, set()).update(names)

        return {namespace: sorted(names) for namespace, names in sorted(found.items())}

    # The types of the members of an instance, when one of them is not its C++ type.
    def member_types(self, native_type: NativeType) -> tuple[str, ...]:
        records = {record.type.c_name: record for module in self.bundle.modules.modules.values() for record in module.plan.records}
        return self.typed(tuple(field.type for field in records[native_type.c_name].fields))

    def typed(self, types: tuple[NativeType, ...]) -> tuple[str, ...]:
        written = tuple(self.spell(item, False) for item in types)
        return written if written != tuple(CppSpelling.spell(self.plain, item, False) for item in types) else ()

    @property
    def plain(self) -> CppSpelling:
        return self.bundle.spelling
