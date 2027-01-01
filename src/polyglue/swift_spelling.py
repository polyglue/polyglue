from collections.abc import Iterable
from functools import cached_property

from polyglue.c_spelling import CSpelling
from polyglue.external_target import ExternalTarget
from polyglue.native_field import NativeField
from polyglue.native_interface import NativeInterface
from polyglue.native_operation import NativeOperation
from polyglue.native_plan import NativePlan
from polyglue.native_type import NativeType
from polyglue.swift_module import SCALAR_NAMES, SwiftModule

TEMPORAL_NAMES = {"date": "DateComponents", "time": "DateComponents", "timestamp": "Date", "duration": "TimeInterval"}
# The types of the support that a file with a bridge sees, besides the ones no declaration can be named after.
SUPPORT_TYPES = frozenset({"Bridge", "PolyGlueData", "PolyGlueErrorDetails", "PolyGlueResult", "PolyGlueRuntimeError", "PolyGlueStatus", "PolyGlueWeakRef", "ServiceRegistry"})
# The bridges whose reads and writes cannot fail.
SAFE_READS = frozenset({"Bool", "Bytes", "ByteList", "Duration", "Timestamp", "Uuid"})
SAFE_WRITES = frozenset({"Bool", "Bytes", "ByteList", "DataRef", "Enum", "Text", "Uuid", "WeakRef"})


