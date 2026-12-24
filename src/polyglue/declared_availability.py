from polyglue.apple_availability import apple_availability, narrowed_availability, widest_requirement
from polyglue.native_type import NativeType
from polyglue.syntax_metadata import SyntaxMetadata


# The Apple availability of each record, enum and interface, which also needs what it uses: a record the types of its fields and an interface its bases.
class DeclaredAvailability:
    def __init__(self) -> None:
        self.metadata: dict[str, SyntaxMetadata | None] = {}
        self.dependencies: dict[str, list[str]] = {}
        self.resolved: dict[str, dict[str, str]] = {}

    def declare(self, name: str, metadata: SyntaxMetadata | None, fields: list[NativeType], bases: list[str] | None = None) -> None:
        self.metadata[name] = metadata
        self.dependencies[name] = [*(bases or []), *(used for field in fields for used in DeclaredAvailability.referenced(field))]

    # What each declaration and operation needs, for those that need more than any system.
    @property
    def versions(self) -> dict[str, dict[str, str]]:
        return {name: needed for name, needed in self.resolved.items() if needed}

    # A declaration needs the highest version of everything it reaches, so records that list each other all need the same.
    def resolve(self, name: str) -> dict[str, str]:
        if name in self.resolved:
            return self.resolved[name]

        reached = {name}
        pending = list(self.dependencies.get(name, ()))
        needed: dict[str, str] = {}

        while pending:
            used = pending.pop()

            if used in reached:
                continue

            reached.add(used)
            pending.extend(self.dependencies.get(used, ()))
            metadata = self.metadata.get(used)
            needed = needed if metadata is None else widest_requirement(needed, apple_availability(metadata))

        metadata = self.metadata.get(name)
        effective = needed if metadata is None else narrowed_availability(needed, metadata, "the declarations it uses")
        self.resolved[name] = effective
        return effective

    # An operation needs its interface's availability and that of every declaration its arguments and result use.
    def required(self, container: dict[str, str], signature: list[NativeType]) -> dict[str, str]:
        needed = container

        for native_type in signature:
            for name in DeclaredAvailability.referenced(native_type):
                needed = widest_requirement(needed, self.resolve(name))

        return needed

    # The records, enums, flags and interfaces a type names, directly or inside an optional, a collection, a result or a stream.
    @staticmethod
    def referenced(native_type: NativeType) -> list[str]:
        named = [native_type.interface] if native_type.interface else [native_type.c_name] if native_type.record or native_type.nominal else []
        nested = [native_type.optional_payload, native_type.array_element, native_type.list_element, native_type.record_element, native_type.set_key, native_type.map_value, native_type.stream_element, native_type.weak_target, *native_type.result_arguments, *native_type.generic_arguments]
        return named + [name for inner in nested if inner is not None for name in DeclaredAvailability.referenced(inner)]
