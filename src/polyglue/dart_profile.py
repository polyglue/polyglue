import re
from collections.abc import Mapping
from dataclasses import replace
from functools import cached_property

from jinja2 import Environment

from polyglue.dart_implementations import DartImplementations
from polyglue.dart_library import DartLibrary
from polyglue.dart_names import DartNames
from polyglue.dart_type_names import SHARED_TYPES, SUPPORT_TYPES, DartTypeNames
from polyglue.external_target import ExternalTarget
from polyglue.instance_naming import InstanceNaming
from polyglue.name_words import NAME_WORDS
from polyglue.native_defaults import DART_ARRAY_TYPES, dart_default
from polyglue.native_field import NativeField
from polyglue.native_interface import NativeInterface
from polyglue.native_operation import NativeOperation
from polyglue.native_plan import NativePlan
from polyglue.native_record import NativeRecord
from polyglue.native_type import NativeType
from polyglue.output_files import add_output_file
from polyglue.semantic_error import SemanticError
from polyglue.source_span import SourceSpan

# Two IDL types share each Dart type, and each IDL type has a codec of its own.
TEMPORAL_TYPES = {"date": "DateTime", "time": "Duration", "timestamp": "DateTime", "duration": "Duration"}
NUMBER_CODECS = {f"{prefix}int{width}_t": f"{prefix}int{width}" for prefix in ("", "u") for width in (8, 16, 32, 64)}
VIEW_CODECS = {"view": "view", "mutable": "mutableView", "reference": "data"}


