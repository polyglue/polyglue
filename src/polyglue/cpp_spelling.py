from collections.abc import Mapping

from polyglue.native_plan import NativePlan
from polyglue.native_type import NativeType

# The C++ type and the header of each built-in type of the IDL.
BUILTINS = {
    "void": ("void", ""),
    "bool": ("bool", ""),
    "float32": ("float", ""),
    "float64": ("double", ""),
    "string": ("std::string", "string"),
    "bytes": ("std::vector<std::uint8_t>", "vector"),
    "date": ("std::chrono::year_month_day", "chrono"),
    "time": ("std::chrono::microseconds", "chrono"),
    "timestamp": ("std::chrono::sys_time<std::chrono::microseconds>", "chrono"),
    "duration": ("std::chrono::nanoseconds", "chrono"),
    "uuid": ("polyglue::Uuid", "polyglue/uuid.hpp"),
    "DataView": ("std::span<const std::uint8_t>", "span"),
    "MutableDataView": ("std::span<std::uint8_t>", "span"),
    "DataRef": ("polyglue::DataRef", "polyglue/data-ref.hpp"),
} | {f"{prefix}{width}": (f"std::{prefix}{width}_t", "cstdint") for prefix in ("int", "uint") for width in (8, 16, 32, 64)}


# The built-in types whose C++ variable has no value until one is written.
UNSET_TYPES = frozenset(BUILTINS) - {"void", "string", "bytes", "timestamp", "uuid", "DataView", "MutableDataView", "DataRef"}


# The types whose C++ spelling also names a byte.
BYTE_TYPES = frozenset({"bytes", "DataView", "MutableDataView"})


# The namespaces of the support around or beside the generated code, which hide a namespace of the app with the same name.
SUPPORT_NAMESPACES = frozenset({"abi", "bridge", "c", "dart", "detail", "java", "jni", "kotlin", "objc", "python", "wasm", "wire"})


# Writes the C++ types of one module. A type of the module is written alone, unless a member of the module has the same name and would hide it.
class CppSpelling:
    def __init__(self, plan: NativePlan, namespace: str, namespaces: Mapping[tuple[str, ...], str]) -> None:
        self.plan = plan
        self.namespace = namespace
        # The C++ namespace of every module this one reaches, with its own.
        self.namespaces = {**namespaces, plan.module: namespace}

    # The type for the headers of the module, which are inside its namespace.
    def local(self, native_type: NativeType) -> str:
        return self.spell(native_type, True)

    # Whether a variable of the type holds no value until one is written, so a field starts empty instead.
    def unset(self, native_type: NativeType) -> bool:
        return native_type.external not in self.plan.cpp_adapters and (native_type.nominal == "enum" or (len(native_type.identity) == 1 and native_type.identity[0] in UNSET_TYPES))

    # The type with every namespace, for code outside the namespace.
    def qualified(self, native_type: NativeType) -> str:
        return self.spell(native_type, False)

    def spell(self, native_type: NativeType, local: bool) -> str:
        if native_type.external in self.plan.cpp_adapters:
            return self.host(self.plan.cpp_adapters[native_type.external].type or "")

        if native_type.weak_target is not None:
            return f"polyglue::WeakRef<{self.declared(native_type.weak_target.cpp_name, native_type.weak_target.identity[:-1], local)}>"

        if native_type.stream_element is not None:
            return f"polyglue::StreamSource<{self.spell(native_type.stream_element, local)}>"

        if native_type.optional_payload is not None:
            return f"std::optional<{self.spell(native_type.optional_payload, local)}>"

        if native_type.result_arguments:
            return f"polyglue::Result<{', '.join(self.spell(argument, local) for argument in native_type.result_arguments)}>"

        if native_type.map_value is not None and native_type.set_key is not None:
            return f"std::map<{self.spell(native_type.set_key, local)}, {self.spell(native_type.map_value, local)}>"

        if native_type.set_key is not None:
            return f"std::set<{self.spell(native_type.set_key, local)}>"

        element = native_type.record_element or native_type.list_element or native_type.array_element

        if element is not None:
            return f"std::vector<{self.spell(element, local)}>"

        if native_type.parameter:
            return native_type.cpp_name

        if native_type.generic:
            return f"{self.declared(native_type.generic, native_type.generic_module, local)}<{', '.join(self.spell(argument, local) for argument in native_type.generic_arguments)}>"

        if len(native_type.identity) == 1:
            return BUILTINS[native_type.identity[0]][0]

        name = self.declared(native_type.cpp_name, native_type.identity[:-1], local)
        return f"std::shared_ptr<{name}>" if native_type.interface and not native_type.callback else name

    def declared(self, name: str, module: tuple[str, ...], local: bool) -> str:
        if module == self.plan.module and local and name not in self.plan.member_names:
            return name

        return f"{self.scope(self.namespaces[module])}{name}"

    def qualified_name(self, name: str, module: tuple[str, ...]) -> str:
        return self.declared(name, module, False)

    # A type of the app under the name its mapping gives.
    def host(self, name: str) -> str:
        namespace, _, last = name.rpartition("::")
        return f"{self.scope(namespace)}{last}" if namespace else name

    # The namespace before a name. A name that starts like a namespace around this code would be looked up there, so it starts from the global one.
    def scope(self, namespace: str) -> str:
        first = namespace.split("::")[0]
        own = self.namespace.split("::")
        hidden = first in SUPPORT_NAMESPACES or first in own[1:] or any(known.split("::")[: depth + 1] == [*own[:depth], first] for known in self.namespaces.values() for depth in range(1, len(own) + 1))
        return f"{'::' if hidden else ''}{namespace}::"

    # The headers of the standard library and the support that the types need, at any depth.
    def headers(self, types: "tuple[NativeType, ...]") -> frozenset[str]:
        found: set[str] = set()
        pending = list(NativePlan.reached(types))

        while pending:
            native_type = pending.pop()
            pending.extend(NativePlan.reached(native_type.generic_arguments))

            if native_type.external in self.plan.cpp_adapters:
                found.update(self.plan.cpp_adapters[native_type.external].references)
                continue

            found.add(self.header(native_type))

            if native_type.identity[0] in BYTE_TYPES:
                found.add("cstdint")

        return frozenset(found - {""})

    @staticmethod
    def header(native_type: NativeType) -> str:
        containers = (
            (native_type.weak_target, "polyglue/weak-ref.hpp"),
            (native_type.stream_element, "polyglue/stream.hpp"),
            (native_type.optional_payload, "optional"),
            (native_type.result_arguments, "polyglue/result.hpp"),
            (native_type.map_value, "map"),
            (native_type.set_key, "set"),
            (native_type.record_element or native_type.list_element or native_type.array_element, "vector"),
        )
        container = next((header for held, header in containers if held), None)

        if container is not None:
            return container

        if native_type.interface and not native_type.callback:
            return "memory"

        return BUILTINS[native_type.identity[0]][1] if len(native_type.identity) == 1 and not native_type.parameter else ""
