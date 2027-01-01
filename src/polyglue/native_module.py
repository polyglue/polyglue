from collections.abc import Mapping
from dataclasses import dataclass
from functools import cached_property

from polyglue.c_spelling import CSpelling
from polyglue.file_naming import FileNaming
from polyglue.native_plan import NativePlan
from polyglue.native_use import NativeUse
from polyglue.semantic_error import SemanticError
from polyglue.source_span import SourceSpan

# The file of the constants of a module, which share one.
CONSTANTS = "Constants"


# The declarations of one module as the files of its C++, C and bridge folders see them: where each one is, and which others it needs.
@dataclass(frozen=True)
class NativeModule:
    plan: NativePlan
    namespace: str
    folder: str
    c_files: FileNaming
    cpp_files: FileNaming

    # The C++ name of every declaration with a file of its own, by its C name.
    @cached_property
    def names(self) -> dict[str, str]:
        plan = self.plan
        declared = {definition.type.c_name: definition.type.cpp_name for definition in plan.enums}
        declared.update((record.type.c_name, record.type.cpp_name) for record in plan.records if not record.type.generic)
        declared.update((generic.c_name, generic.cpp_name) for generic in plan.generics)
        declared.update((alias.c_name, alias.cpp_name) for alias in plan.aliases)
        declared.update((interface.c_name, interface.cpp_name) for interface in plan.interfaces)
        return declared

    # What each declaration of a value or a callback names in C++, by its C name. An interface is always known by a forward declaration, so it needs no place among them.
    @cached_property
    def uses(self) -> dict[str, tuple[NativeUse, ...]]:
        plan = self.plan
        converted = frozenset(plan.cpp_adapters)
        uses: dict[str, tuple[NativeUse, ...]] = {definition.type.c_name: () for definition in plan.enums}
        uses.update((record.type.c_name, tuple(use for field in record.fields for use in NativeUse.of(field.type, converted))) for record in plan.records if not record.type.generic)
        uses.update((generic.c_name, tuple(use for field in generic.fields for use in NativeUse.of(field.type, converted))) for generic in plan.generics)
        uses.update((alias.c_name, tuple(NativeUse.of(alias.type, converted, False))) for alias in plan.aliases)

        for callback in (interface for interface in plan.interfaces if interface.callback):
            invoke = callback.operations[0]
            uses[callback.c_name] = tuple(use for native_type in (invoke.result, *(argument.type for argument in invoke.arguments)) for use in NativeUse.of(native_type, converted, False))

        return uses

    # The C name of the declaration in this module that a use names, or nothing for another module.
    def target(self, use: NativeUse) -> str | None:
        if use.template:
            return next((generic.c_name for generic in self.plan.generics if use.type.generic_module == self.plan.module and generic.cpp_name == use.type.generic), None)

        return (use.type.interface or use.type.c_name) if use.type.identity[:-1] == self.plan.module else None

    @cached_property
    def reachable(self) -> dict[str, frozenset[str]]:
        links = {name: {target for use in uses if (target := self.target(use)) in self.uses} for name, uses in self.uses.items()}
        reached = {}

        for start in links:
            seen: set[str] = set()
            pending = [start]

            while pending:
                for link in links[pending.pop()] - seen:
                    seen.add(link)
                    pending.append(link)

            reached[start] = frozenset(seen)

        return reached

    # Whether two declarations need each other, so one of them starts from a forward declaration.
    def mutual(self, first: str, second: str) -> bool:
        return second in self.reachable.get(first, ()) and first in self.reachable.get(second, ())

    # The header of each bridge that describes every value of the module.
    @property
    def types_header(self) -> str:
        return f"{self.folder}/module-types.hpp"

    def cpp_path(self, cpp_name: str) -> str:
        return f"{self.folder}/{self.cpp_files.stem(cpp_name)}"

    # A C header is named after its declaration without the prefix of the module. A module named after its main declaration gives its header that name.
    def c_path(self, c_name: str) -> str:
        prefix = f"{self.plan.prefix}_"
        name = c_name.removeprefix(prefix) if c_name.startswith(prefix) else c_name.rsplit("_", 1)[-1] if c_name == self.plan.prefix else c_name
        return f"{self.folder}/{self.c_files.stem('-'.join(part for part in name.lower().split('_') if part))}"

    # Two declarations never share a file, also where the file system ignores case.
    def check_files(self, span: SourceSpan) -> None:
        constants = {CONSTANTS: self.cpp_path(CONSTANTS)} if self.plan.constants else {}
        externals = {".".join(external): self.cpp_path(external[-1]) for external in self.plan.cpp_representations if external in self.plan.cpp_adapters}
        internal = {"the internal header of the module": self.types_header.removesuffix(".hpp")}
        cpp = internal | {name: self.cpp_path(cpp_name) for name, cpp_name in self.names.items()} | constants | externals
        c = {name: self.c_path(name) for name in self.c_names}

        for language, paths in (("cpp", cpp), ("c", c)):
            taken: dict[str, str] = {}

            for name, path in paths.items():
                owner = taken.setdefault(path.casefold(), name)

                if owner != name:
                    raise SemanticError("NATIVE_NAME", f"{owner} and {name} give the same file {path}. Rename one declaration or set @{language}.name", span)

    # The C names of the declarations with a C header: every one but a generic record, whose instances have one each.
    @property
    def c_names(self) -> tuple[str, ...]:
        generics = {generic.c_name for generic in self.plan.generics}
        instances = (record.type.c_name for record in self.plan.records if record.type.generic)
        return (*(name for name in self.names if name not in generics), *instances, *(("constants",) if self.plan.constants else ()))


# Every module a build reaches, which finds the module of a type.
@dataclass(frozen=True)
class NativeModules:
    modules: Mapping[tuple[str, ...], NativeModule]

    def owner(self, module: tuple[str, ...]) -> NativeModule:
        return self.modules[module]

    @cached_property
    def owners(self) -> dict[str, NativeModule]:
        return {name: module for module in self.modules.values() for name in (*module.names, *(record.type.c_name for record in module.plan.records))}

    # The records without text, lists or references, whose C value owns nothing.
    @cached_property
    def plain(self) -> frozenset[str]:
        plain: set[str] = set()
        pending = {record.type.c_name: record for module in self.modules.values() for record in module.plan.records if not record.type.variant}

        while found := [name for name, record in pending.items() if all(CSpelling.plain(field.type, frozenset(plain)) for field in record.fields)]:
            plain.update(found)
            pending = {name: record for name, record in pending.items() if name not in plain}

        return frozenset(plain)
