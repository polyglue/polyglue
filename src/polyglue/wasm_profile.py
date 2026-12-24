import json
import re
from collections.abc import Mapping
from dataclasses import replace

from jinja2 import Environment

from polyglue.collection_value import CollectionValue, SourceValue
from polyglue.instance_naming import InstanceNaming
from polyglue.native_contract import contract_words
from polyglue.native_defaults import WASM_ARRAY_TYPES, float_from_bits, wasm_default
from polyglue.native_field import NativeField
from polyglue.native_interface import NativeInterface
from polyglue.native_names import camel_from_snake, module_file_stem
from polyglue.native_operation import NativeOperation
from polyglue.native_plan import NativePlan
from polyglue.native_record import NativeRecord
from polyglue.native_type import NativeType
from polyglue.packed_list_layout import PackedListLayout
from polyglue.semantic_error import SemanticError
from polyglue.source_config import valid_esm_specifier
from polyglue.source_span import SourceSpan

TYPES = {f"{prefix}int{width}_t": (width, signed) for prefix, signed in (("", "true"), ("u", "false")) for width in (8, 16, 32, 64)}
TIME_HELPERS = {"PolyGlueDate", "PolyGlueTimestamp"}
# The bundle exports these names itself, so a user type with one of them is a genuine public collision. Generated code reaches JavaScript globals through globalThis, so a user type may shadow them.
PUBLIC_NAMES = {"ImplementableServiceType", "PolyGlue", "PolyGlueAsyncCall", "PolyGlueData", "PolyGlueError", "PolyGlueErrorDetails", "PolyGlueStatus", "PolyGlueWeakRef", "ServiceObservation", "ServiceRegistry", "ServiceType"}
RESERVED_TYPES = PUBLIC_NAMES | TIME_HELPERS
# The fields of the private codec each kind of declaration carries for the modules that import it.
CODEC_FIELDS = {"variant": ("read", "write", "require"), "record": ("read", "write", "instances"), "enum": ("require",), "interface": ("proxy", "read", "write"), "callback": ("adopt", "hold", "lend", "receive", "transfer")}
# TypeScript declarations name parameters after the IDL, so a parameter cannot use a word that strict JavaScript reserves.
RESERVED_PARAMETERS = frozenset(
    {
        "arguments",
        "await",
        "break",
        "case",
        "catch",
        "class",
        "const",
        "continue",
        "debugger",
        "default",
        "delete",
        "do",
        "else",
        "enum",
        "eval",
        "export",
        "extends",
        "false",
        "finally",
        "for",
        "function",
        "if",
        "implements",
        "import",
        "in",
        "instanceof",
        "interface",
        "let",
        "new",
        "null",
        "package",
        "private",
        "protected",
        "public",
        "return",
        "static",
        "super",
        "switch",
        "this",
        "throw",
        "true",
        "try",
        "typeof",
        "var",
        "void",
        "while",
        "with",
        "yield",
    }
)


