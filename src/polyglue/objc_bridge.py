from jinja2 import Environment

from polyglue.native_bundle import NativeBundle
from polyglue.native_interface import NativeInterface
from polyglue.native_operation import NativeOperation
from polyglue.native_plan import NativePlan
from polyglue.native_record import NativeRecord
from polyglue.native_type import NativeType
from polyglue.objc_spelling import ObjcSpelling
from polyglue.objc_types import ObjcTypes


# Renders the Objective-C++ files that connect a module to its C++ types. They name the properties and the selectors, and the support does the rest.
class ObjcBridge:
    def __init__(self, bundle: NativeBundle, types: ObjcTypes) -> None:
        self.bundle = bundle
        self.types = types
        self.module = bundle.module
        namespaces = {name: module.namespace for name, module in bundle.modules.modules.items()}
        # The types under their names in Objective-C, because C++ has another name for an instance of a generic record.
        self.named = {item.identity: item for item in types.plan.named_types}
        self.spelling = ObjcSpelling(bundle.plan, bundle.module.namespace, namespaces, frozenset(types.adapters))

    def render(self, environment: Environment) -> dict[str, str]:
        files: dict[str, str] = {}
        environment.globals.update(bridge=self)
        plan = self.bundle.plan
        own = plan.module
        types_header = self.types_header(own)
        headers: set[str] = set()
        includes: set[str] = set()
        named_types: list[NativeType] = []
        parts = []

        def text(template: str, **context: object) -> str:
            return environment.get_template(f"objc/{template}.jinja").render(**context)

        # The plan of Objective-C names the same declarations as the one of C++, in the same order.
        for record, named in zip(plan.records, self.types.plan.records, strict=True):
            kind = "variant" if record.type.variant else "record"
            stem = self.types.type_stem(named.type)
            fields = tuple(field.type for field in record.fields)
            headers.add(f"{stem}.h")
            includes |= {"polyglue/objc/bridged.hpp", "tuple", *self.headers(fields, record)}
            named_types.extend(fields if self.field_types(record) else ())
            parts.append(text(f"bridge-{kind}.hpp", record=record, named=named))
            files[f"{stem}.mm"] = text(f"bridge-{kind}.mm", record=record, named=named, header=types_header)

        for identity in (identity for identity in plan.cpp_representations if identity in self.types.adapters and identity[:-1] == own):
            representation = plan.cpp_representations[identity]
            includes |= {"polyglue/objc/adapted.hpp", *self.adapter_headers(identity, representation)}
            named_types.append(representation)
            parts.append(text("bridge-external.hpp", identity=identity, mapping=self.types.adapters[identity], representation=representation))

        for interface, named in zip(plan.interfaces, self.types.plan.interfaces, strict=True):
            if interface.constant_group:
                continue

            stem = self.types.stem(own, named.c_name)
            types = NativeBundle.signature_types(interface)

            if interface.callback:
                headers.add(f"{stem}.h")
                includes |= {"polyglue/objc/callback.hpp", self.bundle.cpp_header(interface.c_name), *self.headers(types)}
                named_types.extend(types if self.signature(interface.operations[0]) else ())
                parts.append(text("bridge-callback.hpp", interface=interface, named=named))
            else:
                files[f"{stem}.mm"] = text("bridge-interface.mm", interface=interface, named=named, header=f"{stem}.h", includes=self.headers(types))

        if parts:
            includes.discard(types_header)
            files[types_header.removeprefix("objc/internal/")] = text("types.hpp", headers=sorted(headers), includes=sorted(includes), forwards=self.forwards(tuple(named_types)), parts=parts)

        return files

    # The header that describes the values of a module to the support, with the prefix of the module, because the files of every module share one folder.
    def types_header(self, module: tuple[str, ...]) -> str:
        return f"objc/internal/{self.bundle.modules.owner(module).plan.prefix.replace('_', '-')}-module-types.hpp"

    # The namespaces and the names of the types of the bridge that a header names before they are complete.
    def forwards(self, types: tuple[NativeType, ...]) -> list[tuple[str, list[str]]]:
        found: dict[str, set[str]] = {}

        for item in NativePlan.reached(types):
            if item.external in self.types.adapters or item.callback:
                external = item.external in self.types.adapters
                owner = self.bundle.modules.owner(item.external[:-1] if external else item.identity[:-1])
                found.setdefault(f"{owner.namespace}::objc", set()).add(item.external[-1] if external else item.cpp_name)

        return [(scope, sorted(names)) for scope, names in sorted(found.items())]

    def adapter_headers(self, identity: tuple[str, ...], representation: NativeType) -> tuple[str, ...]:
        mapping = self.types.adapters[identity]
        references = (*mapping.references, *(mapping.adapter.references if mapping.adapter is not None else ()))
        converted = (self.bundle.external_header("bridge/common", identity),) if identity in self.bundle.plan.cpp_adapters else ()
        return tuple(sorted({*references, *converted, *self.headers((representation,))}))

    # The headers that describe the types a file names. Each one includes what its own type needs.
    def headers(self, types: tuple[NativeType, ...], record: NativeRecord | None = None) -> tuple[str, ...]:
        found: set[str] = set()

        # The name of an instance of a generic record also names its arguments.
        if record is not None:
            described = self.bundle.record_header(record) if record.type.variant else self.bundle.described("bridge/common", record)
            found |= {described, *self.bundle.named_headers(record.type.generic_arguments)}

        for item in NativePlan.reached(types):
            if item.external in self.types.adapters:
                found.add(self.types_header(item.external[:-1]))
            elif item.external in self.bundle.converted:
                found.add(self.bundle.external_header("bridge/common", item.external))
            elif item.nominal == "enum":
                found.add(self.bundle.types_header("bridge/common", item.c_name))
            elif item.interface and not item.callback:
                found.add(self.bundle.cpp_header(item.interface))
            elif item.record or item.callback:
                found.add(self.types_header(self.bundle.modules.owners[item.interface or item.c_name].plan.module))

        return tuple(sorted(found))

    # The types of the fields or the cases that C++ does not tell the support, or nothing.
    def field_types(self, record: NativeRecord) -> str:
        fields = ["void" if field.type.c_name == "void" else self.spelling.qualified(field.type) for field in record.fields]
        plain = ["void" if field.type.c_name == "void" else self.bundle.spelling.qualified(field.type) for field in record.fields]

        if fields == plain:
            return ""

        return ", ".join(f"std::type_identity<{field}>" for field in fields) if record.type.variant else ", ".join(fields)

    # The description of a method, with its signature for Objective-C when the C++ one does not tell the types apart.
    def method(self, interface: NativeInterface, operation: NativeOperation) -> str:
        name = f"{interface.cpp_name}Methods::{self.bundle.method_name(interface, operation)}"
        signature = self.signature(operation)
        return f"{name}, {signature}" if signature else name

    def signature(self, operation: NativeOperation) -> str:
        signature = f"{self.spelling.qualified(operation.result)}({', '.join(self.spelling.qualified(argument.type) for argument in operation.arguments)})"
        return "" if signature == self.bundle.signature(operation, False) else signature

    # The parameters of a method in the class that stands for an object of Objective-C, whose base classes hide a type of the module with their name.
    def parameters(self, operation: NativeOperation) -> str:
        return ", ".join(f"{self.bundle.spelling.qualified(argument.type)} {name}" for name, argument in zip(self.bundle.cpp_parameters(operation), operation.arguments, strict=True))

    # The operations of an interface with the names of C++ and of Objective-C, with the inherited ones first.
    @staticmethod
    def operations(interface: NativeInterface, named: NativeInterface) -> tuple[tuple[NativeOperation, NativeOperation], ...]:
        return tuple(zip(NativeBundle.operations(interface), NativeBundle.operations(named), strict=True))
