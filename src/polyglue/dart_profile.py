from collections.abc import Iterable, Mapping
from dataclasses import replace
from importlib.metadata import version as metadata_version

from jinja2 import Environment

from polyglue.dart_implementations import DartImplementations
from polyglue.instance_naming import InstanceNaming
from polyglue.native_contract import contract_words
from polyglue.native_defaults import DART_ARRAY_TYPES, dart_default
from polyglue.native_field import NativeField
from polyglue.native_interface import NativeInterface
from polyglue.native_names import camel_from_snake, module_file_stem
from polyglue.native_operation import NativeOperation
from polyglue.native_plan import NativePlan
from polyglue.native_record import NativeRecord
from polyglue.native_type import NativeType
from polyglue.output_files import add_output_file
from polyglue.packed_list_layout import PackedListLayout
from polyglue.semantic_error import SemanticError
from polyglue.source_span import SourceSpan

TEMPORAL_TYPES = {"date": ("PolyGlueDate", "polyglue_date"), "timestamp": ("PolyGlueTimestamp", "polyglue_timestamp"), "duration": ("PolyGlueDuration", "polyglue_duration")}
# The support files whose Web versions replace the native ones.
WEB_SUPPORT = {"cancellation": "web_cancellation", "polyglue_data": "web_data", "polyglue_weak_ref": "web_weak_ref"}

TYPES = {f"{prefix}int{width}_t": (width, signed) for prefix, signed in (("", "true"), ("u", "false")) for width in (8, 16, 32, 64)}
RESERVED_TYPES = {
    "BigInt",
    "DartAttachment",
    "DartBridge",
    "DartByteValues",
    "DynamicLibrary",
    "Function",
    "Future",
    "List",
    "Map",
    "MapEntry",
    "Native",
    "Object",
    "Pointer",
    "RecordListCodec",
    "PolyGlue",
    "PolyGlueDate",
    "PolyGlueDuration",
    "PolyGlueError",
    "PolyGlueErrorDetails",
    "PolyGlueStatus",
    "PolyGlueTimestamp",
    "PolyGlueUuid",
    "ProviderOwner",
    "Result",
    "ServiceRegistry",
    "Set",
    "Stream",
    "String",
    "Type",
    "Uint64",
    "VoidResult",
} | {name for name in DART_ARRAY_TYPES.values() if name.endswith("List")}
DART_KEYWORDS = {
    "abstract",
    "as",
    "assert",
    "async",
    "await",
    "base",
    "break",
    "case",
    "catch",
    "class",
    "const",
    "continue",
    "covariant",
    "default",
    "deferred",
    "do",
    "dynamic",
    "else",
    "enum",
    "export",
    "extends",
    "extension",
    "external",
    "factory",
    "false",
    "final",
    "finally",
    "for",
    "get",
    "if",
    "implements",
    "import",
    "in",
    "interface",
    "is",
    "late",
    "library",
    "mixin",
    "new",
    "null",
    "on",
    "operator",
    "part",
    "required",
    "rethrow",
    "return",
    "sealed",
    "set",
    "static",
    "super",
    "switch",
    "this",
    "throw",
    "true",
    "try",
    "typedef",
    "var",
    "void",
    "when",
    "while",
    "with",
    "yield",
}
RESERVED_MEMBERS = {
    "assert",
    "async",
    "await",
    "covariant",
    "dynamic",
    "external",
    "factory",
    "get",
    "hashCode",
    "in",
    "is",
    "late",
    "nativeOwner",
    "noSuchMethod",
    "null",
    "operator",
    "polyglueArray",
    "polyglueFields",
    "polyglueList",
    "polygluePayload",
    "polyglueValue",
    "required",
    "rethrow",
    "runtimeType",
    "set",
    "toString",
    "with",
    "yield",
}