class WasmProfile:
    def __init__(self, plan: NativePlan, span: SourceSpan, *, imports: "Mapping[tuple[str, ...], WasmProfile] | None" = None, header: str | None = None, specifier: str | None = None, implementations: str | None = None, owns_scripts: bool = True) -> None:
        self.imports = dict(imports or {})
        self.implementations = implementations
        # A module that declares an ESM package keeps its JavaScript and declarations there, so the bundle holds only the native sources.
        self.owns_scripts = owns_scripts
        # The external types whose JS/TS mapping names a host type and adapter, which the public API uses in place of the representation.
        self.adapters = plan.adapters
        self.header = header or f'"{module_file_stem(plan.module)}.h"'
        self.specifier = specifier or module_file_stem(plan.module)
        self.glue = WasmProfile.merge(plan, self.imports)
        self.layout = PackedListLayout(self.glue, span, "WASM")
        self.contract = contract_words(plan)
        self.contract_entry = f"polyglue_wasm_check_contract_{'_'.join(plan.module)}"

        names = {record.type.cpp_name for record in plan.records} | {interface.cpp_name for interface in plan.interfaces} | {definition.type.cpp_name for definition in plan.enums}
        conflicts = (names | {alias.cpp_name for alias in plan.aliases}) & RESERVED_TYPES

        if conflicts:
            raise SemanticError("WASM_NAME_COLLISION", f"WebAssembly bindings reserve the JavaScript type name: {min(conflicts)}", span)

        taken_names = names | RESERVED_TYPES | {constant.cpp_name for constant in plan.constants} | {alias.cpp_name for alias in plan.aliases} | {native_type.cpp_name for item in plan.imports for native_type in item.types}
        self.host_imports, self.adapter_imports = self.external_imports(taken_names, span)

        for interface in plan.interfaces:
            if interface.statics_of:
                continue

            # A reference is an instance of the interface class, so an operation cannot take the name of the constructor its class prototype holds.
            for operation in interface.operations:
                if operation.cpp_name in {"constructor", "release", "then"}:
                    raise SemanticError("WASM_NAME_COLLISION", f"WebAssembly bindings reserve the JavaScript method name: {operation.cpp_name}", span)

            # A call-only interface and the static operations get a cancellable start beside each async operation without a declared token.
            called = [] if interface.implementable_in("js") else WasmProfile.operations_of(interface)
            starts = {WasmProfile.start_name(operation) for operation in (*interface.statics, *called) if WasmProfile.cancellable_start(operation)}
            taken = starts & {operation.cpp_name for operation in (*interface.statics, *WasmProfile.operations_of(interface))}

            if taken:
                raise SemanticError("WASM_NAME_COLLISION", f"WebAssembly bindings reserve the cancellable start name: {min(taken)}", span)

            # The static operations live on the exported class that also names the service slot, casts a reference down and weakens one, so they cannot use the properties of a class or of those members.
            reserved_statics = {"length", "name", "prototype", "then"} | ({"cast"} if interface.ancestors else set()) | ({"weaken"} if interface.c_name in plan.weak_targets else set())

            for operation in interface.statics:
                if operation.cpp_name in reserved_statics:
                    raise SemanticError("WASM_NAME_COLLISION", f"WebAssembly bindings reserve the JavaScript static name: {operation.cpp_name}", span)

        # The object of an enum or flags type holds its members next to its conversion functions.
        for definition in plan.enums:
            taken = {member.cpp_name for member in definition.members} & ({"combine", "fromBits"} if definition.flags else {"fromRawValue"})

            if taken:
                raise SemanticError("WASM_NAME_COLLISION", f"WebAssembly bindings reserve the JavaScript member name: {min(taken)}", span)

        # A TypeScript object inherits the type of its constructor from Object, so no field can declare another one.
        if any(field.cpp_name == "constructor" for record in plan.records for field in record.fields):
            raise SemanticError("WASM_NAME_COLLISION", "WebAssembly bindings reserve the JavaScript member name: constructor", span)

        # A record compares through its equals() and hashCode() methods. Variant cases are PascalCase, so they never meet the equals and hashCode members of a variant.
        for record in plan.records:
            members = {field.cpp_name for field in record.fields} & {"equals", "hashCode"}

            if members and not record.type.holds_capability:
                raise SemanticError("WASM_NAME_COLLISION", f"WebAssembly bindings reserve the JavaScript member name: {min(members)}", span)

        parameters = [argument.cpp_name for interface in plan.interfaces for operation in (*interface.operations, *interface.statics) for argument in operation.arguments] + [field.cpp_name for record in plan.records for field in record.fields if not field.omittable]
        reserved = sorted(set(parameters) & RESERVED_PARAMETERS)

        if reserved:
            raise SemanticError("WASM_NAME_COLLISION", f"TypeScript declarations cannot name a parameter with the reserved JavaScript word: {reserved[0]}", span)

    # The app's ES modules that export the host types and the adapters, as exported name and specifier. JavaScript imports a name from one module, and every imported name shares the scope of the generated declarations.
    def external_imports(self, taken: set[str], span: SourceSpan) -> tuple[list[tuple[str, str]], list[tuple[str, str]]]:
        hosts: set[tuple[str, str]] = set()
        adapters: set[tuple[str, str]] = set()

        for identity, mapping in self.adapters.items():
            adapter = mapping.adapter
            assert adapter is not None and mapping.type is not None

            for imported, name, references in ((hosts, mapping.type, mapping.references), (adapters, adapter.type, adapter.references or mapping.references)):
                if re.fullmatch(r"[A-Za-z_$][A-Za-z0-9_$]*", name) is None or len(references) != 1 or not valid_esm_specifier(references[0]):
                    raise SemanticError("WASM_EXTERNAL_IMPORT", f"The wasm mapping of external type {'.'.join(identity)} must name {name} as an export of exactly one ES module in imports", span)

                imported.add((name, references[0]))

        names = [name for name, _ in sorted(hosts | adapters)]
        conflicts = sorted({name for name in names if name in taken or names.count(name) > 1})

        if conflicts:
            raise SemanticError("WASM_NAME_COLLISION", f"An external type mapping imports a JavaScript name that is already used: {conflicts[0]}", span)

        return sorted(hosts), sorted(adapters)

    # The glue of an importing module carries its own codecs for the composite values of its dependencies, so it sees the layouts of every dependency before its own. C names carry their module prefix, so only a dependency reached twice repeats a layout.
    @staticmethod
    def merge(plan: NativePlan, imports: "Mapping[tuple[str, ...], WasmProfile]") -> NativePlan:
        layouts: dict[str, NativeRecord | NativeType] = {}
        results: dict[str, NativeType] = {}

        for profile in imports.values():
            for layout in profile.glue.value_layouts:
                layouts.setdefault(WasmProfile.c_name(layout), layout)

            for result in profile.glue.results:
                results.setdefault(result.c_name, result)

        return replace(plan, value_layouts=(*layouts.values(), *plan.value_layouts), results=(*results.values(), *plan.results))

    @staticmethod
    def c_name(layout: NativeRecord | NativeType) -> str:
        return layout.type.c_name if isinstance(layout, NativeRecord) else layout.c_name

    # The kind of private codec a declaration carries for the modules that import it.
    @staticmethod
    def codec_kind(native_type: NativeType) -> str:
        if native_type.variant:
            return "variant"

        if native_type.record:
            return "record"

        if native_type.nominal:
            return "enum"

        return "callback" if native_type.callback else "interface"

    # The fields of a declaration's private codec with the module functions behind them. Their names are deterministic, so an importing module binds them under the same names.
    @staticmethod
    def codec(name: str, kind: str) -> list[tuple[str, str]]:
        return [(field, f"polyglue{field.capitalize()}{name}") for field in CODEC_FIELDS[kind]]

    # The private codec a declaration carries under a symbol key the module does not export: the module contract and the functions that move and check its values. The TypeScript declarations leave it out.
    @staticmethod
    def codec_value(name: str, kind: str) -> str:
        fields = "".join(f", {field}: {function}" for field, function in WasmProfile.codec(name, kind))
        return f"globalThis.Object.freeze({{ contract: polyglueContract{fields} }})"

    # A module declares the derived interfaces JavaScript implements, so a JavaScript object passed as a base of any module binds as the most derived one.
    @staticmethod
    def declares_descendants(plan: NativePlan) -> bool:
        return any(interface.ancestors and interface.hosted_in_js() for interface in plan.interfaces)

    # A module whose interfaces JavaScript implements looks up their descendants when it binds a JavaScript object.
    @staticmethod
    def binds_descendants(plan: NativePlan) -> bool:
        return any(interface.hosted_in_js() and not interface.callback for interface in plan.interfaces)

    # The ESM imports of an importing module: each dependency's specifier with the declarations it uses, and the codec functions it binds from them under their own names.
    def dependency_imports(self, plan: NativePlan) -> list[tuple[str, list[str], list[tuple[str, str, str]]]]:
        imported = []

        for item in plan.imports:
            dependency = self.imports[item.module]
            names = sorted(native_type.cpp_name for native_type in item.types)
            bindings = sorted((function, native_type.cpp_name, field) for native_type in item.types for field, function in self.codec(native_type.cpp_name, self.codec_kind(native_type)))
            imported.append((dependency.specifier, names, bindings))

        return imported

    # The lists of records, sets and maps that cross as one packed byte value, with each element through its word codec.
    @staticmethod
    def record_lists(plan: NativePlan) -> list[NativeType]:
        return [layout for layout in plan.value_layouts if isinstance(layout, NativeType) and layout.record_element is not None]

    @staticmethod
    def keyed(plan: NativePlan) -> list[NativeType]:
        return [layout for layout in plan.value_layouts if isinstance(layout, NativeType) and layout.set_key is not None]

    # The kinds of containers the scripts of a module convert, also those an operation inherited from another module passes, which decide the helpers a script imports.
    @staticmethod
    def containers(plan: NativePlan) -> frozenset[str]:
        found = set()

        for native_type in plan.named_types:
            kinds = {"optional": native_type.optional_payload, "result": native_type.result_arguments, "records": native_type.record_element, "keyed": native_type.set_key, "array": native_type.array_element, "list": native_type.list_element}
            found.update(kind for kind, part in kinds.items() if part)
            found.update({"callback"} if native_type.callback and native_type.lifetime == "stored" else ())

        return frozenset(found)

    # A bundle imports the uuid helpers only when one of its types names a uuid.
    @staticmethod
    def uses_uuid(plan: NativePlan) -> bool:
        return any(native_type.uuid for native_type in plan.named_types)

    # A bundle imports PolyGlueData, and its glue the data lease, only when one of its types names a buffer.
    @staticmethod
    def uses_buffers(plan: NativePlan) -> bool:
        return any(native_type.buffer for native_type in plan.named_types)

    # A bundle imports the helpers that move weak references only when one of its types names a WeakRef.
    @staticmethod
    def uses_weak(plan: NativePlan) -> bool:
        return any(native_type.weak_target is not None for native_type in plan.named_types)

    @staticmethod
    def packed(plan: NativePlan) -> list[NativeType]:
        return WasmProfile.record_lists(plan) + WasmProfile.keyed(plan)

    # The native glue reads packed lists of text, bytes, records, sets and maps through list views that keep them alive for the call.
    @staticmethod
    def packed_lists(plan: NativePlan) -> bool:
        return bool(plan.lists) or bool(WasmProfile.packed(plan))

    def render(self, environment: Environment, plan: NativePlan) -> dict[str, bytes]:
        scripts = self.render_scripts(environment, plan, declarations=True) if self.owns_scripts else {}
        adapter = environment.get_template("wasm/bindings.cpp.jinja").render(plan=plan, profile=self)
        return {f"{plan.files.stem(f'{module_file_stem(plan.module)}-wasm')}.cpp": adapter.encode("utf-8")} | scripts

    def render_scripts(self, environment: Environment, plan: NativePlan, *, declarations: bool) -> dict[str, bytes]:
        environment.filters["wasm_default"] = wasm_default
        script = WasmProfile.script_plan(plan)
        stem = plan.files.stem(module_file_stem(plan.module))
        extensions = ("mjs", "d.mts") if declarations else ("mjs",)
        return {f"{stem}.{extension}": environment.get_template(f"wasm/bindings.{extension}.jinja").render(plan=script, profile=self).encode("utf-8") for extension in extensions}

    # JavaScript has no generic records, so the script side names each concrete instance after its C name, and the C++ glue keeps the C++ names.
    @staticmethod
    def script_plan(plan: NativePlan) -> NativePlan:
        return InstanceNaming.plan(plan)

    def js_type(self, native_type: NativeType) -> str:
        if native_type.external in self.adapters:
            return self.adapters[native_type.external].type

        if native_type.optional_payload is not None:
            return f"{self.js_type(native_type.optional_payload)} | null"

        if native_type.cancellation:
            return "globalThis.AbortSignal"

        if native_type.stream_element is not None:
            return f"globalThis.AsyncIterable<{self.js_type(native_type.stream_element)}>"

        if native_type.buffer:
            return "PolyGlueData"

        if native_type.weak_target is not None:
            return f"PolyGlueWeakRef<{self.js_type(native_type.weak_target)}>"

        if native_type.boolean:
            return "boolean"

        if native_type.float_width:
            return "number"

        if native_type.result_arguments:
            success, failure = native_type.result_arguments
            value = "" if success.c_name == "void" else f"; readonly value: {self.js_type(success)}"
            return f"{{ readonly ok: true{value} }} | {{ readonly ok: false; readonly error: {self.js_type(failure)} }}"

        if native_type.record_element is not None:
            return f"globalThis.ReadonlyArray<{self.js_type(native_type.record_element)}>"

        if native_type.set_key is not None:
            if native_type.map_value is not None:
                return f"globalThis.ReadonlyMap<{self.js_type(native_type.set_key)}, {self.js_type(native_type.map_value)}>"

            return f"globalThis.ReadonlySet<{self.js_type(native_type.set_key)}>"

        if native_type.array_element is not None:
            if native_type.identity[0] == "list":
                return f"globalThis.ReadonlyArray<{self.js_type(native_type.array_element)}>"

            return f"globalThis.{WASM_ARRAY_TYPES[native_type.array_element.identity[0]]}"

        if native_type.list_element is not None:
            return f"globalThis.ReadonlyArray<{self.js_type(native_type.list_element)}>"

        if native_type.value_kind:
            return "string" if native_type.value_kind == "POLYGLUE_VALUE_UTF8" else "globalThis.Uint8Array"

        if native_type.record or native_type.nominal or native_type.interface:
            return native_type.cpp_name

        if native_type.c_name == "void":
            return "void"

        # A date is a calendar wrapper, and a timestamp and a duration are exact bigint microseconds and nanoseconds.
        if native_type.temporal:
            return "PolyGlueDate" if native_type.temporal == "date" else "bigint"

        if native_type.uuid:
            return "string"

        return "bigint" if TYPES[native_type.c_name][0] == 64 else "number"

    # A returned interface reference is a proxy that the caller may release before the garbage collector does. A JavaScript implementation returns its own object, which needs no release.
    def js_result_type(self, native_type: NativeType, *, implemented: bool = False) -> str:
        if native_type.interface and native_type.external not in self.adapters:
            return f"{native_type.cpp_name} & {{ {'release?' if implemented else 'release'}(): void }}"

        return self.js_type(native_type)

    # An async operation answers with a promise of its result.
    def js_operation_type(self, operation: NativeOperation, *, implemented: bool = False) -> str:
        result = self.js_result_type(operation.result, implemented=implemented)
        return f"globalThis.Promise<{result}>" if operation.async_contract else result

    # The adapter converts a value of an adapted external type, and a failure it throws becomes a PolyGlueError with the conversionFailed status.
    def adapt(self, native_type: NativeType, value: str, *, to_representation: bool) -> str:
        adapter = self.adapters[native_type.external].adapter
        assert adapter is not None

        if to_representation:
            return f"convertExternal(() => {adapter.type}.{adapter.to_representation}({value}))"

        return f"adaptExternal({value}, (representation) => {adapter.type}.{adapter.from_representation}(representation))"

    # The private helpers of a stream are named after its C stream name, which is unique in the module.
    @staticmethod
    def stream_name(native_type: NativeType) -> str:
        name = camel_from_snake(native_type.stream)
        return name[:1].upper() + name[1:]

    # A derived provider table embeds its base tables first, so its dispatch indexes run from the root interface's operations to its own.
    @staticmethod
    def operations_of(interface: NativeInterface) -> list[NativeOperation]:
        inherited = [operation for ancestor in reversed(interface.ancestors) for operation in ancestor.operations]
        return inherited + list(interface.operations)

    # An inherited operation of a derived provider gets its own entry, named after the derived interface, beside the base interface's entry.
    @staticmethod
    def provide_name(interface: NativeInterface, operation: NativeOperation) -> str:
        if operation in interface.operations:
            return camel_from_snake(f"provide_{operation.function}")

        return camel_from_snake(f"provide_{interface.c_name}_{operation.function}")

    @staticmethod
    def lends(operation: NativeOperation) -> bool:
        return any(argument.type.captures_providers or argument.type.cancellation for argument in operation.arguments)

    # A value that holds interface references or shared bytes crosses through an exchange that decides their ownership.
    @staticmethod
    def handles(native_type: NativeType) -> bool:
        return native_type.captures_owners

    # A call that passes interface references or shared bytes, directly or inside a value, or a cancellation token keeps an exchange that decides their ownership.
    @staticmethod
    def exchanges(operation: NativeOperation) -> bool:
        return any(WasmProfile.handles(item) for item in (operation.result, *(argument.type for argument in operation.arguments))) or WasmProfile.lends(operation)

    # A JavaScript promise has no cancel method, so an async operation without a declared CancellationToken also gets a start that returns its promise and a cancel function.
    @staticmethod
    def cancellable_start(operation: NativeOperation) -> bool:
        return operation.async_contract is not None and WasmProfile.cancellation_index(operation) == 0

    @staticmethod
    def start_name(operation: NativeOperation) -> str:
        return f"start{operation.cpp_name[:1].upper()}{operation.cpp_name[1:]}"

    # The one-based position of an operation's declared CancellationToken, or zero without one.
    @staticmethod
    def cancellation_index(operation: NativeOperation) -> int:
        return next((index for index, argument in enumerate(operation.arguments, 1) if argument.type.cancellation), 0)

    # A JavaScript implementation observes a cancellation token only while its call runs, so its dispatch releases what the exchange holds.
    @staticmethod
    def observes(operation: NativeOperation) -> bool:
        return any(argument.type.cancellation for argument in operation.arguments)

    # An async JavaScript implementation also holds its plain callbacks until its promise settles, so the dispatch releases them with the cancellation observers.
    @staticmethod
    def holds(operation: NativeOperation) -> bool:
        return any(argument.type.cancellation or (argument.type.callback and argument.type.lifetime != "retained") for argument in operation.arguments)

    def validate(self, native_type: NativeType, value: str) -> str:
        # The adapter checks a host value when it converts it.
        if native_type.external in self.adapters:
            return value

        if native_type.optional_payload is not None:
            present = self.validate(native_type.optional_payload, value)
            return f"{value} === null ? null : {present}"

        if native_type.result_arguments:
            success, failure = native_type.result_arguments
            succeeded = "null" if success.c_name == "void" else f"(item) => {self.validate(success, 'item')}"
            copies = [self.copier(failure), "null" if success.c_name == "void" else self.copier(success)]
            copies = copies if copies[1] != "null" else copies[:1] if copies[0] != "null" else []
            return f"snapshotResult({', '.join([value, succeeded, f'(item) => {self.validate(failure, "item")}', *copies])})"

        if native_type.boolean:
            return f"requireBoolean({value})"

        if native_type.float_width:
            return f"requireFloat({value}, {native_type.float_width})"

        if native_type.record_element is not None:
            return f"requireList({value}, (item) => {self.validate(native_type.record_element, 'item')})"

        if native_type.set_key is not None:
            key = self.validate(native_type.set_key, "key")

            if native_type.map_value is not None:
                return f"requireEntries({value}, (key) => {key}, (item) => {self.validate(native_type.map_value, 'item')})"

            return f"requireKeys({value}, (key) => {key})"

        if native_type.array_element is not None:
            if native_type.identity[0] == "list":
                kind, check = self.scalar_list_codec(native_type)
                return f"snapshotScalarList({value}, {kind}, {check})"

            return f"snapshotArray({value}, {WasmProfile.array_kind(native_type)})"

        if native_type.list_element is not None:
            return f"snapshotValueList({value}, {WasmProfile.is_text_list(native_type)})"

        if native_type.value_kind:
            helper = "requireText" if native_type.value_kind == "POLYGLUE_VALUE_UTF8" else "snapshotBytes"
            return f"{helper}({value})"

        # A variant is any object with a known tag and a valid payload, normalized into a frozen value.
        if native_type.variant:
            return f"polyglueRequire{native_type.cpp_name}({value})"

        if native_type.record:
            return f'requireRecord({value}, polyglueInstances{native_type.cpp_name}, "{native_type.cpp_name}")'

        if native_type.data_ref:
            return f"requireData({value})"

        if native_type.weak_target is not None:
            return f"requireWeak({value})"

        if native_type.callback:
            return f'requireFunction({value}, "{native_type.cpp_name}")'

        # A reference is checked when it is written, because a JavaScript implementation and a proxy are both valid values.
        if native_type.interface:
            return f'requireObject({value}, "{native_type.cpp_name}")'

        if native_type.nominal:
            return f"polyglueRequire{native_type.cpp_name}({value})"

        if native_type.temporal == "date":
            return f"PolyGlueDate.require({value})"

        if native_type.temporal:
            return f"requireInteger({value}, 64, true)"

        if native_type.uuid:
            return f"requireUuid({value})"

        width, signed = TYPES[native_type.c_name]
        return f"requireInteger({value}, {width}, {signed})"

    # A JavaScript implementation borrows a view for its call, and its exchange retains a DataRef its caller lent, so it may keep the DataRef.
    def receive(self, native_type: NativeType, words: str, offset: str | int, references: str, asynchronous: bool = False) -> str:
        if native_type.buffer and not native_type.data_ref:
            return f"borrowData(bridge, {words}, {offset})"

        # An async implementation holds a plain callback, directly or as an optional value, until its promise settles, because it may call it after its dispatch returns.
        if asynchronous and native_type.callback and native_type.lifetime != "retained":
            return f"polyglueHold{native_type.cpp_name}(polyglueExchange, {words}, {offset})"

        payload = native_type.optional_payload

        if asynchronous and payload is not None and payload.callback and payload.lifetime != "retained":
            return f"decodeOptional({words}[{offset}], () => polyglueHold{payload.cpp_name}(polyglueExchange, {words}, {offset} + 1))"

        return self.decode(native_type, words, offset, references)

    def encode(self, native_type: NativeType, value: str, words: str, offset: str | int, references: str, invalid: str, exchange: str = "polyglueExchange") -> str:
        if native_type.result_arguments:
            return self.encode_result(native_type, value, words, offset, references, invalid, exchange)

        if native_type.optional_payload is not None:
            write = self.encode_result if native_type.optional_payload.result_arguments else self.encode_value
            payload = write(native_type.optional_payload, "polygluePayload", words, f"{offset} + 1", references, invalid, exchange)
            return f"{{ const polygluePayload = {value}; if (polygluePayload === null) {{ {words}[{offset}] = 0n; }} else {{ {words}[{offset}] = 1n; {payload}; }} }}"

        return self.encode_value(native_type, value, words, offset, references, invalid, exchange) + ";"

    def encode_value(self, native_type: NativeType, value: str, words: str, offset: str | int, references: str, invalid: str, exchange: str = "polyglueExchange") -> str:
        if native_type.external in self.adapters:
            return self.encode_value(replace(native_type, external=()), self.adapt(native_type, value, to_representation=True), words, offset, references, invalid, exchange)

        # A JavaScript implementation transfers an owner for the function it returns.
        if native_type.callback and native_type.lifetime == "returned":
            return f"{words}.set(polyglueTransfer{native_type.cpp_name}({exchange}.bridge, {value}), {offset})"

        # A function inside a value follows the exchange: a caller lends it for the call, and a JavaScript implementation transfers an owner for its result.
        if native_type.callback and native_type.lifetime == "stored":
            return f"{words}.set({exchange}.implementation ? polyglueTransfer{native_type.cpp_name}({exchange}.bridge, {value}) : polyglueLend{native_type.cpp_name}({exchange}.bridge, {value}, {exchange}.lent), {offset})"

        # A caller lends its JavaScript function for the call.
        if native_type.callback:
            return f"{words}.set(polyglueLend{native_type.cpp_name}({exchange}.bridge, {value}, {exchange}.lent), {offset})"

        # A JavaScript implementation returns any AsyncIterable, which becomes a native stream that native code owns.
        if native_type.stream_element is not None:
            return f"{words}.set(polyglueProduce{WasmProfile.stream_name(native_type)}(bridge, {value}), {offset})"

        # The exchange decides the ownership of a weak ticket: a caller lends it for the call, and a JavaScript implementation hands native code a new ticket.
        if native_type.weak_target is not None:
            return f"{words}.set(sendWeak({exchange}, {value}), {offset})"

        # The exchange decides the ownership of a DataRef: a caller lends it for the call, and a JavaScript implementation hands native code a new reference.
        if native_type.data_ref:
            return f"{words}.set(sendData({exchange}, {value}), {offset})"

        # A view lends its owner token for the call.
        if native_type.buffer:
            return f"{words}.set(lendData(bridge, {value}), {offset})"

        # An AbortSignal becomes a native cancellation source for the call, released when the call or its promise settles.
        if native_type.cancellation:
            return f"{words}.set({exchange}.bridge.cancellation({value}, {exchange}.lent), {offset})"

        # The exchange decides the ownership: a caller lends a reference for the call, and a JavaScript implementation hands its result over to native code.
        if native_type.interface:
            return f"{words}.set(polyglueWrite{native_type.cpp_name}({exchange}, {value}), {offset})"

        if native_type.record:
            payload = f", {references}, {invalid}" if native_type.owned_name else ""
            handles = f", {exchange}" if WasmProfile.handles(native_type) else ""
            return f"polyglueWrite{native_type.cpp_name}({value}, {words}, {offset}{payload}{handles})"

        # A list of records, a set or a map crosses as one packed value, and each element is written through its own word codec.
        if native_type.record_element is not None:
            return f"{references}.writePacked({offset}, requireArray({value}), {self.packed_codec(native_type, invalid, exchange)})"

        if native_type.set_key is not None:
            items = "requireMap" if native_type.map_value is not None else "requireSet"
            return f"{references}.writePacked({offset}, {items}({value}), {self.packed_codec(native_type, invalid, exchange)})"

        if native_type.array_element is not None:
            if native_type.identity[0] == "list":
                kind, check = self.scalar_list_codec(native_type)
                return f"{references}.writeScalarList({offset}, {value}, {kind}, {check}, {invalid})"

            return f"{references}.writeArray({offset}, {value}, {self.array_kind(native_type)}, {invalid})"

        if native_type.list_element is not None:
            return f"{references}.writeValueList({offset}, {value}, {self.is_text_list(native_type)}, {invalid})"

        if native_type.value_kind:
            writer = "writeText" if native_type.value_kind == "POLYGLUE_VALUE_UTF8" else "writeBytes"
            return f"{references}.{writer}({offset}, {value}, {invalid})"

        if native_type.float_width:
            return f"{words}[{offset}] = encodeFloat({value}, {native_type.float_width})"

        if native_type.nominal:
            return f"{words}[{offset}] = globalThis.BigInt.asUintN(32, globalThis.BigInt({self.validate(native_type, value)}))"

        if native_type.temporal == "date":
            return f"{words}[{offset}] = globalThis.BigInt.asUintN(64, globalThis.BigInt({self.validate(native_type, value)}.epochDays))"

        if native_type.uuid:
            return f"{{ const polyglueUuid = encodeUuid({value}); {words}[{offset}] = polyglueUuid[0]; {words}[{offset} + 1] = polyglueUuid[1]; }}"

        return f"{words}[{offset}] = globalThis.BigInt.asUintN(64, globalThis.BigInt({self.validate(native_type, value)}))"

    def decode(self, native_type: NativeType, words: str, offset: str | int, references: str, exchange: str = "polyglueExchange") -> str:
        if native_type.external in self.adapters:
            return self.adapt(native_type, self.decode(replace(native_type, external=()), words, offset, references, exchange), to_representation=False)

        if native_type.result_arguments:
            return self.decode_result(native_type, words, offset, references, exchange)

        if native_type.optional_payload is not None:
            payload = self.decode(native_type.optional_payload, words, f"{offset} + 1", references, exchange)
            return f"decodeOptional({words}[{offset}], () => {payload})"

        if native_type.boolean:
            return f"decodeBoolean({words}[{offset}])"

        if native_type.float_width:
            return f"decodeFloat({words}[{offset}], {native_type.float_width})"

        if native_type.record:
            payload = f", {references}" if native_type.owned_name else ""
            handles = f", {exchange}" if WasmProfile.handles(native_type) else ""
            return f"polyglueRead{native_type.cpp_name}({words}, {offset}{payload}{handles})"

        # A caller receives a native stream as an AsyncIterable that owns the stream source.
        if native_type.stream_element is not None:
            return f"polyglueStream{WasmProfile.stream_name(native_type)}(bridge, {words}, {offset})"

        # A JavaScript implementation receives a native cancellation token as an AbortSignal, observed until its call or promise settles.
        if native_type.cancellation:
            return f"{exchange}.bridge.observeCancellation({words}.subarray({offset}, {offset} + 4), {exchange}.lent)"

        # A caller owns a returned callback, as a function that keeps the owner the call transferred.
        if native_type.callback and native_type.lifetime == "returned":
            return f"polyglueAdopt{native_type.cpp_name}({exchange}.bridge, {words}, {offset})"

        # A callback inside a value follows the exchange: a caller adopts the owner a call returns, and a JavaScript implementation retains one lent for its call.
        if native_type.callback and native_type.lifetime == "stored":
            return f"({exchange}.implementation ? polyglueReceive{native_type.cpp_name}({exchange}, {words}, {offset}, true) : polyglueAdopt{native_type.cpp_name}({exchange}.bridge, {words}, {offset}))"

        # A JavaScript implementation receives a native callback as a function that keeps its owner only when its parameter is retained.
        if native_type.callback:
            return f"polyglueReceive{native_type.cpp_name}({exchange}, {words}, {offset}, {'true' if native_type.lifetime == 'retained' else 'false'})"

        # The exchange decides the ownership of a weak ticket like a DataRef, and locking it opens a proxy that owns the upgraded reference.
        if native_type.weak_target is not None:
            return f"receiveWeak({exchange}, {words}, {offset}, polyglueProxy{native_type.weak_target.cpp_name})"

        # The exchange decides the ownership of a DataRef: a caller adopts a returned DataRef or a stream item retained before its event was cleared, and a JavaScript implementation retains one lent for its call.
        if native_type.data_ref:
            return f"receiveData({exchange}, {words}, {offset})"

        # The exchange decides the ownership: a caller adopts the owner a call returns, and a JavaScript implementation retains an argument native code lends for its call.
        if native_type.interface:
            return f"polyglueRead{native_type.cpp_name}({exchange}, {words}, {offset})"

        if native_type.record_element is not None:
            return f"{references}.readPacked({offset}, {self.packed_reader(native_type, exchange)})"

        if native_type.set_key is not None:
            decoder = "decodeMap" if native_type.map_value is not None else "decodeSet"
            return f"{decoder}({references}.readPacked({offset}, {self.packed_reader(native_type, exchange)}))"

        if native_type.array_element is not None:
            # Every element of an enum or flags list native code returns is checked, so an unknown value fails as an invalid descriptor.
            if native_type.array_element.nominal:
                return f"{references}.readCheckedList({offset}, {WasmProfile.array_kind(native_type)}, polyglueRequire{native_type.array_element.cpp_name})"

            reader = "readScalarList" if native_type.identity[0] == "list" else "readArray"
            return f"{references}.{reader}({offset}, {WasmProfile.array_kind(native_type)})"

        if native_type.list_element is not None:
            return f"{references}.readValueList({offset}, {WasmProfile.is_text_list(native_type)})"

        if native_type.value_kind:
            reader = "readText" if native_type.value_kind == "POLYGLUE_VALUE_UTF8" else "readBytes"
            return f"{references}.{reader}({offset})"

        if native_type.nominal:
            signed = "true" if native_type.nominal == "enum" else "false"
            return f"polyglueRequire{native_type.cpp_name}(decodeInteger({words}[{offset}], 32, {signed}))"

        if native_type.temporal == "date":
            return f"PolyGlueDate.decode({words}[{offset}])"

        if native_type.uuid:
            return f"decodeUuid({words}[{offset}], {words}[{offset} + 1])"

        if native_type.temporal:
            return f"decodeInteger({words}[{offset}], 64, true)"

        width, signed = TYPES[native_type.c_name]
        return f"decodeInteger({words}[{offset}], {width}, {signed})"

    # The codec of a packed list, set or map: the element width and byte slots, a writer and a reader. A map entry is its key followed by its value.
    def packed_codec(self, native_type: NativeType, invalid: str, exchange: str) -> str:
        if native_type.record_element is not None:
            element = native_type.record_element
            write = self.encode(element, "polyglueItem", "polyglueWords", 0, "polyglueValues", invalid, exchange)
            return f"{{ width: {self.layout.width(element)}, slots: [{', '.join(map(str, self.layout.element_slots(element)))}], write: (polyglueItem, polyglueWords, polyglueValues) => {{ {write} }}, read: null }}"

        assert native_type.set_key is not None
        key_width = self.layout.width(native_type.set_key)
        item = "polyglueItem[0]" if native_type.map_value is not None else "polyglueItem"
        write = self.encode(native_type.set_key, item, "polyglueWords", 0, "polyglueValues", invalid, exchange)

        if native_type.map_value is not None:
            write += " " + self.encode(native_type.map_value, "polyglueItem[1]", "polyglueWords", key_width, "polyglueValues", invalid, exchange)

        return f"{{ width: {self.layout.entry_width(native_type)}, slots: [{', '.join(map(str, self.layout.entry_slots(native_type)))}], write: (polyglueItem, polyglueWords, polyglueValues) => {{ {write} }}, read: null }}"

    def packed_reader(self, native_type: NativeType, exchange: str) -> str:
        if native_type.record_element is not None:
            element = native_type.record_element
            read = self.decode(element, "polyglueWords", 0, "polyglueValues", exchange)
            return f"{{ width: {self.layout.width(element)}, slots: [{', '.join(map(str, self.layout.element_slots(element)))}], write: null, read: (polyglueWords, polyglueValues) => {read} }}"

        assert native_type.set_key is not None
        key = self.decode(native_type.set_key, "polyglueWords", 0, "polyglueValues", exchange)

        if native_type.map_value is not None:
            value = self.decode(native_type.map_value, "polyglueWords", self.layout.width(native_type.set_key), "polyglueValues", exchange)
            key = f"[{key}, {value}]"

        return f"{{ width: {self.layout.entry_width(native_type)}, slots: [{', '.join(map(str, self.layout.entry_slots(native_type)))}], write: null, read: (polyglueWords, polyglueValues) => {key} }}"

    # A result is checked once, then its tag word is written and its active branch after it.
    def encode_result(self, native_type: NativeType, value: str, words: str, offset: str | int, references: str, invalid: str, exchange: str = "polyglueExchange") -> str:
        success, failure = native_type.result_arguments
        branch = offset + 1 if isinstance(offset, int) else f"{offset} + 1"
        succeeded = "" if success.c_name == "void" else " " + self.encode(success, "polyglueResult.value", words, branch, references, invalid, exchange)
        failed = self.encode(failure, "polyglueResult.error", words, branch, references, invalid, exchange)
        return f"{{ const polyglueResult = requireResult({value}); if (polyglueResult.ok) {{ {words}[{offset}] = 0n;{succeeded} }} else {{ {words}[{offset}] = 1n; {failed} }} }}"

    def decode_result(self, native_type: NativeType, words: str, offset: str | int, references: str, exchange: str = "polyglueExchange") -> str:
        success, failure = native_type.result_arguments
        branch = offset + 1 if isinstance(offset, int) else f"{offset} + 1"
        succeeded = "{ ok: true }" if success.c_name == "void" else f"{{ ok: true, value: {self.decode(success, words, branch, references, exchange)} }}"
        failed = f"{{ ok: false, error: {self.decode(failure, words, branch, references, exchange)} }}"
        return f"decodeResult({words}[{offset}], () => globalThis.Object.freeze({succeeded}), () => globalThis.Object.freeze({failed}))"

    # A constant is a frozen value, and a list, array or bytes constant is a frozen JavaScript array, so no caller mutates shared storage.
    @staticmethod
    def constant_value(native_type: NativeType, value: SourceValue) -> str:
        payload = value.payload

        if isinstance(value, CollectionValue):
            element = native_type.array_element or native_type.list_element
            assert element is not None and isinstance(payload, tuple)
            items = ", ".join(WasmProfile.constant_value(element, item) for item in payload)
            return f"globalThis.Object.freeze([{items}])"

        if payload is None:
            return "null"

        assert isinstance(payload, int | bytes)
        native_type = native_type.optional_payload or native_type

        if native_type.value_kind == "POLYGLUE_VALUE_BYTES":
            assert isinstance(payload, bytes)
            return f"globalThis.Object.freeze([{', '.join(str(byte) for byte in payload)}])"

        if isinstance(payload, bytes):
            return json.dumps(payload.decode("utf-8"))

        if native_type.float_width:
            return repr(float_from_bits(payload, native_type.float_width))

        if native_type.boolean:
            return "true" if payload else "false"

        if native_type.c_name in {"int64_t", "uint64_t"}:
            return f"{payload}n"

        return str(payload)

    def constant_type(self, native_type: NativeType) -> str:
        element = native_type.array_element or native_type.list_element
        single = native_type.optional_payload or native_type

        if element is not None and native_type.identity[0] != "list":
            return f"globalThis.ReadonlyArray<{self.js_type(element)}>"

        if single.value_kind == "POLYGLUE_VALUE_BYTES":
            return f"globalThis.ReadonlyArray<number>{' | null' if native_type.optional_payload is not None else ''}"

        return self.js_type(native_type)

    @staticmethod
    def array_kind(native_type: NativeType) -> str:
        element = native_type.array_element
        assert element is not None

        # An enum element crosses as a signed 32-bit integer and a flags element as an unsigned bit mask.
        if element.nominal:
            return '"Int32Array"' if element.nominal == "enum" else '"Uint32Array"'

        return '"bool"' if element.boolean else f'"{WASM_ARRAY_TYPES[element.identity[0]]}"'

    def scalar_list_codec(self, native_type: NativeType) -> tuple[str, str]:
        element = native_type.array_element
        assert element is not None
        return WasmProfile.array_kind(native_type), f"(item) => {self.validate(element, 'item')}"

    # A record keeps its mutable members private and hands out copies, so no caller mutates a frozen record through shared storage.
    def copy_value(self, native_type: NativeType, value: str) -> str:
        if native_type.optional_payload is not None:
            present = self.copy_value(native_type.optional_payload, value)
            return value if present == value else f"{value} === null ? null : {present}"

        if native_type.record_element is not None:
            item = self.copy_value(native_type.record_element, "item")
            return f"{value}.slice()" if item == "item" else f"{value}.map((item) => {item})"

        if native_type.set_key is not None:
            if native_type.map_value is None:
                return f"new globalThis.Set({value})"

            item = self.copy_value(native_type.map_value, "item")
            return f"new globalThis.Map({value})" if item == "item" else f"new globalThis.Map(globalThis.Array.from({value}, ([key, item]) => [key, {item}]))"

        if native_type.value_kind == "POLYGLUE_VALUE_BYTES":
            return f"new globalThis.Uint8Array({value})"

        if native_type.value_kind == "POLYGLUE_LIST_BYTES":
            return f"{value}.map((item) => new globalThis.Uint8Array(item))"

        if native_type.list_element is not None or (native_type.array_element is not None and native_type.identity[0] == "list"):
            return f"{value}.slice()"

        if native_type.array_element is not None:
            return f"new {self.js_type(native_type)}({value})"

        return value

    # The function that copies a payload with mutable storage, or null for one that cannot change.
    def copier(self, native_type: NativeType) -> str:
        copied = self.copy_value(native_type, "item")
        return "null" if copied == "item" else f"(item) => {copied}"

    # The object of one variant case. A payload with mutable storage reads as a copy, so no caller changes the variant through it.
    def case_value(self, case: NativeField, payload: str) -> str:
        if case.type.c_name == "void":
            return f'globalThis.Object.freeze({{ tag: "{case.cpp_name}" }})'

        if self.copies_member(case.type):
            return f'protectedPayload({{ tag: "{case.cpp_name}" }}, "value", {payload}, {self.copier(case.type)})'

        return f'globalThis.Object.freeze({{ tag: "{case.cpp_name}", value: {payload} }})'

    def protects_cases(self, plan: NativePlan) -> bool:
        return any(self.copies_member(case.type) for record in plan.records if record.type.variant for case in record.fields)

    @staticmethod
    def is_text_list(native_type: NativeType) -> str:
        return "true" if native_type.value_kind == "POLYGLUE_LIST_UTF8" else "false"

    def copies_member(self, native_type: NativeType) -> bool:
        return self.copy_value(native_type, "value") != "value"