# The Dart package of a module. Each file holds one type with its codec and its proxy, and the entry of the package exports only the type.
class DartProfile:
    def __init__(
        self,
        plan: NativePlan,
        span: SourceSpan,
        *,
        package: str | None = None,
        imports: "Mapping[tuple[str, ...], DartProfile] | None" = None,
        dependencies: Mapping[str, str] | None = None,
        support: str = "../support/dart",
        version: str | None = None,
        integer_profile: str = "portable",
        implementations: DartImplementations | None = None,
        implementations_path: str = "",
    ) -> None:
        # Dart has no generic records, so each concrete instance is named after its C name, such as BoxInt32 for Box<int32>.
        self.plan = DartTypeNames.plan(InstanceNaming.plan(plan))
        self.files = plan.files
        self.package = package or plan.namespace.replace("::", "_")
        self.span = span
        self.imports = dict(imports or {})
        self.dependencies = dict(sorted((dependencies or {}).items()))
        self.support = support
        self.version = version
        # The native profile maps signed int64 to int for a package that never runs on the web, where int has only 53 exact bits.
        self.native_int64 = integer_profile == "native"
        # The app library that defines the classes the IDL names, and the folder of its package relative to the generated package.
        self.implementations = implementations
        self.implementations_path = implementations_path
        # The external types whose Dart mapping names a host type and adapter, which the public API uses in place of the representation.
        self.adapters = plan.adapters
        self.members = self.plan.enum_member_names
        self.validate_names()

    # Dart cannot implement a derived interface without its bases, and a member hides every type of the same name inside its class.
    def validate_names(self) -> None:
        plan = self.plan
        names = DartNames(lambda name: plan.place(name, self.span))
        types = [declared.cpp_name for declared in (*(record.type for record in plan.records), *(definition.type for definition in plan.enums), *plan.interfaces, *plan.aliases)]
        names.types(types, [(self.case_name(record, case), f"{record.type.cpp_name}.{case.cpp_name}") for record in plan.records if record.type.variant for case in record.fields])
        names.constants([constant.cpp_name for constant in plan.constants], {self.service_name(interface) for interface in self.services})

        for definition in plan.enums:
            names.members(definition.type.cpp_name, [member.cpp_name for member in definition.members], (), {"bits", "contains", "known", "withBits"} if definition.flags else {"index", "rawValue", "values"})

        for record in plan.records:
            if not record.type.variant:
                names.members(record.type.cpp_name, [field.cpp_name for field in record.fields], (self.type(field.type) for field in record.fields), {"props"})

        for interface in plan.interfaces:
            self.validate_operations(names, interface)

    def validate_operations(self, names: DartNames, interface: NativeInterface) -> None:
        operations = (*interface.operations, *interface.statics)

        for operation in operations:
            owner = interface.cpp_name if interface.callback else f"{interface.cpp_name}.{operation.cpp_name}"
            names.parameters(owner, (argument.cpp_name for argument in operation.arguments))

        if interface.callback:
            return

        if interface.implementable_in("dart") and any(not ancestor.implementable_in("dart") for ancestor in interface.ancestors):
            raise SemanticError("NATIVE_UNSUPPORTED", f"Dart can implement {DartTypeNames.public(interface.cpp_name)} only when it can also implement every interface it inherits", self.plan.place(interface.cpp_name, self.span))

        inherited = [operation for ancestor in interface.ancestors for operation in ancestor.operations]
        written = [self.type(native_type) for operation in (*operations, *inherited) for native_type in (operation.result, *(argument.type for argument in operation.arguments))]
        reserved = {"cast", "interfaceCodec"} if self.inherits_foreign(interface) else set()
        members = [operation.cpp_name for operation in operations]
        names.members(interface.cpp_name, members, written, reserved)
        # Dart spells a constant like an operation, so the two cannot share a name.
        names.members(interface.cpp_name, [constant.cpp_name for constant in interface.constants], written, reserved | set(members) | {operation.cpp_name for operation in inherited})

    def render(self, environment: Environment) -> dict[str, bytes]:
        environment.globals["plan"] = self.plan
        environment.filters.update(codec=self.codec, initializer=self.initializer, parameter=self.parameter)
        plan = self.plan
        files = {"dart/pubspec.yaml": environment.get_template("dart/pubspec.yaml.jinja").render(profile=self).encode("utf-8")}

        # An export names the public types of a file that also holds a codec or a proxy.
        exports: list[tuple[str, str]] = []

        modules = tuple(profile.package for profile in self.imports.values())

        def write(path: str, templates: tuple[str, ...], shown: tuple[str, ...] = (), **context: object) -> None:
            code = "\n".join(environment.get_template(f"dart/{template}.dart.jinja").render(profile=self, **context) for template in templates)
            add_output_file(files, f"dart/lib/{path}", DartLibrary(path, code, self.sources, modules).render(), self.span)

            if path != self.module_file:
                exports.append((path, ", ".join(sorted(DartTypeNames.public(name) for name in shown))))

        if plan.constants:
            write(self.file("constants"), ("constants",))

        for definition in plan.enums:
            name = definition.type.cpp_name

            if definition.flags:
                write(self.file(name), ("flags",), definition=definition)
            else:
                write(self.file(name), ("enum", "internal/enum"), (name,), definition=definition)

        for record in plan.records:
            name = record.type.cpp_name
            template = "variant" if record.type.variant else "record"
            cases = tuple(self.case_name(record, case) for case in record.fields if record.type.variant)
            write(self.file(name), (template, f"internal/{template}"), (name, *cases), record=record)

        for alias in plan.aliases:
            write(self.file(alias.cpp_name), ("alias",), alias=alias)

        for interface in plan.interfaces:
            name = interface.cpp_name

            if interface.callback:
                write(self.file(name), ("callback", "internal/callback"), (name,), interface=interface)
            elif interface.constant_group:
                write(self.file(name), ("interface",), interface=interface)
            else:
                service = (self.service_name(interface),) if interface in self.services else ()
                write(self.file(name), ("interface", "internal/interface"), (name, *service), interface=interface)

        linked = any(not interface.constant_group for interface in plan.interfaces)

        # An external type is a class of the app, so its codec has no file of a type to live in.
        if linked or self.externals:
            write(self.module_file, ("internal/module",), offered=[interface for interface in plan.interfaces if interface.implementation], linked=linked, externals=self.externals)

        entry = environment.get_template("dart/package.dart.jinja").render(profile=self, exports=sorted(exports))
        add_output_file(files, f"dart/lib/{self.package}.dart", entry, self.span)
        return files

    # The library of a type of the module below lib. A name that Dart or the support also has carries a mark, which no file has.
    def file(self, name: str, folder: str = "src") -> str:
        return f"{folder}/{self.files.stem(NAME_WORDS.resolve(DartTypeNames.public(name), 'snake_case'))}.dart"

    @property
    def module_file(self) -> str:
        return self.file(f"{self.package}_module", "src/internal")

    # The library of every name a generated file can use: the types of the module with their codecs and proxies, those of the modules it imports and the types and adapters of the app.
    @cached_property
    def sources(self) -> dict[str, str]:
        sources = {}

        for profile in self.imports.values():
            sources |= {name: uri if ":" in uri else f"package:{profile.package}/{uri}" for name, uri in profile.declared.items() if name != "module"}

        for mapping in self.adapters.values():
            assert mapping.type is not None and mapping.adapter is not None
            sources |= DartProfile.referenced(mapping.type, mapping.references)
            sources |= DartProfile.referenced(mapping.adapter.type, mapping.adapter.references)

        sources |= self.declared

        if self.implementations is not None:
            sources |= {interface.implementation: self.implementations.library for interface in self.plan.interfaces if interface.implementation}

        return sources

    # A type of the app is written like in its descriptor, and its libraries come with it in the order of its names.
    @staticmethod
    def referenced(written: str, references: tuple[str, ...]) -> dict[str, str]:
        names = re.findall(r"[A-Za-z_]\w*", written)
        return {name: references[min(index, len(references) - 1)] for index, name in enumerate(names)} if references else {}

    @cached_property
    def declared(self) -> dict[str, str]:
        plan = self.plan
        names = {"module": self.module_file}

        for native_type in (*(definition.type for definition in plan.enums), *(record.type for record in plan.records), *plan.interfaces):
            name = native_type.cpp_name
            names |= dict.fromkeys((name, DartTypeNames.codec(name), DartTypeNames.proxy(name)), self.file(name))

        for name in self.externals:
            names[DartTypeNames.codec(name)] = self.module_file

        for record in plan.records:
            names |= {self.case_name(record, case): self.file(record.type.cpp_name) for case in record.fields if record.type.variant}

        return names | {alias.cpp_name: self.file(alias.cpp_name) for alias in plan.aliases}

    # The representation of each external type the module converts, by the name of the type.
    @cached_property
    def externals(self) -> dict[str, tuple[ExternalTarget, NativeType]]:
        return {native_type.external[-1]: (self.adapters[native_type.external], replace(native_type, external=())) for native_type in self.plan.named_types if native_type.external in self.adapters}

    # A variant case is a final class named after its variant and case, because Dart has no nested classes.
    @staticmethod
    def case_name(variant: NativeRecord, case: NativeField) -> str:
        return f"{DartTypeNames.public(variant.type.cpp_name)}{case.cpp_name}"

    @staticmethod
    def module_of(interface: NativeInterface) -> str:
        return interface.identity.rsplit(".", 1)[0]

    # An interface that inherits a base of another module, which does not know it. Dart implements it as a mixin class that names its own interface, and a reference received from that module casts down through it.
    @staticmethod
    def inherits_foreign(interface: NativeInterface) -> bool:
        return any(DartProfile.module_of(ancestor) != DartProfile.module_of(interface) for ancestor in interface.ancestors)

    # The interfaces of the module derived from an interface, deepest first, so an object becomes the most derived one it has.
    def derived(self, interface: NativeInterface) -> list[NativeInterface]:
        derived = [other for other in self.plan.interfaces if any(ancestor.c_name == interface.c_name for ancestor in other.ancestors)]
        return sorted(derived, key=lambda other: (-len(other.ancestors), other.cpp_name))

    # The interfaces that have a service slot in the process.
    @property
    def services(self) -> list[NativeInterface]:
        return [interface for interface in self.plan.interfaces if not interface.callback and not interface.pure_static]

    # The constant that names the slot of an interface, which the package exports beside its types.
    @staticmethod
    def service_name(interface: NativeInterface) -> str:
        return f"{NAME_WORDS.resolve(DartTypeNames.public(interface.cpp_name), 'camelCase')}Service"

    @staticmethod
    def codec_name(name: str) -> str:
        return DartTypeNames.codec(name)

    @staticmethod
    def proxy_name(name: str) -> str:
        return DartTypeNames.proxy(name)

    @staticmethod
    def public_name(name: str) -> str:
        return DartTypeNames.public(name)

    # The parameters of a function that calls a callback. They cannot hide what the call itself uses.
    @staticmethod
    def closure_parameters(operation: NativeOperation) -> list[str]:
        return [f"{argument.cpp_name}Value" if argument.cpp_name in {"call", "start", "ticket"} else argument.cpp_name for argument in operation.arguments]

    def returned(self, operation: NativeOperation) -> str:
        result = self.type(operation.result)
        return f"Future<{result}>" if operation.async_prefix else result

    def parameters(self, operation: NativeOperation) -> str:
        return ", ".join(f"{self.type(argument.type)} {argument.cpp_name}" for argument in operation.arguments)

    def signature(self, operation: NativeOperation) -> str:
        return f"{self.returned(operation)} {operation.cpp_name}({self.parameters(operation)})"

    # The types of the support that the package does not export, because a type of the module has the name.
    @property
    def hidden(self) -> list[str]:
        return sorted(name for name in SUPPORT_TYPES if DartTypeNames.marked(name) in self.declared and name in SHARED_TYPES)

    def native_int(self, native_type: NativeType) -> bool:
        return self.native_int64 and native_type.c_name == "int64_t"

    def default(self, field: NativeField) -> str:
        return dart_default(field, self.members, self.native_int64)

    # Dart evaluates numbers, text, enum and flags members, lists of them and a Duration at compile time, but no BigInt, DateTime or typed list.
    def constant(self, field: NativeField) -> bool:
        native_type = field.type.optional_payload or field.type

        if field.default is None or field.default.payload is None:
            return True

        if native_type.array_element is not None and native_type.identity[0] != "list":
            return False

        element = native_type.array_element or native_type.list_element or native_type
        return element.temporal in {"", "duration", "time"} and element.value_kind != "POLYGLUE_VALUE_BYTES" and (element.c_name not in {"int64_t", "uint64_t"} or self.native_int(element))

    # The fields whose default a constructor computes, which makes it one that is not constant.
    def computed(self, record: NativeRecord) -> list[NativeField]:
        return [field for field in record.fields if not self.constant(field)]

    # A constant parameter takes its default as it is, and any other default fills in for an argument that is missing. An optional field needs to tell null from a missing argument.
    def parameter(self, field: NativeField) -> str:
        name = field.cpp_name

        if self.constant(field):
            written = f" = {'const ' if self.constructed(field) else ''}{self.default(field)}" if field.default is not None and field.default.payload is not None else ""
            return f"this.{name}{written}"

        return f"FieldValue<{self.type(field.type)}>? {name}" if field.type.optional_payload is not None else f"{self.type(field.type)}? {name}"

    # Whether a default is an object that a constant context has to say it creates.
    def constructed(self, field: NativeField) -> bool:
        native_type = field.type.optional_payload or field.type
        return bool(native_type.temporal) and self.default(field) != "Duration.zero" or native_type.identity[0] == "list"

    def initializer(self, field: NativeField) -> str:
        name = field.cpp_name
        return f"{name} = FieldValue.resolve({name}, {self.default(field)})" if field.type.optional_payload is not None else f"{name} = {name} ?? {self.default(field)}"

    # A public constant that Dart cannot evaluate at compile time is final over a value nobody can change.
    def constant_value(self, constant: NativeField) -> tuple[str, str]:
        value = self.default(constant)
        native_type = constant.type.optional_payload or constant.type

        if self.constant(constant):
            return "const", value

        if native_type.identity[0] in {"list", "array"} and self.type(native_type).startswith("List<"):
            return "final", f"List.unmodifiable({value})"

        return "final", f"{value}.asUnmodifiableView()" if native_type.array_element is not None or native_type.value_kind == "POLYGLUE_VALUE_BYTES" else value

    # The Dart type of a value.
    def type(self, native_type: NativeType) -> str:
        if native_type.external in self.adapters:
            return self.host_type(self.adapters[native_type.external])

        if native_type.optional_payload is not None:
            return f"{self.type(native_type.optional_payload)}?"

        if native_type.stream_element is not None:
            return f"Stream<{self.type(native_type.stream_element)}>"

        # A view borrows the storage of a DataRef for the call, and a DataRef owns shared bytes.
        if native_type.buffer:
            return "PolyGlueData"

        if native_type.weak_target is not None:
            return f"PolyGlueWeakRef<{self.type(native_type.weak_target)}>"

        if native_type.result_arguments:
            success, failure = native_type.result_arguments
            return f"VoidResult<{self.type(failure)}>" if success.c_name == "void" else f"Result<{self.type(success)}, {self.type(failure)}>"

        if native_type.map_value is not None and native_type.set_key is not None:
            return f"Map<{self.type(native_type.set_key)}, {self.type(native_type.map_value)}>"

        if native_type.set_key is not None:
            return f"Set<{self.type(native_type.set_key)}>"

        if native_type.array_element is not None and native_type.identity[0] != "list":
            return "Int64List" if self.native_int(native_type.array_element) else DART_ARRAY_TYPES[native_type.identity[1]]

        element = native_type.record_element or native_type.array_element or native_type.list_element

        if element is not None:
            return f"List<{self.type(element)}>"

        return self.plain_type(native_type)

    # A type without parts.
    def plain_type(self, native_type: NativeType) -> str:
        if native_type.boolean:
            return "bool"

        if native_type.float_width:
            return "double"

        if native_type.temporal:
            return TEMPORAL_TYPES[native_type.temporal]

        if native_type.uuid:
            return "String"

        if native_type.value_kind:
            return "String" if native_type.value_kind == "POLYGLUE_VALUE_UTF8" else "Uint8List"

        if native_type.record or native_type.nominal or native_type.interface:
            return native_type.cpp_name

        if native_type.c_name == "void":
            return "void"

        return "BigInt" if native_type.c_name.endswith("64_t") and not self.native_int(native_type) else "int"

    @staticmethod
    def host_type(mapping: ExternalTarget) -> str:
        assert mapping.type is not None
        return mapping.type

    # The expression of the codec that converts a value.
    def codec(self, native_type: NativeType) -> str:
        if native_type.external in self.adapters:
            return f"{DartTypeNames.codec(native_type.external[-1])}()"

        if native_type.optional_payload is not None:
            return f"OptionalCodec({self.codec(native_type.optional_payload)})"

        if native_type.stream_element is not None:
            return f"StreamCodec({self.codec(native_type.stream_element)})"

        if native_type.buffer:
            return f"Codecs.{VIEW_CODECS[native_type.buffer]}"

        if native_type.weak_target is not None:
            return f"WeakRefCodec({self.codec(native_type.weak_target)})"

        if native_type.result_arguments:
            success, failure = native_type.result_arguments
            return f"VoidResultCodec({self.codec(failure)})" if success.c_name == "void" else f"ResultCodec({self.codec(success)}, {self.codec(failure)})"

        if native_type.map_value is not None and native_type.set_key is not None:
            return f"MapCodec({self.codec(native_type.set_key)}, {self.codec(native_type.map_value)})"

        if native_type.set_key is not None:
            return f"SetCodec({self.codec(native_type.set_key)})"

        element = native_type.record_element or native_type.array_element or native_type.list_element

        # An array of numbers is a typed list, which crosses as one block.
        if native_type.array_element is not None and not self.type(native_type).startswith("List<"):
            return "Codecs.wordArray" if self.native_int(native_type.array_element) else f"Codecs.{native_type.identity[1]}Array"

        return f"ListCodec({self.codec(element)})" if element is not None else self.plain_codec(native_type)

    def plain_codec(self, native_type: NativeType) -> str:
        if native_type.nominal == "flags":
            return f"FlagsCodec({native_type.cpp_name}.new)"

        if native_type.record or native_type.nominal or native_type.interface:
            return f"{DartTypeNames.codec(native_type.cpp_name)}()"

        if native_type.boolean:
            return "Codecs.boolean"

        if native_type.float_width:
            return f"Codecs.float{native_type.float_width}"

        if native_type.temporal:
            return f"Codecs.{native_type.temporal}"

        if native_type.uuid:
            return "Codecs.uuid"

        if native_type.value_kind:
            return "Codecs.text" if native_type.value_kind == "POLYGLUE_VALUE_UTF8" else "Codecs.bytes"

        if native_type.c_name == "void":
            return "Codecs.nothing"

        return "Codecs.word" if self.native_int(native_type) else f"Codecs.{NUMBER_CODECS[native_type.c_name]}"