# Writes the Swift types and bridges of one file. A name is plain, and only a name that two modules in the file declare has its module.
class SwiftSpelling:
    def __init__(self, module: SwiftModule, types: Iterable[NativeType], extended: frozenset[str] = frozenset()) -> None:
        self.module = module
        self.reached = module.reached
        self.types = self.named(types)
        # The interfaces of other modules that this module extends, which have a bridge of their own here.
        self.extended = extended

    # Every type the file names at any depth. A callback is an alias of a closure, and Swift wants the module of each type of that closure too.
    def named(self, types: Iterable[NativeType]) -> tuple[NativeType, ...]:
        callbacks = {tuple(interface.identity.split(".")): interface for module in self.reached.values() for interface in module.plan.interfaces if interface.callback}
        found = list(NativePlan.reached(types))
        opened = set()

        for item in found:
            if item.callback and item.identity not in opened and item.identity in callbacks:
                opened.add(item.identity)
                signature = callbacks[item.identity].operations[0]
                found.extend(NativePlan.reached((signature.result, *(argument.type for argument in signature.arguments))))

        return tuple(found)

    @cached_property
    def owners(self) -> dict[tuple[str, ...], SwiftModule]:
        return {identity: module for module in self.reached.values() for identity in module.names}

    @cached_property
    def adapters(self) -> dict[tuple[str, ...], ExternalTarget]:
        return {identity: mapping for module in self.reached.values() for identity, mapping in module.plan.adapters.items()}

    @cached_property
    def errors(self) -> frozenset[str]:
        return frozenset(name for module in self.reached.values() for name in module.errors)

    @cached_property
    def uses_foundation(self) -> bool:
        return any(item.temporal or item.uuid or item.scoped_view or item.value_kind == "POLYGLUE_VALUE_BYTES" for item in self.types if item.external not in self.adapters)

    # The modules whose names the file writes, without the support.
    @cached_property
    def imports(self) -> tuple[str, ...]:
        names = {"Foundation"} if self.uses_foundation else set()

        for item in self.types:
            if item.external in self.adapters:
                names.update(self.adapters[item.external].references)
            elif (owner := self.owner(item)) is not None and owner is not self.module:
                names.add(owner.name)

        return tuple(sorted(names))

    # The modules whose bridges convert the external types the file names.
    @cached_property
    def converters(self) -> frozenset[str]:
        owners = (self.reached[item.external[:-1]] for item in self.types if item.external in self.adapters and item.external not in self.module.adapters)
        return frozenset(owner.name for owner in owners)

    def owner(self, native_type: NativeType) -> SwiftModule | None:
        return self.owners.get(native_type.identity) if native_type.interface or native_type.record or native_type.nominal else None

    # A name of the standard library, of Foundation or of the support. Every declaration of the IDL with that name hides it.
    def known(self, module: str, name: str) -> str:
        return f"{module}.{name}" if any(name in item.names.values() for item in self.reached.values()) else name

    def standard(self, name: str) -> str:
        return self.known("Swift", name)

    def foundation(self, name: str) -> str:
        return self.known("Foundation", name)

    def support(self, name: str) -> str:
        return self.known("PolyGlue", name)

    # A declaration of the IDL. One of another module hides nothing, so its module comes first in a file with Foundation and when the support has a type with its name.
    def declared(self, native_type: NativeType, suffix: str = "") -> str:
        owner = self.owner(native_type) or self.module
        name = owner.names.get(native_type.identity, native_type.cpp_name)
        others = (item for item in self.reached.values() if item is not owner)
        clashes = owner is not self.module and ((not suffix and (self.uses_foundation or name in SUPPORT_TYPES)) or any(name in item.names.values() for item in others))
        return f"{owner.name}.{name}{suffix}" if clashes else f"{name}{suffix}"

    # The Swift Result needs an error that conforms to Error.
    def failable(self, result: NativeType) -> bool:
        failure = result.result_arguments[1]
        return failure.c_name in self.errors and failure.external not in self.adapters

    def called(self, native_type: NativeType) -> bool:
        interface = next(item for item in self.owners[native_type.identity].plan.interfaces if item.c_name == native_type.interface)
        return not interface.implementable_in("swift")

    def type(self, native_type: NativeType) -> str:
        if native_type.external in self.adapters:
            return self.adapters[native_type.external].type or ""

        if native_type.c_name == "void":
            return self.standard("Void")

        if native_type.optional_payload is not None:
            payload = self.type(native_type.optional_payload)
            return f"({payload})?" if " " in payload and not payload.endswith((">", "]", ")?")) else f"{payload}?"

        if native_type.interface and not native_type.callback and not self.called(native_type):
            return f"any {self.declared(native_type)}"

        if native_type.interface or native_type.record or native_type.nominal:
            return self.declared(native_type)

        if native_type.stream_element is not None:
            return f"{self.standard('AsyncThrowingStream')}<{self.type(native_type.stream_element)}, any {self.standard('Error')}>"

        if native_type.data_ref:
            return self.support("PolyGlueData")

        if native_type.weak_target is not None:
            return f"{self.support('PolyGlueWeakRef')}<{self.type(native_type.weak_target)}>"

        if native_type.result_arguments:
            success, failure = native_type.result_arguments
            name = self.standard("Result") if self.failable(native_type) else self.support("PolyGlueResult")
            return f"{name}<{self.type(success)}, {self.type(failure)}>"

        if native_type.map_value is not None and native_type.set_key is not None:
            return f"[{self.type(native_type.set_key)}: {self.type(native_type.map_value)}]"

        if native_type.set_key is not None:
            return f"{self.standard('Set')}<{self.type(native_type.set_key)}>"

        element = CSpelling.element(native_type)

        if element is not None:
            return f"[{self.type(element)}]"

        if native_type.temporal:
            return self.foundation(TEMPORAL_NAMES[native_type.temporal])

        if native_type.uuid:
            return self.foundation("UUID")

        if native_type.boolean:
            return self.standard("Bool")

        if native_type.scoped_view or native_type.value_kind == "POLYGLUE_VALUE_BYTES":
            return self.foundation("Data")

        return self.standard("String" if native_type.value_kind else SCALAR_NAMES[native_type.c_name])

    # The type of a parameter. A closure that outlives the call that receives it escapes.
    def parameter(self, native_type: NativeType, operation: NativeOperation) -> str:
        spelled = self.type(native_type)

        if native_type.buffer == "mutable":
            return f"inout {spelled}"

        return f"@escaping {spelled}" if native_type.callback and native_type.external not in self.adapters and not SwiftSpelling.scoped(native_type, operation) else spelled

    # A callback of a call that waits for its answer ends with that call.
    @staticmethod
    def scoped(native_type: NativeType, operation: NativeOperation) -> bool:
        return native_type.callback and not native_type.async_callback and native_type.lifetime != "retained" and not operation.async_prefix

    @staticmethod
    def scoped_arguments(operation: NativeOperation) -> list[NativeField]:
        return [argument for argument in operation.arguments if SwiftSpelling.scoped(argument.type, operation)]

    # The type that converts the values of a type between Swift and C.
    def bridge(self, native_type: NativeType) -> str:
        support = self.support("Bridge")

        if native_type.external in self.adapters:
            shared = native_type.external not in self.module.adapters
            clashes = shared and sum(native_type.external[-1] == identity[-1] for identity in self.adapters) > 1
            return f"{f'{self.reached[native_type.external[:-1]].name}.' if clashes else ''}{native_type.external[-1]}Bridge"

        if native_type.optional_payload is not None:
            return f"{support}.Optional<{self.bridge(native_type.optional_payload)}>"

        if native_type.nominal:
            return f"{support}.Enum<{self.type(native_type)}>"

        if native_type.interface in self.extended:
            return f"{native_type.cpp_name}Bridge"

        if native_type.interface or native_type.record:
            return self.declared(native_type, "Bridge")

        if native_type.stream_element is not None:
            return f"{support}.Stream<{self.bridge(native_type.stream_element)}>"

        if native_type.weak_target is not None:
            return f"{support}.WeakRef<{self.bridge(native_type.weak_target)}>"

        if native_type.result_arguments:
            success, failure = native_type.result_arguments
            return f"{support}.{'Result' if self.failable(native_type) else 'ValueResult'}<{self.bridge(success)}, {self.bridge(failure)}>"

        if native_type.map_value is not None and native_type.set_key is not None:
            return f"{support}.Map<{self.bridge(native_type.set_key)}, {self.bridge(native_type.map_value)}>"

        if native_type.set_key is not None:
            return f"{support}.Set<{self.bridge(native_type.set_key)}>"

        element = CSpelling.element(native_type)

        if element is not None and not CSpelling.packed_bytes(native_type):
            return f"{support}.List<{self.bridge(element)}>"

        return f"{support}.{self.simple_bridge(native_type)}"

    def simple_bridge(self, native_type: NativeType) -> str:
        if native_type.c_name == "void":
            return "Nothing"

        if CSpelling.packed_bytes(native_type):
            return "ByteList"

        if native_type.data_ref:
            return "DataRef"

        if native_type.temporal:
            return native_type.temporal.capitalize()

        if native_type.uuid:
            return "Uuid"

        if native_type.boolean:
            return "Bool"

        if native_type.scoped_view or native_type.value_kind == "POLYGLUE_VALUE_BYTES":
            return "Bytes"

        return "Text" if native_type.value_kind else f"Number<{self.type(native_type)}>"

    # A number is the same value in C.
    def number(self, native_type: NativeType) -> bool:
        return native_type.external not in self.adapters and native_type.c_name in SCALAR_NAMES and len(native_type.identity) == 1 and not (native_type.boolean or native_type.temporal)

    def read(self, native_type: NativeType, value: str) -> str:
        return value if self.number(native_type) else f"{self.bridge(native_type)}.read({value})"

    def write(self, native_type: NativeType, value: str, memory: str = "memory") -> str:
        return value if self.number(native_type) else f"{self.bridge(native_type)}.write({value}, {memory})"

    def reads(self, types: Iterable[NativeType]) -> str:
        return "try " if any(self.fails(item, SAFE_READS) for item in types) else ""

    def writes(self, types: Iterable[NativeType]) -> str:
        return "try " if any(self.fails(item, SAFE_WRITES) for item in types) else ""

    def fails(self, native_type: NativeType, safe: frozenset[str]) -> bool:
        if self.number(native_type):
            return False

        name = self.bridge(native_type).removeprefix(f"{self.support('Bridge')}.").split("<")[0]
        return name not in safe

    # Every NaN is one value and +0 is not -0, so the numbers of a record compare by their bits. A value without numbers compares as it is.
    def exact(self, native_type: NativeType, value: str) -> str:
        support = self.support("Bridge")

        if native_type.float_width:
            return f"{support}.exact({value})"

        if native_type.optional_payload is not None:
            return self.mapped(native_type.optional_payload, value, "map")

        if native_type.result_arguments:
            success, failure = native_type.result_arguments
            changed = f"{value}.map {{ true }}" if success.c_name == "void" else self.mapped(success, value, "map")
            return self.mapped(failure, changed, "mapError")

        element = native_type.map_value if native_type.set_key is not None else CSpelling.element(native_type)
        return value if element is None else self.mapped(element, value, "mapValues" if native_type.map_value else "map")

    def mapped(self, native_type: NativeType, value: str, function: str) -> str:
        if native_type.float_width:
            return f"{value}.{function}({self.support('Bridge')}.exact)"

        inner = self.exact(native_type, "$0")
        return value if inner == "$0" else f"{value}.{function} {{ {inner} }}"

    # The name of an interface as a type: any Cart, or the class Cart.
    def interface(self, interface: NativeInterface) -> str:
        name = self.declared_interface(interface)
        return f"any {name}" if interface.implementable_in("swift") else name

    def declared_interface(self, interface: NativeInterface) -> str:
        return self.declared(SwiftSpelling.reference(interface))

    # The type an interface has as a value.
    @staticmethod
    def reference(interface: NativeInterface) -> NativeType:
        return NativeType(tuple(interface.identity.split(".")), interface.c_name, interface.cpp_name, interface=interface.c_name, callback=interface.callback)
