import json
import posixpath
import re
from collections.abc import Callable, Iterable, Mapping
from dataclasses import replace

from jinja2 import Environment

from polyglue.collection_value import CollectionValue, SourceValue
from polyglue.instance_naming import InstanceNaming
from polyglue.name_words import NAME_WORDS
from polyglue.native_defaults import WASM_ARRAY_TYPES, float_from_bits, wasm_default
from polyglue.native_field import NativeField
from polyglue.native_interface import NativeInterface
from polyglue.native_names import module_file_stem
from polyglue.native_operation import NativeOperation
from polyglue.native_plan import NativePlan
from polyglue.native_type import NativeType
from polyglue.semantic_error import SemanticError
from polyglue.source_config import valid_esm_specifier
from polyglue.source_span import SourceSpan

# A date and a time are ISO 8601 strings, a timestamp is a Date and a duration is a number of milliseconds.
TEMPORAL_TYPES = {"date": "string", "time": "string", "timestamp": "Date", "duration": "number"}
# The support declares these names, and the scripts of a module import them, so no declaration of a module takes one.
SUPPORT_NAMES = frozenset({"PolyGlueData", "PolyGlueResult", "PolyGlueWeakRef"})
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
    def __init__(self, plan: NativePlan, span: SourceSpan, *, specifiers: Mapping[tuple[str, ...], str] | None = None, folders: Mapping[tuple[str, ...], str] | None = None, implementations: str | None = None, support: str = "../support/wasm") -> None:
        # The path of each imported module from the generated scripts, and the folder of the scripts of each module whose external types this one uses.
        self.specifiers = specifiers or {}
        self.folders = folders or {}
        self.support = support
        self.implementations = implementations
        # The external types whose mapping names a host type and adapter, which the public API uses in place of the representation.
        self.adapters = plan.adapters
        self.plan = plan
        # The names the scripts of the module declare or import, which no name of the support hides.
        script = InstanceNaming.plan(plan)
        declared = {item.type.cpp_name for item in (*script.records, *script.enums)} | {interface.cpp_name for interface in script.interfaces}
        self.taken = {*declared, *(alias.cpp_name for alias in script.aliases), *(constant.cpp_name for constant in script.constants), *(native_type.cpp_name for item in script.imports for native_type in item.types)}
        # The names of the support that a script imports, by the name the script gives them.
        self.helpers: dict[str, str] = {}
        self.check_names(plan, span)
        self.host_imports, self.adapter_imports = self.external_imports(span)
        self.taken |= {name for name, _ in (*self.host_imports, *self.adapter_imports)}

    def check_names(self, plan: NativePlan, span: SourceSpan) -> None:
        def collision(message: str, name: str) -> SemanticError:
            return SemanticError("WASM_NAME_COLLISION", f"{message}. Rename it with @javascript.name", plan.place(name, span))

        for name in sorted(self.taken & SUPPORT_NAMES):
            raise collision(f"The PolyGlue support reserves the JavaScript type name: {name}", name)

        for interface in plan.interfaces:
            # Every JavaScript class has a prototype of its own.
            if any(member.cpp_name == "prototype" for member in (*interface.constants, *interface.statics)):
                raise collision(f"JavaScript classes reserve the static name prototype, which {interface.cpp_name} uses", f"{interface.cpp_name}.prototype")

            # JavaScript takes an object with a then method for a promise.
            for operation in interface.operations:
                if operation.cpp_name in {"constructor", "then"}:
                    raise collision(f"JavaScript objects reserve the method name: {interface.cpp_name}.{operation.cpp_name}", f"{interface.cpp_name}.{operation.cpp_name}")

            for operation in (*interface.operations, *interface.statics):
                self.check_parameters(f"{interface.cpp_name}.{operation.cpp_name}", operation.arguments, collision)

        for record in plan.records:
            members = {field.cpp_name for field in record.fields} & {"constructor", *(() if record.type.holds_capability else ("equals", "hashCode"))}

            for name in sorted(members):
                raise collision(f"JavaScript records reserve the member name: {record.type.cpp_name}.{name}", f"{record.type.cpp_name}.{name}")

            self.check_parameters(record.type.cpp_name, [field for field in record.fields if not field.omittable], collision)

    @staticmethod
    def check_parameters(owner: str, parameters: Iterable[NativeField], collision: Callable[[str, str], SemanticError]) -> None:
        for parameter in parameters:
            if parameter.cpp_name in RESERVED_PARAMETERS:
                raise collision(f"JavaScript cannot name a parameter with the reserved word: {parameter.cpp_name} of {owner}", f"{owner}.{parameter.cpp_name}")

    # The app's ES modules that export the host types and the adapters, as exported name and specifier. JavaScript imports a name from one module, and every imported name shares the scope of the generated scripts.
    def external_imports(self, span: SourceSpan) -> tuple[list[tuple[str, str]], list[tuple[str, str]]]:
        hosts: set[tuple[str, str]] = set()
        adapters: set[tuple[str, str]] = set()

        for identity, mapping in self.adapters.items():
            adapter = mapping.adapter
            assert adapter is not None and mapping.type is not None

            for imported, name, references in ((hosts, mapping.type, mapping.references), (adapters, adapter.type, adapter.references or mapping.references)):
                if re.fullmatch(r"[A-Za-z_$][A-Za-z0-9_$]*", name) is None or len(references) != 1 or not valid_esm_specifier(references[0]):
                    raise SemanticError("WASM_EXTERNAL_IMPORT", f"The wasm mapping of external type {'.'.join(identity)} must name {name} as an export of exactly one ES module in imports", span)

                imported.add((name, self.reached(identity[:-1], references[0])))

        names = [name for name, _ in sorted(hosts | adapters)]
        conflicts = sorted({name for name in names if name in self.taken | SUPPORT_NAMES or names.count(name) > 1})

        if conflicts:
            raise SemanticError("WASM_NAME_COLLISION", f"An external type mapping imports a JavaScript name that is already used: {conflicts[0]}", span)

        return sorted(hosts), sorted(adapters)

    # A descriptor writes a relative path from the scripts of its own module, so the scripts of another module reach the file through that folder.
    def reached(self, module: tuple[str, ...], reference: str) -> str:
        if module not in self.folders or not reference.startswith("."):
            return reference

        path = posixpath.normpath(posixpath.join(self.folders[module], reference))
        return path if path.startswith("../") else f"./{path}"

    def render(self, environment: Environment) -> dict[str, bytes]:
        # JavaScript has no generic records, so each concrete instance has a class of its own, named after its arguments.
        script = InstanceNaming.plan(self.plan)
        stem = self.plan.files.stem(module_file_stem(self.plan.module))
        files = {}

        for extension in ("mjs", "d.mts"):
            self.helpers.clear()
            files[f"js/{stem}.{extension}"] = environment.get_template(f"wasm/bindings.{extension}.jinja").render(plan=script, profile=self).encode("utf-8")

        return files

    # A name of the support under the name the script imports it by, which gets a suffix when a declaration of the module has it already.
    def helper(self, name: str) -> str:
        self.helpers[name] = self.free(name, "Type")
        return self.helpers[name]

    def free(self, name: str, suffix: str) -> str:
        while name in self.taken:
            name += suffix

        return name

    @property
    def helper_imports(self) -> str:
        return ", ".join(name if name == local else f"{name} as {local}" for name, local in sorted(self.helpers.items()))

    # A global of JavaScript, which a declaration of the module with the same name hides.
    def js_global(self, name: str) -> str:
        return f"globalThis.{name}" if name in self.taken else name

    # The modules a script imports, each with the declarations its text names.
    def dependency_imports(self, plan: NativePlan, body: str) -> list[tuple[str, list[str]]]:
        words = frozenset(re.findall(r"[\w$]+", body))
        named = ((self.specifiers[item.module], sorted(native_type.cpp_name for native_type in item.types if native_type.cpp_name in words)) for item in plan.imports)
        return [(specifier, names) for specifier, names in named if names]

    # A class comes after the class it extends.
    @staticmethod
    def ordered(interfaces: Iterable[NativeInterface]) -> list[NativeInterface]:
        return sorted(interfaces, key=lambda interface: len(interface.ancestors))

    # The external types of the module with the name of the constant that describes each one.
    def externals(self, plan: NativePlan) -> list[tuple[str, NativeType]]:
        found = {native_type.external: native_type for native_type in plan.named_types if native_type.external in self.adapters}
        return [(self.external_name(identity), native_type) for identity, native_type in sorted(found.items())]

    def external_name(self, identity: tuple[str, ...]) -> str:
        return self.free(NAME_WORDS.resolve(f"{identity[-1]}_type", "camelCase"), "Value")

    def external_description(self, native_type: NativeType) -> str:
        adapter = self.adapters[native_type.external].adapter
        assert adapter is not None
        representation = self.describe(replace(native_type, external=()))
        return f"{self.helper('external')}({representation}, (value) => {adapter.type}.{adapter.to_representation}(value), (value) => {adapter.type}.{adapter.from_representation}(value))"

    # The expression that describes a type to the support.
    def describe(self, native_type: NativeType) -> str:
        if native_type.external in self.adapters:
            return self.external_name(native_type.external)

        container = self.describe_container(native_type)

        if container is not None:
            return container

        if native_type.buffer:
            return self.helper({"view": "dataView", "mutable": "mutableDataView"}.get(native_type.buffer, "dataRef"))

        if native_type.boolean:
            return self.helper("bool")

        if native_type.float_width:
            return self.helper(f"float{native_type.float_width}")

        if native_type.value_kind:
            return self.helper("text" if native_type.value_kind == "POLYGLUE_VALUE_UTF8" else "bytes")

        if native_type.record or native_type.nominal or native_type.interface:
            return native_type.cpp_name

        return self.helper(native_type.temporal or ("uuid" if native_type.uuid else native_type.c_name.removesuffix("_t")))

    def describe_container(self, native_type: NativeType) -> str | None:
        if native_type.optional_payload is not None:
            return f"{self.helper('optional')}({self.describe(native_type.optional_payload)})"

        if native_type.result_arguments:
            success, failure = native_type.result_arguments
            return f"{self.helper('result')}({'null' if success.c_name == 'void' else self.describe(success)}, {self.describe(failure)})"

        if native_type.map_value is not None:
            assert native_type.set_key is not None
            return f"{self.helper('map')}({self.describe(native_type.set_key)}, {self.describe(native_type.map_value)})"

        parts = {"stream": native_type.stream_element, "weakRef": native_type.weak_target, "set": native_type.set_key, "list": WasmProfile.list_element(native_type), "array": native_type.array_element}
        name, element = next(((name, element) for name, element in parts.items() if element is not None), ("", None))
        return None if element is None else f"{self.helper(name)}({self.describe(element)})"

    @staticmethod
    def list_element(native_type: NativeType) -> NativeType | None:
        return native_type.record_element or native_type.list_element or (native_type.array_element if native_type.identity[0] == "list" else None)

    # The types of the parameters and of the result of a method, where both are left out when the method has none.
    def signature(self, operation: NativeOperation) -> str:
        parameters = ", ".join(self.describe(argument.type) for argument in operation.arguments)
        result = "" if operation.result.c_name == "void" else self.describe(operation.result)

        if not parameters and not result:
            return ""

        return f", [{parameters}]{f', {result}' if result else ''}"

    def described_method(self, operation: NativeOperation) -> str:
        return f'{operation.cpp_name}: {self.helper("asyncMethod" if operation.asynchronous else "method")}("{operation.function}"{self.signature(operation)})'

    # A field that a caller may leave out is an option with its default, under another local name when its own is a word of the language.
    def option(self, field: NativeField, plan: NativePlan) -> str:
        name = field.cpp_name
        return f"{name}{f': {name}Value' if name in RESERVED_PARAMETERS else ''} = {self.default(field, plan)}"

    @staticmethod
    def stored(field: NativeField) -> str:
        return f"{field.cpp_name}: {field.cpp_name}Value" if field.omittable and field.cpp_name in RESERVED_PARAMETERS else field.cpp_name

    def default(self, field: NativeField, plan: NativePlan) -> str:
        return wasm_default(field, plan.enum_member_names, self.js_global)

    def js_type(self, native_type: NativeType) -> str:
        if native_type.external in self.adapters:
            host = self.adapters[native_type.external].type
            assert host is not None
            return host

        if native_type.optional_payload is not None:
            return f"{self.js_type(native_type.optional_payload)} | null"

        if native_type.stream_element is not None:
            return f"{self.js_global('AsyncIterable')}<{self.js_type(native_type.stream_element)}>"

        if native_type.weak_target is not None:
            return f"{self.helper('PolyGlueWeakRef')}<{self.js_type(native_type.weak_target)}>"

        if native_type.result_arguments:
            success, failure = native_type.result_arguments
            return f"{self.helper('PolyGlueResult')}<{self.js_type(success)}, {self.js_type(failure)}>"

        if native_type.map_value is not None:
            assert native_type.set_key is not None
            return f"{self.js_global('ReadonlyMap')}<{self.js_type(native_type.set_key)}, {self.js_type(native_type.map_value)}>"

        if native_type.set_key is not None:
            return f"{self.js_global('ReadonlySet')}<{self.js_type(native_type.set_key)}>"

        element = WasmProfile.list_element(native_type)

        if element is not None:
            return f"readonly {self.grouped(element)}[]"

        if native_type.array_element is not None:
            return self.js_global(WASM_ARRAY_TYPES[native_type.array_element.identity[0]])

        return self.js_scalar(native_type)

    # The element of an array, which needs parentheses when its type has an operator.
    def grouped(self, native_type: NativeType) -> str:
        text = self.js_type(native_type)
        nested = native_type.optional_payload is not None or WasmProfile.list_element(native_type) is not None
        return f"({text})" if nested and native_type.external not in self.adapters else text

    def js_scalar(self, native_type: NativeType) -> str:
        if native_type.buffer:
            return self.helper("PolyGlueData")

        if native_type.boolean:
            return "boolean"

        if native_type.value_kind:
            return "string" if native_type.value_kind == "POLYGLUE_VALUE_UTF8" else self.js_global("Uint8Array")

        if native_type.record or native_type.nominal or native_type.interface:
            return native_type.cpp_name

        if native_type.temporal:
            return self.js_global("Date") if native_type.temporal == "timestamp" else TEMPORAL_TYPES[native_type.temporal]

        if native_type.uuid:
            return "string"

        return {"void": "void", "int64_t": "bigint", "uint64_t": "bigint"}.get(native_type.c_name, "number")

    def js_parameters(self, operation: NativeOperation) -> str:
        parameters = [f"{argument.cpp_name}: {self.js_type(argument.type)}" for argument in operation.arguments]

        # A caller cancels an async call with the signal of its options, as it cancels a fetch.
        if operation.asynchronous:
            names = {argument.cpp_name for argument in operation.arguments}
            name = "options"

            while name in names:
                name = f"call{name[0].upper()}{name[1:]}"

            parameters.append(f"{name}?: {{ signal?: {self.js_global('AbortSignal')} | null }}")

        return ", ".join(parameters)

    # An async operation answers with a promise of its result.
    def js_result(self, operation: NativeOperation) -> str:
        result = self.js_type(operation.result)
        return f"{self.js_global('Promise')}<{result}>" if operation.asynchronous else result

    def js_callback(self, operation: NativeOperation) -> str:
        parameters = ", ".join(f"{argument.cpp_name}: {self.js_type(argument.type)}" for argument in operation.arguments)
        return f"({parameters}) => {self.js_result(operation)}"

    # A constant is a frozen value, and a list, array or bytes constant is a frozen JavaScript array, so no caller mutates shared storage.
    def constant_value(self, native_type: NativeType, value: SourceValue, plan: NativePlan) -> str:
        payload = value.payload

        if isinstance(value, CollectionValue):
            element = native_type.array_element or native_type.list_element
            assert element is not None and isinstance(payload, tuple)
            items = ", ".join(self.constant_value(element, item, plan) for item in payload)
            return f"{self.js_global('Object')}.freeze([{items}])"

        if payload is None:
            return "null"

        assert isinstance(payload, int | bytes)
        native_type = native_type.optional_payload or native_type

        if native_type.value_kind == "POLYGLUE_VALUE_BYTES":
            assert isinstance(payload, bytes)
            return f"{self.js_global('Object')}.freeze([{', '.join(str(byte) for byte in payload)}])"

        if isinstance(payload, bytes):
            return json.dumps(payload.decode("utf-8"))

        if native_type.float_width:
            return repr(float_from_bits(payload, native_type.float_width))

        if native_type.boolean:
            return "true" if payload else "false"

        if native_type.nominal:
            member = plan.enum_member_names.get((native_type.c_name, payload))
            return str(payload) if member is None else f"{native_type.cpp_name}.{member}"

        if native_type.c_name in {"int64_t", "uint64_t"}:
            return f"{payload}n"

        return str(payload)

    def constant_type(self, native_type: NativeType) -> str:
        single = native_type.optional_payload or native_type

        if native_type.array_element is not None and native_type.identity[0] != "list":
            return f"readonly {self.js_type(native_type.array_element)}[]"

        if single.value_kind == "POLYGLUE_VALUE_BYTES":
            return f"readonly number[]{' | null' if native_type.optional_payload is not None else ''}"

        return self.js_type(native_type)