class DartProfile:
    def __init__(
        self,
        plan: NativePlan,
        span: SourceSpan,
        *,
        package: str | None = None,
        imports: "Mapping[tuple[str, ...], DartProfile] | None" = None,
        header: str | None = None,
        dependencies: Mapping[str, str] | None = None,
        support: str = "../dart-support",
        owns_support: bool = True,
        scripts: Mapping[str, str] | None = None,
        version: str | None = None,
        integer_profile: str = "portable",
        web: bool = False,
        implementations: DartImplementations | None = None,
        implementations_path: str = "",
    ) -> None:
        # Dart has no generic records, so each concrete instance is named after its C name, such as BoxInt32 for Box<int32>.
        plan = InstanceNaming.plan(plan)
        self.package = package or plan.namespace.replace("::", "_")
        self.span = span
        self.imports = dict(imports or {})
        self.header = header or f'"{module_file_stem(plan.module)}.h"'
        self.dependencies = dict(sorted((dependencies or {}).items()))
        self.support = support
        self.version = version
        # The native profile maps signed int64 to int for a package that never runs on the web, where int has only 53 exact bits.
        self.native_int64 = integer_profile == "native"
        self.web = web
        # The app library that defines the classes the IDL names, and the folder of its package relative to the generated package.
        self.implementations = implementations
        self.implementations_path = implementations_path
        # The external types whose Dart mapping names a host type and adapter, which the public API uses in place of the representation.
        self.adapters = plan.adapters
        # The module that owns the support package publishes it, and every other Dart module of the invocation depends on that same package.
        self.owns_support = owns_support
        # The generated JavaScript module of each Dart Web module the support package serves, by module name, which Dart Web imports when the app loads.
        self.scripts = dict(sorted((scripts or {}).items()))
        self.contract_entry = f"polyglue_dart_check_contract_{'_'.join(plan.module)}"
        self.glue = DartProfile.merge(plan, self.imports)
        self.contracts = {profile.contract_entry: profile.contract for profile in self.imports.values()} | {self.contract_entry: contract_words(plan)}
        self.external = {native_type.interface or native_type.c_name: self.imports[item.module].package for item in plan.imports for native_type in item.types}
        self.layout = PackedListLayout(self.glue, span, "DART")
        self.contract = contract_words(plan)
        cases = [DartProfile.case_name(record, case) for record in plan.records if record.type.variant for case in record.fields]
        names = {record.type.cpp_name for record in plan.records} | {interface.cpp_name for interface in plan.interfaces} | {definition.type.cpp_name for definition in plan.enums}
        clashing = sorted({case for case in cases if cases.count(case) > 1 or case in names})

        if clashing:
            raise SemanticError("DART_NAME_COLLISION", f"The Dart variant case class collides with another name: {clashing[0]}", span)

        names |= set(cases) | {alias.cpp_name for alias in plan.aliases}
        members = {field.cpp_name for record in plan.records for field in record.fields} | {operation.cpp_name for interface in plan.interfaces for operation in interface.operations}
        self.uses_field_value = any(self.wraps_default(field) for record in plan.records for field in record.fields)
        reserved = RESERVED_TYPES | {"FieldValue"} if self.uses_field_value else RESERVED_TYPES

        if names & reserved:
            raise SemanticError("DART_NAME_COLLISION", f"Dart bindings reserve the type name: {min(names & reserved)}", span)

        if members & RESERVED_MEMBERS:
            raise SemanticError("DART_NAME_COLLISION", f"Dart bindings reserve the member name: {min(members & RESERVED_MEMBERS)}", span)

        # A reference to an interface Dart only calls has release(), so its own operations cannot take that name.
        released = sorted(interface.cpp_name for interface in plan.interfaces if DartProfile.call_only(interface) and any(operation.cpp_name == "release" for operation in interface.operations))

        if released:
            raise SemanticError("DART_NAME_COLLISION", f"Dart references reserve release, which {released[0]} declares as an operation", span)

        imported_interfaces = {name: interface for dependency in self.imports.values() for name, interface in dependency.interfaces.items()}
        imported_records = {name: record for dependency in self.imports.values() for name, record in dependency.records.items()}
        self.interfaces = imported_interfaces | {interface.c_name: interface for interface in plan.interfaces if not interface.statics_of}
        self.local = [interface for interface in plan.interfaces if not interface.statics_of and not interface.callback]
        self.records = imported_records | {record.type.c_name: record for record in plan.records}

        for interface in plan.interfaces:
            self.validate_inheritance(interface, span)

        constants = [DartProfile.constant_name(constant) for constant in plan.constants]
        reserved_constants = sorted(set(constants) & DART_KEYWORDS)

        if reserved_constants:
            raise SemanticError("DART_NAME_COLLISION", f"Dart reserves the constant name: {reserved_constants[0]}", span)

    # A Dart class that implements a derived interface also implements its bases, so a base Dart only calls cannot have a derived interface Dart implements.
    def validate_inheritance(self, interface: NativeInterface, span: SourceSpan) -> None:
        if not interface.ancestors:
            return

        if interface.implementable_in("dart") and any(self.call_only(ancestor) for ancestor in interface.ancestors):
            raise SemanticError("NATIVE_UNSUPPORTED", f"Dart can implement {interface.cpp_name} only when it can also implement every interface it inherits", span)

    def render(self, environment: Environment, plan: NativePlan) -> dict[str, bytes]:
        plan = InstanceNaming.plan(plan)
        # The adapters of one hierarchy name the host-facing types of the renamed plan.
        self.local = [interface for interface in plan.interfaces if not interface.statics_of and not interface.callback]
        environment.filters["dart_default"] = self.default
        members = plan.enum_member_names
        paths = {"bindings.cpp": f"{module_file_stem(plan.module)}-dart.cpp", "pubspec.yaml": "dart/pubspec.yaml", "barrel.dart": f"dart/lib/{self.package}.dart", "bindings.dart": "dart/lib/src/service_registry.dart"}
        files = {path: environment.get_template(f"dart/{template}.jinja").render(profile=self, plan=plan, web_support=WEB_SUPPORT).encode("utf-8") for template, path in paths.items()}

        if self.owns_support:
            files["dart-support/pubspec.yaml"] = environment.get_template("dart/support-pubspec.yaml.jinja").render(version=metadata_version("polyglue")).encode("utf-8")
        record_template = environment.get_template("dart/record.dart.jinja")
        variant_template = environment.get_template("dart/variant.dart.jinja")
        interface_template = environment.get_template("dart/interface.dart.jinja")
        adapter_template = environment.get_template("dart/adapter.dart.jinja")
        callback_template = environment.get_template("dart/callback.dart.jinja")
        callback_adapter_template = environment.get_template("dart/callback-adapter.dart.jinja")

        if plan.constants:
            add_output_file(files, "dart/lib/src/constants.dart", environment.get_template("dart/constants.dart.jinja").render(plan=plan, profile=self, members=members), self.span)

        for definition in plan.enums:
            template = environment.get_template("dart/flags.dart.jinja" if definition.flags else "dart/enum.dart.jinja")
            add_output_file(files, f"dart/lib/src/{definition.type.c_name}.dart", template.render(definition=definition), self.span)

        for record in plan.records:
            template = variant_template if record.type.variant else record_template
            add_output_file(files, f"dart/lib/src/{record.type.c_name}.dart", template.render(record=record, profile=self, members=members), self.span)

        for alias in plan.aliases:
            add_output_file(files, f"dart/lib/src/{alias.c_name}.dart", environment.get_template("dart/alias.dart.jinja").render(alias=alias, profile=self), self.span)

        for interface in plan.interfaces:
            declaration = callback_template if interface.callback else interface_template
            adapter = callback_adapter_template if interface.callback else adapter_template
            add_output_file(files, f"dart/lib/src/{interface.c_name}.dart", declaration.render(interface=interface, profile=self, plan=plan), self.span)
            add_output_file(files, f"dart/lib/src/{interface.c_name}_adapter.dart", adapter.render(interface=interface, profile=self, plan=plan, library=self.adapter_library(interface)), self.span)

        return files

    # The glue of an importing module carries its own codecs for the composite values of its dependencies, so it sees the layouts of every dependency before its own. C names carry their module prefix, so only a dependency reached twice repeats a layout.
    @staticmethod
    def merge(plan: NativePlan, imports: "Mapping[tuple[str, ...], DartProfile]") -> NativePlan:
        layouts: dict[str, NativeRecord | NativeType] = {}
        results: dict[str, NativeType] = {}

        for profile in imports.values():
            for layout in profile.glue.value_layouts:
                layouts.setdefault(layout.type.c_name if isinstance(layout, NativeRecord) else layout.c_name, layout)

            for result in profile.glue.results:
                results.setdefault(result.c_name, result)

        return replace(plan, value_layouts=(*layouts.values(), *plan.value_layouts), results=(*results.values(), *plan.results))

    # A declaration of another module lives in that module's package, so its library is imported through the package name.
    def source(self, name: str, suffix: str = "") -> str:
        package = self.external.get(name)
        return f"{name}{suffix}.dart" if package is None else f"package:{package}/src/{name}{suffix}.dart"

    # A variant case is a final class named after its variant and case, because Dart has no nested classes.
    @staticmethod
    def case_name(variant: NativeRecord, case: NativeField) -> str:
        return f"{variant.type.cpp_name}{case.cpp_name}"

    # The lists that cross as one packed byte value, with each element through its word codec.
    @staticmethod
    def record_lists(plan: NativePlan) -> list[NativeType]:
        return [layout for layout in plan.value_layouts if isinstance(layout, NativeType) and layout.record_element is not None]

    # The sets and maps, which cross as the packed list of their keys or entries.
    @staticmethod
    def keyed(plan: NativePlan) -> list[NativeType]:
        return [layout for layout in plan.value_layouts if isinstance(layout, NativeType) and layout.set_key is not None]

    # The native glue reads packed lists of text, bytes, records, keys or entries through list views that keep them alive for the call.
    @staticmethod
    def packed_lists(plan: NativePlan) -> bool:
        return bool(plan.lists) or bool(DartProfile.record_lists(plan)) or bool(DartProfile.keyed(plan))

    # A type and the types it holds as an optional payload, a collection element or a stream item, but not the fields of its records.
    @staticmethod
    def nested_types(native_type: NativeType) -> list[NativeType]:
        inner = [item for item in (native_type.optional_payload, native_type.record_element, native_type.array_element, native_type.list_element, native_type.set_key, native_type.map_value, native_type.stream_element, native_type.weak_target, *native_type.result_arguments) if item is not None]
        return [native_type, *(nested for item in inner for nested in DartProfile.nested_types(item))]

    # Reads the stream source a call result carries in its words. Each item is decoded like a call result, so Dart owns the references it holds.
    def read_stream(self, native_type: NativeType, words: str, bridge: str) -> str:
        element = native_type.stream_element
        assert element is not None
        decode = self.decode(element, "item", 0, "itemValues", f"PolyGlueExchange.caller({bridge})")
        return f"{bridge}.readStream({words}, 'polyglue_dart_take_{native_type.stream}', (item, itemValues) => {decode})"

    # The support files of the date and time wrappers a declaration names.
    @staticmethod
    def type_imports(types: Iterable[NativeType]) -> list[str]:
        nested = [item for native_type in types for item in DartProfile.nested_types(native_type)]
        return sorted(
            {TEMPORAL_TYPES[item.temporal][1] for item in nested if item.temporal}
            | {"polyglue_uuid" for item in nested if item.uuid}
            | {"cancellation" for item in nested if item.cancellation}
            | {"polyglue_data" for item in nested if item.buffer}
            | {"polyglue_weak_ref" for item in nested if item.weak_target is not None}
        )

    # The date and time wrappers the package exports, because a declaration of the module names them.
    def exported_types(self, plan: NativePlan) -> list[str]:
        fields = [field.type for record in plan.records for field in record.fields]
        operations = [native_type for interface in plan.interfaces for native_type in DartProfile.operation_types(interface)]
        return DartProfile.type_imports([*fields, *operations, *(constant.type for constant in plan.constants)])

    # The support files a file that converts values needs: the date and time wrappers and the packed list codec.
    @staticmethod
    def support_imports(types: Iterable[NativeType]) -> list[str]:
        nested = [item for native_type in types for item in DartProfile.nested_types(native_type)]
        lists = ["record_list_codec"] if any(item.record_element is not None or item.set_key is not None for item in nested) else []
        return sorted(DartProfile.type_imports(nested) + lists)

    # The packed list codec of a list, which encodes and decodes each element through the element's own word codec.
    def record_list_codec(self, native_type: NativeType, invalid: str, exchange: str) -> str:
        element = native_type.record_element
        assert element is not None
        slots = ", ".join(str(slot) for slot in self.layout.element_slots(element))
        write = self.encode(element, "polyglueItem", "polyglueWords", 0, "polyglueValues", invalid, exchange)
        read = self.decode(element, "polyglueWords", 0, "polyglueValues", exchange)
        return f"RecordListCodec<{self.type(element)}>({self.layout.width(element)}, const [{slots}], (polyglueItem, polyglueWords, polyglueValues) {{ {write} }}, (polyglueWords, polyglueValues) => {read})"

    # The packed codec of a set or a map: a set element is its key, and a map entry is its key followed by its value.
    def keyed_codec(self, native_type: NativeType, invalid: str, exchange: str) -> str:
        key = native_type.set_key
        value = native_type.map_value
        assert key is not None
        slots = ", ".join(str(slot) for slot in self.layout.entry_slots(native_type))
        width = self.layout.entry_width(native_type)

        if value is None:
            write = self.encode(key, "polyglueItem", "polyglueWords", 0, "polyglueValues", invalid, exchange)
            read = self.decode(key, "polyglueWords", 0, "polyglueValues", exchange)
            return f"RecordListCodec<{self.type(key)}>({width}, const [{slots}], (polyglueItem, polyglueWords, polyglueValues) {{ {write} }}, (polyglueWords, polyglueValues) => {read})"

        offset = self.layout.width(key)
        write = " ".join((self.encode(key, "polyglueItem.key", "polyglueWords", 0, "polyglueValues", invalid, exchange), self.encode(value, "polyglueItem.value", "polyglueWords", offset, "polyglueValues", invalid, exchange)))
        read_key = self.decode(key, "polyglueWords", 0, "polyglueValues", exchange)
        read_value = self.decode(value, "polyglueWords", offset, "polyglueValues", exchange)
        entry = f"MapEntry<{self.type(key)}, {self.type(value)}>"
        return f"RecordListCodec<{entry}>({width}, const [{slots}], (polyglueItem, polyglueWords, polyglueValues) {{ {write} }}, (polyglueWords, polyglueValues) => {entry}({read_key}, {read_value}))"

    # Dart names constants in camelCase (section 7.2).
    @staticmethod
    def constant_name(constant: NativeField) -> str:
        return camel_from_snake(constant.cpp_name.lower())

    # A public constant is const when Dart can evaluate it at compile time. Otherwise it is final over an unmodifiable value, so shared storage cannot change.
    def constant(self, constant: NativeField, members: dict[tuple[str, int], str]) -> tuple[str, str]:
        native_type = constant.type
        value = self.default(constant, members)
        element = native_type.array_element or native_type.list_element

        if element is None and (native_type.optional_payload or native_type).value_kind == "POLYGLUE_VALUE_BYTES":
            return "final", value if value == "null" else f"{value}.asUnmodifiableView()"

        if element is None:
            return ("const" if self.compile_time(native_type.optional_payload or native_type) else "final", value)

        element_type = self.type(element)

        if native_type.identity[0] == "list":
            if self.compile_time(element):
                return "const", value

            return "final", f"List<{element_type}>.unmodifiable({value})"

        array_type = self.type(native_type)
        items = value[value.index("(") + 1 : -1]
        return "final", f"List<{element_type}>.unmodifiable({items})" if array_type.startswith("List<") else f"{value}.asUnmodifiableView()"

    # Dart evaluates scalars, strings and enum and flags members at compile time, but not BigInt.
    def compile_time(self, native_type: NativeType) -> bool:
        return native_type.c_name not in {"int64_t", "uint64_t"} or self.native_int(native_type)

    def default(self, field: NativeField, members: dict[tuple[str, int], str]) -> str:
        return dart_default(field, members, self.native_int64)

    def native_int(self, native_type: NativeType) -> bool:
        return self.native_int64 and native_type.c_name == "int64_t"

    def constant_imports(self, plan: NativePlan) -> list[str]:
        return self.model_imports(constant.type for constant in plan.constants)

    def constants_use_typed_data(self, plan: NativePlan) -> bool:
        return any((constant.type.array_element is not None and not self.type(constant.type).startswith("List<")) or (constant.type.optional_payload or constant.type).value_kind == "POLYGLUE_VALUE_BYTES" for constant in plan.constants)

    @staticmethod
    def operation_types(interface: NativeInterface) -> list[NativeType]:
        operations = (*interface.operations, *interface.statics)
        returns = [native_type for operation in operations for native_type in (operation.result.result_arguments or (operation.result,))]
        return returns + [argument.type for operation in operations for argument in operation.arguments]

    # The interfaces whose references an interface's operations pass, directly or in their optionals, streams, lists and maps. The interfaces an adapter library declares itself are left out.
    def referenced_interfaces(self, interface: NativeInterface) -> list[NativeInterface]:
        payloads = (item for native_type in DartProfile.operation_types(interface) for item in DartProfile.nested_types(native_type))
        declared = {member.c_name for member in self.adapter_members(interface)}
        names = {payload.interface for payload in payloads if payload.interface and payload.interface not in declared}
        return [self.interfaces[name] for name in sorted(names)]

    # A callback adapter writes the types of its arguments, while a callback it returns is only adopted or transferred, so its type is not named there.
    def named_interfaces(self, callback: NativeInterface, referenced: list[NativeInterface]) -> list[NativeInterface]:
        written = {item.interface for argument in callback.operations[0].arguments for item in DartProfile.nested_types(argument.type)}
        return [other for other in referenced if not other.callback or other.c_name in written]

    # A derived interface's proxy and Dart implementation handle its own operations first, then each ancestor's from the direct base to the root, so one index names every operation the interface reaches.
    @staticmethod
    def operations(interface: NativeInterface) -> tuple[NativeOperation, ...]:
        return interface.operations + tuple(operation for ancestor in interface.ancestors for operation in ancestor.operations)

    # The provider entry of an inherited operation carries the derived interface's name, so the entries of one Dart implementation never clash with its base's.
    @staticmethod
    def provide_name(interface: NativeInterface, operation: NativeOperation) -> str:
        if operation in interface.operations:
            return camel_from_snake(f"provide_{operation.function}")

        return camel_from_snake(f"provide_{interface.c_name}_{operation.function}")

    # An inherited operation keeps the identity of the interface that declares it in its error details.
    @staticmethod
    def operation_label(interface: NativeInterface, operation: NativeOperation) -> str:
        declaring = next(owner for owner in (interface, *interface.ancestors) if operation in owner.operations)
        return f"{declaring.identity}.{operation.logical_name}"

    # The glue opens a scoped lease for every view an operation borrows.
    @staticmethod
    def uses_buffers(plan: NativePlan) -> bool:
        return any(argument.type.scoped_view for interface in plan.interfaces for operation in (*interface.operations, *interface.statics) for argument in operation.arguments)

    # A call-only hierarchy of one module shares one adapter library, the library of its topmost call-only ancestor in that module, whose other adapters are its parts. A call-only class of another module extends its base across libraries instead.
    def adapter_root(self, interface: NativeInterface) -> NativeInterface:
        root = interface

        for ancestor in interface.ancestors:
            if not (self.call_only(root) and self.call_only(ancestor)) or DartProfile.module_of(ancestor) != DartProfile.module_of(interface):
                break

            root = ancestor

        return root

    # The module that declares an interface, from its identity.
    @staticmethod
    def module_of(interface: NativeInterface) -> str:
        return interface.identity.rsplit(".", 1)[0]

    # An interface that inherits a base of another module. Dart implements it as a mixin class that binds as itself, so it keeps its derived view when the other module passes it, and a reference received from that module casts down through it.
    @staticmethod
    def inherits_foreign(interface: NativeInterface) -> bool:
        return any(DartProfile.module_of(ancestor) != DartProfile.module_of(interface) for ancestor in interface.ancestors)

    # The adapters that are parts of an interface's adapter library.
    def adapter_parts(self, interface: NativeInterface) -> list[NativeInterface]:
        return [other for other in self.local if other.c_name != interface.c_name and self.adapter_root(other).c_name == interface.c_name]

    # The support files of an adapter library: those its values need, and the weak reference when a call-only member is a weak target, whose weaken function the adapter declares.
    def adapter_support(self, interface: NativeInterface, weak_targets: set[str]) -> list[str]:
        names = set(DartProfile.support_imports(DartProfile.operation_types(self.adapter_library(interface))))
        weak = {"polyglue_weak_ref"} if any(member.c_name in weak_targets and self.call_only(member) for member in self.adapter_members(interface)) else set()
        return sorted(names | weak)

    def adapter_members(self, interface: NativeInterface) -> list[NativeInterface]:
        root = self.adapter_root(interface)
        return [root, *self.adapter_parts(root)]

    # The imports of an adapter library come from every operation its members declare or inherit, as if one interface declared them all.
    def adapter_library(self, interface: NativeInterface) -> NativeInterface:
        members = self.adapter_members(interface)
        operations = {operation.function: operation for member in members for operation in DartProfile.operations(member)}
        statics = tuple(operation for member in members for operation in member.statics)
        return replace(interface, operations=tuple(operations.values()), statics=statics)

    # The call-only interfaces derived from an interface, deepest first, so a received reference becomes the most derived interface its provider advertises.
    def adopted(self, interface: NativeInterface) -> list[NativeInterface]:
        derived = [other for other in self.local if self.call_only(other) and any(ancestor.c_name == interface.c_name for ancestor in other.ancestors)]
        return sorted(derived, key=lambda other: (-len(other.ancestors), other.cpp_name))

    # The adapter libraries that declare the reference helpers of referenced interfaces, once each, because one library declares a whole call-only hierarchy.
    def adapter_sources(self, referenced: list[NativeInterface]) -> list[str]:
        return list(dict.fromkeys(self.source(self.adapter_root(other).c_name, "_adapter") for other in referenced))

    # The libraries that declare the interfaces an interface's operations name. A call-only class lives in the adapter library of its hierarchy.
    def declaration_sources(self, interface: NativeInterface) -> list[str]:
        referenced = self.referenced_interfaces(interface)
        implementable = [self.source(other.c_name) for other in referenced if not self.call_only(other)]
        return implementable + self.adapter_sources([other for other in referenced if self.call_only(other)])

    # The interfaces Dart implements that derive from an interface, deepest first, so a Dart object passed as a base binds through the most derived interface it implements and every view reaches the other language.
    def bound(self, interface: NativeInterface) -> list[NativeInterface]:
        derived = [other for other in self.local if other.implementable_in("dart") and any(ancestor.c_name == interface.c_name for ancestor in other.ancestors)]
        return sorted(derived, key=lambda other: (-len(other.ancestors), other.cpp_name))

    # A call-only interface has no Dart implementation, and its adapter declares the type so only the generated proxy can extend it.
    @staticmethod
    def call_only(interface: NativeInterface) -> bool:
        return not interface.implementable_in("dart")

    # The adapter needs PolyGlueError and PolyGlueStatus when it dispatches to a Dart implementation or validates values.
    # A proxy only reads the text an operation returns, which needs no status, while every text it writes is checked.
    def uses_errors(self, interface: NativeInterface) -> bool:
        dispatches = interface.implementable_in("dart")
        checked = [native_type for operation in (*interface.operations, *interface.statics) for native_type in (*operation.result.result_arguments, *([] if operation.result.value_kind == "POLYGLUE_VALUE_UTF8" else [operation.result]), *(argument.type for argument in operation.arguments))]
        # A proxy reads an optional result through a checked presence word, while it writes an optional argument without one.
        returned = [native_type for operation in (*interface.operations, *interface.statics) for native_type in (operation.result.result_arguments or (operation.result,))]
        return dispatches or bool(DartProfile.result_imports(interface)) or any(native_type.optional_payload for native_type in returned) or DartProfile.checks_values(checked)

    # The adapter function behind a static operation, called from the static method on the interface type.
    @staticmethod
    def static_function(interface: NativeInterface, operation: NativeOperation) -> str:
        return f"polyglueStatic{interface.cpp_name}{operation.cpp_name[:1].upper()}{operation.cpp_name[1:]}"

    # A value that holds interface references or shared bytes crosses through an exchange that decides their ownership.
    @staticmethod
    def handles(native_type: NativeType) -> bool:
        return native_type.captures_owners

    # A call that passes interface references or shared bytes, directly or inside a value, keeps an exchange that decides their ownership.
    @staticmethod
    def exchanges(operation: NativeOperation) -> bool:
        return any(DartProfile.handles(item) for item in (operation.result, *(argument.type for argument in operation.arguments)))

    # A Dart implementation that receives a callback runs inside the exchange, which closes the callback when the implementation returns.
    @staticmethod
    def receives_callbacks(operation: NativeOperation) -> bool:
        return any(argument.type.callback for argument in operation.arguments)

    # A proxy call collects the Dart implementations it lends, so it can close them after the call.
    @staticmethod
    def lends(operation: NativeOperation) -> bool:
        return any(argument.type.captures_providers for argument in operation.arguments)

    # The adapter declares the reference helpers of a synchronous interface and passes references through an exchange.
    # The stream types a Dart implementation returns, which each get a native offer function that hands one item to the native stream.
    @staticmethod
    def produced_streams(plan: NativePlan) -> set[str]:
        return {operation.result.stream for interface in plan.interfaces if interface.implementable_in("dart") for operation in interface.operations if operation.result.stream_element is not None}

    @staticmethod
    def uses_exchange(interface: NativeInterface) -> bool:
        # The reference writer of every interface with instances takes the exchange, and so does its reader.
        return not interface.pure_static or any(DartProfile.exchanges(operation) for operation in (*interface.operations, *interface.statics))

    # A codec that reads or writes a call word itself needs the index operator of dart:ffi. Text, bytes, lists, records and references go through helpers, and a uuid is written by its own method but read by index.
    @staticmethod
    def indexes_words(native_type: NativeType, reading: bool) -> bool:
        if native_type.c_name == "void":
            return False

        if native_type.optional_payload is not None or native_type.result_arguments:
            return True

        if native_type.uuid:
            return reading

        return not (native_type.record_element is not None or native_type.set_key is not None or native_type.array_element is not None or native_type.list_element is not None or native_type.value_kind or native_type.interface or native_type.record)

    # An interface with only static operations imports dart:ffi only when one of its calls indexes a call word.
    @staticmethod
    def static_words(interface: NativeInterface) -> bool:
        arguments = any(DartProfile.indexes_words(argument.type, False) for operation in interface.statics for argument in operation.arguments)
        return arguments or any(DartProfile.indexes_words(operation.result, True) for operation in interface.statics)

    # The result classes an interface's operations use, as direct results or inside their results and arguments.
    @staticmethod
    def result_imports(interface: NativeInterface) -> list[str]:
        return DartProfile.value_result_imports(native_type for operation in interface.operations for native_type in (operation.result, *(argument.type for argument in operation.arguments)))

    @staticmethod
    def value_result_imports(types: Iterable[NativeType]) -> list[str]:
        results = [item for native_type in types for item in DartProfile.nested_types(native_type) if item.result_arguments]
        return sorted({"void_result" if item.result_arguments[0].c_name == "void" else "result" for item in results})

    # The interfaces a record holds directly or in its optionals, lists and maps, whose adapters convert them.
    def record_references(self, record: NativeRecord) -> list[NativeInterface]:
        names = {item.interface for field in record.fields for item in DartProfile.nested_types(field.type) if item.interface}
        return [self.interfaces[name] for name in sorted(names)]

    # The generated models a declaration names. An adapted external type is the app's own type, so its representation is imported only where values convert.
    def model_imports(self, types: Iterable[NativeType]) -> list[str]:
        nested = [item for native_type in types for item in DartProfile.nested_types(native_type)]
        return sorted({item.c_name for item in nested if (item.record or item.nominal) and item.external not in self.adapters})

    # The libraries of the app types that stand for adapted external types in a declaration.
    def host_imports(self, types: Iterable[NativeType]) -> list[str]:
        nested = [item for native_type in types for item in DartProfile.nested_types(native_type)]
        return sorted({uri for item in nested if item.external in self.adapters for uri in self.adapters[item.external].references})

    # A file that converts adapted external types also imports each adapter and representation its declarations do not import already, and the conversion that reports an adapter failure.
    def conversion_imports(self, types: Iterable[NativeType]) -> list[str]:
        types = list(types)
        nested = [item for native_type in types for item in DartProfile.nested_types(native_type)]
        adapted = [item for item in nested if item.external in self.adapters]

        if not adapted:
            return []

        adapters = {uri for item in adapted for uri in self.adapters[item.external].adapter.references}
        representations = {self.source(item.c_name) for item in adapted if item.record or item.nominal} - {self.source(name) for name in self.model_imports(types)}
        return sorted((adapters | representations | {"package:polyglue_support/external_conversion.dart"}) - set(self.host_imports(types)))

    # A scalar needs the scalar codec directly or inside an optional or a packed list element, while arrays and lists of scalars convert through their own codecs. A native int64 crosses as a plain Dart int.
    def needs_scalar_codec(self, types: Iterable[NativeType]) -> bool:
        pending = list(types)

        while pending:
            item = pending.pop()

            if item.optional_payload is not None or item.record_element is not None:
                pending.append(item.optional_payload or item.record_element)
                continue

            # A stream converts each item through the item's own codec.
            if item.stream_element is not None:
                pending.append(item.stream_element)
                continue

            if item.set_key is not None:
                pending.extend(nested for nested in (item.set_key, item.map_value) if nested is not None)
                continue

            # A result writes only its tag word itself and converts each branch through the branch's own codec.
            if item.result_arguments:
                pending.extend(item.result_arguments)
                continue

            if not (item.record or item.nominal or item.value_kind or item.interface or item.buffer or item.weak_target is not None or item.cancellation or item.temporal or item.uuid or self.native_int(item)) and item.c_name != "void":
                return True

        return False

    def uses_binary(self, types: Iterable[NativeType]) -> bool:
        payloads = (item for native_type in types for item in DartProfile.nested_types(native_type))
        return any(payload.value_kind in {"POLYGLUE_VALUE_BYTES", "POLYGLUE_LIST_BYTES"} or (payload.array_element is not None and self.type(payload).endswith("List")) for payload in payloads)

    @staticmethod
    def uses_value_lists(types: Iterable[NativeType]) -> bool:
        return any(item.list_element is not None for native_type in types for item in DartProfile.nested_types(native_type))

    @staticmethod
    def uses_arrays(types: Iterable[NativeType]) -> bool:
        return any(item.array_element is not None for native_type in types for item in DartProfile.nested_types(native_type))

    @staticmethod
    def checks_values(types: Iterable[NativeType]) -> bool:
        payloads = (native_type.optional_payload or native_type for native_type in types)
        return any(payload.array_element is not None or payload.list_element is not None or payload.record_element is not None or payload.set_key is not None or payload.value_kind == "POLYGLUE_VALUE_UTF8" or (payload.record and payload.owned_name) for payload in payloads)

    def array_codec(self, native_type: NativeType) -> str:
        payload = native_type.optional_payload or native_type
        element = payload.array_element

        # An enum or flags list converts each element through the type's own checked constructor.
        if element is not None and element.nominal:
            decode, encode = ("fromBits", "bits") if element.nominal == "flags" else ("fromRawValue", "rawValue")
            signed = "false" if element.nominal == "flags" else "true"
            return f"polyglueArray.nominalList<{element.cpp_name}>({signed}, {element.cpp_name}.{decode}, (value) => value.{encode})"

        suffix = "List" if payload.identity[0] == "list" else "Array"
        native = "Native" if element is not None and self.native_int(element) else ""
        return f"polyglueArray.{payload.identity[1]}{native}{suffix}"

    @staticmethod
    def list_codec(native_type: NativeType) -> str:
        name = "textList" if native_type.value_kind == "POLYGLUE_LIST_UTF8" else "byteList"
        return f"polyglueList.{name}"

    def wraps_default(self, field: NativeField) -> bool:
        native_type = field.type.optional_payload or field.type
        return field.default is not None and field.default.payload is not None and (not self.compile_time(native_type) or native_type.array_element is not None or native_type.list_element is not None)

    def type(self, native_type: NativeType) -> str:
        if native_type.external in self.adapters:
            return self.adapters[native_type.external].type

        if native_type.optional_payload is not None:
            return f"{self.type(native_type.optional_payload)}?"

        if native_type.stream_element is not None:
            return f"Stream<{self.type(native_type.stream_element)}>"

        if native_type.cancellation:
            return "CancellationToken"

        # A view borrows the storage of a DataRef the caller owns for the call, and a DataRef owns shared native bytes.
        if native_type.buffer:
            return "PolyGlueData"

        # A weak reference names an implementation without keeping it alive, and lock() opens it as its interface while it lives.
        if native_type.weak_target is not None:
            return f"PolyGlueWeakRef<{self.type(native_type.weak_target)}>"

        if native_type.result_arguments:
            success, failure = native_type.result_arguments
            error_type = self.type(failure)

            if success.c_name == "void":
                return f"VoidResult<{error_type}>"

            return f"Result<{self.type(success)}, {error_type}>"

        if native_type.boolean:
            return "bool"

        if native_type.float_width:
            return "double"

        if native_type.record_element is not None:
            return f"List<{self.type(native_type.record_element)}>"

        if native_type.map_value is not None and native_type.set_key is not None:
            return f"Map<{self.type(native_type.set_key)}, {self.type(native_type.map_value)}>"

        if native_type.set_key is not None:
            return f"Set<{self.type(native_type.set_key)}>"

        if native_type.temporal:
            return TEMPORAL_TYPES[native_type.temporal][0]

        if native_type.uuid:
            return "PolyGlueUuid"

        if native_type.identity[0] == "list":
            element = native_type.array_element or native_type.list_element
            assert element is not None
            return f"List<{self.type(element)}>"

        if native_type.array_element is not None:
            return "Int64List" if self.native_int(native_type.array_element) else DART_ARRAY_TYPES[native_type.identity[1]]

        if native_type.value_kind:
            return "String" if native_type.value_kind == "POLYGLUE_VALUE_UTF8" else "Uint8List"

        if native_type.record or native_type.nominal or native_type.interface:
            return native_type.cpp_name

        if native_type.c_name == "void":
            return "void"

        return "BigInt" if TYPES[native_type.c_name][0] == 64 and not self.native_int(native_type) else "int"

    # The adapter converts a value of an adapted external type, and a failure it throws becomes a PolyGlueError with the conversionFailed status.
    def adapt(self, native_type: NativeType, value: str, *, to_representation: bool) -> str:
        adapter = self.adapters[native_type.external].adapter
        assert adapter is not None
        function = adapter.to_representation if to_representation else adapter.from_representation
        return f"convertExternal(() => {adapter.type}.{function}({value}))"

    # The app's own type checks its values and compares itself.
    def validate(self, native_type: NativeType, value: str) -> str:
        if native_type.external in self.adapters:
            return value

        if native_type.optional_payload is not None:
            present = self.validate(native_type.optional_payload, value)
            return value if present == value else f"{value} == null ? null : {present}"

        # A result is immutable and copies its payload, and its branch is checked when it is written.
        if native_type.record or native_type.nominal or native_type.interface or native_type.temporal or native_type.uuid or native_type.result_arguments or native_type.data_ref or native_type.weak_target is not None:
            return value

        if native_type.record_element is not None:
            return f"List<{self.type(native_type.record_element)}>.unmodifiable({value})"

        if native_type.set_key is not None:
            return f"{self.type(native_type)}.unmodifiable({value})"

        if native_type.array_element is not None:
            return f"{self.array_codec(native_type)}.snapshot({value})"

        if native_type.list_element is not None:
            return f"{DartProfile.list_codec(native_type)}.snapshot({value})"

        if native_type.boolean or native_type.float_width == 64 or native_type.value_kind:
            return value

        if native_type.float_width == 32:
            return f"checkedFloat32({value})"

        if self.native_int(native_type):
            return value

        width, signed = TYPES[native_type.c_name]
        return f"checkedBigInt({value}, {signed})" if width == 64 else f"checkedInt({value}, {width}, {signed})"

    def encode(self, native_type: NativeType, value: str, words: str, offset: str | int, references: str, invalid: str, exchange: str = "polyglueExchange") -> str:
        if native_type.external in self.adapters:
            return self.encode(replace(native_type, external=()), self.adapt(native_type, value, to_representation=True), words, offset, references, invalid, exchange)

        if native_type.result_arguments:
            return self.encode_result(native_type, value, words, offset, references, invalid, exchange)

        if native_type.optional_payload is not None:
            payload = self.encode(native_type.optional_payload, "polygluePayload", words, f"{offset} + 1", references, invalid, exchange)
            return f"if ({value} case final polygluePayload?) {{ {words}[{offset}] = 1; {payload} }} else {{ {words}[{offset}] = 0; }}"

        return self.encode_value(native_type, value, words, offset, references, invalid, exchange) + ";"

    def encode_value(self, native_type: NativeType, value: str, words: str, offset: str | int, references: str, invalid: str, exchange: str = "polyglueExchange") -> str:
        if native_type.boolean:
            return f"{words}[{offset}] = {value} ? 1 : 0"

        if native_type.float_width:
            return f"{words}[{offset}] = encodeFloat({value}, {native_type.float_width})"

        if native_type.record_element is not None:
            return f"{references}.writeRecords({offset}, {self.record_list_codec(native_type, invalid, exchange)}, {value})"

        # A Dart implementation's stream feeds a new native stream on this isolate, and its source goes to native code in the result words.
        if native_type.stream_element is not None:
            element = native_type.stream_element
            item = self.encode(element, "item", "itemWords", 0, "itemValues", "PolyGlueStatus.invalidDescriptor")
            slots = "true" if self.layout.byte_slots(element) else "false"
            # An item that holds references lends them through its own exchange, which the feed closes once native code has copied the item.
            if DartProfile.handles(element):
                item = f"final polyglueExchange = PolyGlueExchange.caller(polyglueModuleBridge); try {{ {item} }} catch (_) {{ polyglueExchange.close(); rethrow; }} return polyglueExchange.close;"
            else:
                item = f"{item} return null;"
            return f"polyglueModuleBridge.writeStream({value}, {words} + {offset}, 'polyglue_dart_offer_{native_type.stream}', {self.layout.width(element)}, {slots}, (item, itemWords, itemValues) {{ {item} }})"

        if native_type.set_key is not None:
            items = f"{value}.entries.toList()" if native_type.map_value is not None else f"{value}.toList()"
            return f"{references}.writeRecords({offset}, {self.keyed_codec(native_type, invalid, exchange)}, {items})"

        if native_type.temporal:
            word = f"{value}.daysSinceEpoch" if native_type.temporal == "date" else f"{value}.encode()"
            return f"{words}[{offset}] = {word}"

        # The exchange decides the ownership of a DataRef: a caller lends it until the call returns, and a Dart implementation hands native code a new reference.
        if native_type.data_ref or native_type.weak_target is not None:
            return f"{value}.send({exchange}, {words}, {offset})"

        if native_type.uuid:
            return f"{words}..[{offset}] = {value}.high..[{offset} + 1] = {value}.low"

        # A token or view is lent for the call, and native code retains what it keeps.
        if native_type.cancellation or native_type.buffer:
            return f"{value}.encode({words}, {offset})"

        if native_type.array_element is not None:
            return f"{references}.writeArray({offset}, {self.array_codec(native_type)}, {value}, {invalid})"

        if native_type.list_element is not None:
            return f"{references}.writeList({offset}, {DartProfile.list_codec(native_type)}, {value}, {invalid})"

        if native_type.value_kind:
            if native_type.value_kind == "POLYGLUE_VALUE_UTF8":
                return f"{references}.writeText({offset}, {value}, {invalid})"

            return f"{references}.writeBytes({offset}, {value})"

        # A function inside a value follows the exchange: a caller lends it for the call, and a Dart implementation hands native code an owner for its result.
        if native_type.callback and native_type.lifetime == "stored":
            return f"{exchange}.implementation ? polyglueTransfer{native_type.cpp_name}({exchange}, {value}, {words}, {offset}) : polyglueWrite{native_type.cpp_name}({exchange}, {value}, {words}, {offset})"

        # A Dart implementation hands native code an owner for the function it returns.
        if native_type.callback and native_type.lifetime == "returned":
            return f"polyglueTransfer{native_type.cpp_name}({exchange}, {value}, {words}, {offset})"

        # The exchange decides the ownership: a caller lends a reference until the call returns, and a Dart implementation hands native code an owner for its result.
        if native_type.interface:
            return f"polyglueWrite{native_type.cpp_name}({exchange}, {value}, {words}, {offset})"

        if native_type.record:
            payload = f", {references}, {invalid}" if native_type.owned_name else ""
            handles = f", {exchange}" if DartProfile.handles(native_type) else ""
            return f"write{native_type.cpp_name}({value}, {words}, {offset}{payload}{handles})"

        if native_type.nominal:
            raw = f"{value}.bits" if native_type.nominal == "flags" else f"{value}.rawValue.toUnsigned(32)"
            return f"{words}[{offset}] = {raw}"

        checked = self.validate(native_type, value)
        carrier = f"{checked}.toSigned(64).toInt()" if TYPES[native_type.c_name][0] == 64 and not self.native_int(native_type) else checked
        return f"{words}[{offset}] = {carrier}"

    # A result writes its tag word and then its active branch after it.
    def encode_result(self, native_type: NativeType, value: str, words: str, offset: str | int, references: str, invalid: str, exchange: str) -> str:
        success, failure = native_type.result_arguments
        branch = offset + 1 if isinstance(offset, int) else f"{offset} + 1"
        succeeded = "" if success.c_name == "void" else " " + self.encode(success, f"{value}.value", words, branch, references, invalid, exchange)
        failed = self.encode(failure, f"{value}.error", words, branch, references, invalid, exchange)
        return f"if ({value}.isSuccess) {{ {words}[{offset}] = 0;{succeeded} }} else {{ {words}[{offset}] = 1; {failed} }}"

    # A Dart implementation borrows a view for its call, and its exchange retains a DataRef its caller lent, so it may keep the DataRef.
    def receive(self, native_type: NativeType, words: str, offset: str | int, references: str) -> str:
        if native_type.buffer and not native_type.data_ref:
            return f"PolyGlueData.borrow({words}, {offset})"

        return self.decode(native_type, words, offset, references)

    def decode(self, native_type: NativeType, words: str, offset: str | int, references: str, exchange: str = "polyglueExchange") -> str:
        if native_type.external in self.adapters:
            return self.adapt(native_type, self.decode(replace(native_type, external=()), words, offset, references, exchange), to_representation=False)

        if native_type.result_arguments:
            success, failure = native_type.result_arguments
            branch = offset + 1 if isinstance(offset, int) else f"{offset} + 1"
            result = self.type(native_type)
            succeeded = "" if success.c_name == "void" else self.decode(success, words, branch, references, exchange)
            failed = self.decode(failure, words, branch, references, exchange)
            return f"switch ({words}[{offset}]) {{ 0 => {result}.success({succeeded}), 1 => {result}.failure({failed}), _ => throw const PolyGlueError(PolyGlueStatus.invalidDescriptor) }}"

        if native_type.optional_payload is not None:
            payload = self.decode(native_type.optional_payload, words, f"{offset} + 1", references, exchange)
            return f"switch ({words}[{offset}]) {{ 0 => null, 1 => {payload}, _ => throw const PolyGlueError(PolyGlueStatus.invalidDescriptor) }}"

        if native_type.boolean:
            return f"decodeBool({words}[{offset}])"

        # A Dart implementation retains the token native code lends for the call, so it observes it after the call returns.
        if native_type.cancellation:
            return f"CancellationToken.received({words}, {offset})"

        if native_type.float_width:
            return f"decodeFloat({words}[{offset}], {native_type.float_width})"

        if native_type.record_element is not None:
            return f"{references}.readRecords({offset}, {self.record_list_codec(native_type, 'PolyGlueStatus.invalidDescriptor', exchange)})"

        # Native code rejects duplicate keys at its boundary, and Dart rejects them again when it builds the set or map.
        if native_type.set_key is not None:
            build = "distinctMap" if native_type.map_value is not None else "distinctSet"
            return f"{build}({references}.readRecords({offset}, {self.keyed_codec(native_type, 'PolyGlueStatus.invalidDescriptor', exchange)}))"

        if native_type.temporal:
            return f"{TEMPORAL_TYPES[native_type.temporal][0]}.decode({words}[{offset}])"

        if native_type.uuid:
            return f"PolyGlueUuid.decode({words}[{offset}], {words}[{offset} + 1])"

        # The exchange decides the ownership of a DataRef: a caller adopts the owner native code transferred, and a Dart implementation retains the one lent for its call.
        if native_type.data_ref:
            return f"PolyGlueData.receive({exchange}, {words}, {offset})"

        # A weak ticket crosses like a DataRef, and locking it reads the upgraded owner as a caller that adopts it.
        if native_type.weak_target is not None:
            return f"PolyGlueWeakRef.receive({exchange}, {words}, {offset}, (bridge, owner) => polyglueRead{native_type.weak_target.cpp_name}(PolyGlueExchange.caller(bridge), owner, 0))"

        if native_type.array_element is not None:
            return f"{references}.readArray({offset}, {self.array_codec(native_type)})"

        if native_type.list_element is not None:
            return f"{references}.readList({offset}, {DartProfile.list_codec(native_type)})"

        if native_type.value_kind:
            reader = "readText" if native_type.value_kind == "POLYGLUE_VALUE_UTF8" else "readBytes"
            return f"{references}.{reader}({offset})"

        # The exchange decides the ownership: a caller takes over a reference a native call returned, and a Dart implementation retains one lent for its call. The proxy releases it on close.
        if native_type.callback and native_type.lifetime == "returned":
            return f"polyglueAdopt{native_type.cpp_name}({exchange}, {words}, {offset})"

        # A callback inside a value follows the exchange: a caller takes over the owner a call returned, and a Dart implementation retains one lent for its call.
        if native_type.callback and native_type.lifetime == "stored":
            return f"({exchange}.implementation ? polyglueRead{native_type.cpp_name}({exchange}, {words}, {offset}, true) : polyglueAdopt{native_type.cpp_name}({exchange}, {words}, {offset}))"

        if native_type.callback:
            return f"polyglueRead{native_type.cpp_name}({exchange}, {words}, {offset}, {'true' if native_type.lifetime == 'retained' else 'false'})"

        if native_type.interface:
            return f"polyglueRead{native_type.cpp_name}({exchange}, {words}, {offset})"

        if native_type.record:
            payload = f", {references}" if native_type.owned_name else ""
            handles = f", {exchange}" if DartProfile.handles(native_type) else ""
            return f"read{native_type.cpp_name}({words}, {offset}{payload}{handles})"

        if native_type.nominal:
            word = f"{words}[{offset}]"
            construction = f"fromBits({word})" if native_type.nominal == "flags" else f"fromRawValue({word}.toSigned(32))"
            return f"{native_type.cpp_name}.{construction}"

        if self.native_int(native_type):
            return f"{words}[{offset}]"

        width, signed = TYPES[native_type.c_name]
        return f"decodeBigInt({words}[{offset}], {signed})" if width == 64 else f"decodeInt({words}[{offset}], {width}, {signed})"
