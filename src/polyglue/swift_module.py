from collections.abc import Mapping
from dataclasses import dataclass, field

from polyglue.external_target import ExternalTarget
from polyglue.native_plan import NativePlan


# One Swift module as the files of another one see it: its declarations under their Swift names.
@dataclass(frozen=True)
class SwiftModule:
    name: str
    plan: NativePlan
    # The modules this one imports, by their IDL names.
    imports: "Mapping[tuple[str, ...], SwiftModule]" = field(default_factory=dict)

    # The Swift name of every declaration, by its identity in the IDL.
    @property
    def names(self) -> dict[tuple[str, ...], str]:
        plan = self.plan
        names = {record.type.identity: record.type.cpp_name for record in plan.records}
        names |= {definition.type.identity: definition.type.cpp_name for definition in plan.enums}
        return names | {tuple(interface.identity.split(".")): interface.cpp_name for interface in plan.interfaces}

    # The enums, records and variants that are the error of a result in this module. They are a Swift Error, which a type of another module cannot become here.
    @property
    def errors(self) -> frozenset[str]:
        declared = {item.type.c_name for item in (*self.plan.enums, *self.plan.records)}
        return frozenset(result.result_arguments[1].c_name for result in self.plan.results if result.result_arguments[1].c_name in declared)

    # Every module this one reaches, with itself first.
    @property
    def reached(self) -> "dict[tuple[str, ...], SwiftModule]":
        found = {self.plan.module: self}

        for module in self.imports.values():
            found = module.reached | found

        return {self.plan.module: self} | found

    # The external types whose Swift adapter this module calls. The module that declares one converts it for the modules that import it.
    @property
    def adapters(self) -> dict[tuple[str, ...], ExternalTarget]:
        return {identity: mapping for identity, mapping in self.plan.adapters.items() if not any(identity in module.plan.adapters and identity[:-1] == module.plan.module for module in self.imports.values())}


SCALAR_NAMES = {f"{prefix}{width}_t": f"{swift}{width}" for prefix, swift in (("int", "Int"), ("uint", "UInt")) for width in (8, 16, 32, 64)} | {"float": "Float", "double": "Double"}
