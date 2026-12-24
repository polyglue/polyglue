import re
from collections.abc import Mapping
from dataclasses import replace

from polyglue.file_naming import FileNaming
from polyglue.header_unit import HeaderUnit
from polyglue.native_interface import NativeInterface
from polyglue.native_plan import NativePlan
from polyglue.native_record import NativeRecord
from polyglue.native_type import NativeType
from polyglue.semantic_error import SemanticError
from polyglue.source_span import SourceSpan

# The key of the constants of a module, which share one header and which no C name can equal.
CONSTANTS = "the constants"


# Splits the C or C++ API of a module into one header per declaration. Declarations that need each other's complete definition share the header of one of them, and the others forward to it.
class HeaderUnits:
    def __init__(self, plan: NativePlan, span: SourceSpan, files: Mapping[str, FileNaming]) -> None:
        self.plan = plan
        self.span = span
        # The file naming of each extension the target writes. The C headers are the same in every bundle of an app, and only the C++ target names its own headers.
        self.files = files
        self.types = self.declared_types()
        self.order = {name: index for index, name in enumerate(self.types)}
        self.representations = {item.external: item.c_name for types in self.types.values() for item in types if item.external in plan.cpp_adapters}
        self.links = {name: self.linked(name) for name in self.types}
        self.names = self.file_names()

    # Every declaration by its C name, in the order of the plan, with every type it names.
    def declared_types(self) -> dict[str, tuple[NativeType, ...]]:
        plan = self.plan
        declared: dict[str, tuple[NativeType, ...]] = {definition.type.c_name: () for definition in plan.enums}
        declared.update({native_type.c_name: tuple(NativePlan.reached((native_type,))) for native_type in (*plan.arrays, *plan.lists)})

        for layout in (*plan.value_layouts, *plan.trailing_results):
            if isinstance(layout, NativeRecord):
                declared[layout.type.c_name] = tuple(NativePlan.reached((layout.type, *layout.type.generic_arguments, *(field.type for field in layout.fields))))
            else:
                declared[layout.c_name] = tuple(NativePlan.reached((layout,)))

        declared.update({alias.c_name: tuple(NativePlan.reached((alias.type,))) for alias in plan.aliases})
        declared.update({stream.stream: tuple(NativePlan.reached((stream,))) for stream in plan.streams})

        # The hidden contract of static operations belongs to the interface that declares them.
        for interface in plan.interfaces:
            owner = self.owner(interface)
            operations = (*interface.operations, *interface.statics)
            types = NativePlan.reached(root for operation in operations for root in (operation.result, *(argument.type for argument in operation.arguments)))
            declared[owner] = (*declared.get(owner, ()), *types)

        if plan.constants:
            declared[CONSTANTS] = tuple(NativePlan.reached(constant.type for constant in plan.constants))

        return declared

    def owner(self, interface: NativeInterface) -> str:
        return next(item.c_name for item in self.plan.interfaces if item.cpp_name == interface.statics_of) if interface.statics_of else interface.c_name

    def linked(self, name: str) -> tuple[str, ...]:
        links = {target for item in self.types[name] for target in (item.c_name, item.interface, item.stream)}

        for interface in self.plan.interfaces:
            if interface.c_name == name:
                links.update(ancestor.c_name for ancestor in interface.ancestors)

            # A C++ interface names the interfaces that extend it, because it adopts their providers.
            if any(ancestor.c_name == name for ancestor in interface.ancestors):
                links.add(interface.c_name)

        # An adapter header may convert several external types, so every representation it names is declared before it.
        headers = {header for item in self.types[name] if item.external in self.plan.cpp_adapters for header in self.plan.cpp_adapters[item.external].adapter.references}
        links.update(self.representations[external] for external, mapping in self.plan.cpp_adapters.items() if external in self.representations and headers & set(mapping.adapter.references))
        return tuple(sorted((links & self.types.keys()) - {name}, key=self.order.__getitem__))

    # A header is named after its declaration without the C prefix of the module. A name given with @c.name may lack the prefix and a configured case can join two names, so two headers that would share a file fail, also where the file system ignores case.
    def file_names(self) -> dict[str, str]:
        names: dict[str, str] = {}
        taken: dict[str, str] = {}

        for declared in self.types:
            name = "constants" if declared == CONSTANTS else re.sub(r"_+", "-", declared.removeprefix(f"{self.plan.prefix}_")).strip("-").lower()

            for extension in self.files:
                file = self.file(name, extension)
                owner = taken.setdefault(file.casefold(), declared)

                if owner != declared:
                    raise SemanticError("NATIVE_NAME", f"{owner} and {declared} give the same header {file}. Rename one declaration or set @c.name", self.span)

            names[declared] = name

        return names

    # The file that holds the header with the given built-in name in C or C++.
    def file(self, name: str, extension: str) -> str:
        return f"{self.files[extension].stem(name)}.{extension}"

    # The groups of declarations that need each other, each after every group it needs.
    def groups(self) -> tuple[tuple[str, ...], ...]:
        reached = {name: self.reachable(name) for name in self.types}
        groups: list[tuple[str, ...]] = []
        placed: set[str] = set()

        def place(name: str) -> None:
            if name in placed:
                return

            group = tuple(other for other in self.types if other == name or (other in reached[name] and name in reached[other]))
            placed.update(group)

            for member in group:
                for link in self.links[member]:
                    place(link)

            groups.append(group)

        for name in self.types:
            place(name)

        return tuple(groups)

    def reachable(self, start: str) -> set[str]:
        seen: set[str] = set()
        pending = [start]

        while pending:
            for link in self.links[pending.pop()]:
                if link not in seen:
                    seen.add(link)
                    pending.append(link)

        return seen

    def units(self) -> tuple[HeaderUnit, ...]:
        groups = self.groups()
        # A shared header is named after a declaration of the IDL, not after a list or optional value that the cycle passes through.
        written = {*(record.type.c_name for record in self.plan.records), *(interface.c_name for interface in self.plan.interfaces)}
        owners = {group: next((name for name in group if name in written), group[0]) for group in groups}
        homes = {name: owners[group] for group in groups for name in group}
        units: list[HeaderUnit] = []

        for group in groups:
            home = self.names[owners[group]]
            needed = sorted({homes[link] for name in group for link in self.links[name]} - {owners[group]}, key=self.order.__getitem__)
            units.append(HeaderUnit(home, self.guard(home), tuple(self.names[name] for name in needed), self.part(frozenset(group))))
            units.extend(HeaderUnit(self.names[name], self.guard(self.names[name]), (home,)) for name in group if name != owners[group])

        return tuple(units)

    def guard(self, name: str) -> str:
        return f"{self.plan.guard}_{name.replace('-', '_').upper()}_PART"

    # The part of the plan that declares the given names and nothing else.
    def part(self, names: frozenset[str]) -> NativePlan:
        plan = self.plan
        used = {item.external for name in names for item in self.types[name]}
        generics = {layout.type.generic for layout in plan.records if layout.type.c_name in names}

        return replace(
            plan,
            enums=tuple(item for item in plan.enums if item.type.c_name in names),
            arrays=tuple(item for item in plan.arrays if item.c_name in names),
            lists=tuple(item for item in plan.lists if item.c_name in names),
            value_layouts=tuple(item for item in plan.value_layouts if (item.type if isinstance(item, NativeRecord) else item).c_name in names),
            results=tuple(item for item in plan.results if item.c_name in names),
            aliases=tuple(item for item in plan.aliases if item.c_name in names),
            streams=tuple(item for item in plan.streams if item.stream in names),
            interfaces=tuple(item for item in plan.interfaces if self.owner(item) in names),
            recursive=plan.recursive & (names | {item.record_element.c_name for item in plan.record_lists if item.c_name in names and item.record_element is not None}),
            constants=plan.constants if CONSTANTS in names else (),
            templates=tuple(item for item in plan.templates if item[0] in generics),
            cpp_adapters={external: mapping for external, mapping in plan.cpp_adapters.items() if external in used},
            retains_values=plan.holds_values,
        )

    # The modules whose types, bases or generic records a part names.
    def modules(self, part: NativePlan) -> frozenset[tuple[str, ...]]:
        types = HeaderUnits(part, self.span, self.files).types.values()
        named = {item.identity[:-1] for group in types for item in group}
        named.update(tuple(ancestor.identity.split("."))[:-1] for interface in part.interfaces for ancestor in interface.ancestors)
        return frozenset(named | {record.type.generic_module for record in part.records})
