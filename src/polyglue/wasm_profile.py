import json

from jinja2 import Environment

from polyglue.collection_value import CollectionValue, SourceValue
from polyglue.native_contract import contract_words
from polyglue.native_defaults import WASM_ARRAY_TYPES, float_from_bits, wasm_default
from polyglue.native_operation import NativeOperation
from polyglue.native_plan import NativePlan
from polyglue.native_type import NativeType
from polyglue.semantic_error import SemanticError
from polyglue.source_span import SourceSpan
from polyglue.word_layout import WordLayout

TYPES = {f"{prefix}int{width}_t": (width, signed) for prefix, signed in (("", "true"), ("u", "false")) for width in (8, 16, 32, 64)}
TIME_HELPERS = {"PolyGlueDate", "PolyGlueTimestamp"}
BRIDGE_NAMES = {"Array", "BigInt", "Bindings", "Context", "Error", "ImplementableServiceType", "Map", "Object", "PolyGlueError", "ProviderOwner", "ReadonlyArray", "ServiceObservation", "ServiceType", "Services", "TypeError", "WasmBridge", "WeakMap", "WeakSet", "services"}
RESERVED_TYPES = BRIDGE_NAMES | TIME_HELPERS | set(WASM_ARRAY_TYPES.values())


class WasmProfile:
    def __init__(self, plan: NativePlan, span: SourceSpan) -> None:
        self.layout = WordLayout(plan, span, "WASM")
        self.contract = contract_words(plan)

        names = {record.type.cpp_name for record in plan.records} | {interface.cpp_name for interface in plan.interfaces} | {definition.type.cpp_name for definition in plan.enums}
        conflicts = names & RESERVED_TYPES

        if conflicts:
            raise SemanticError("WASM_NAME_COLLISION", f"WebAssembly bindings reserve the JavaScript type name: {min(conflicts)}", span)

        for interface in plan.interfaces:
            if interface.statics_of:
                continue

            for operation in interface.operations:
                if operation.cpp_name in {"close", "then"}:
                    raise SemanticError("WASM_NAME_COLLISION", f"WebAssembly bindings reserve the JavaScript method name: {operation.cpp_name}", span)

            # The static operations live on the object that also names the service slot, so they cannot use its name property.
            for operation in interface.statics:
                if operation.cpp_name in {"name", "then"}:
                    raise SemanticError("WASM_NAME_COLLISION", f"WebAssembly bindings reserve the JavaScript static name: {operation.cpp_name}", span)

    def render(self, environment: Environment, plan: NativePlan) -> dict[str, bytes]:
        environment.filters["wasm_default"] = wasm_default
        return {f"polyglue-wasm.{extension}": environment.get_template(f"wasm/bindings.{extension}.jinja").render(plan=plan, profile=self).encode("utf-8") for extension in ("cpp", "mjs", "d.mts")}

    @staticmethod
    def js_type(native_type: NativeType) -> str:
        if native_type.optional_payload is not None:
            return f"{WasmProfile.js_type(native_type.optional_payload)} | null"

        if native_type.boolean:
            return "boolean"

        if native_type.float_width:
            return "number"

        if native_type.result_arguments:
            success, failure = native_type.result_arguments
            value = "" if success.c_name == "void" else f"; readonly value: {WasmProfile.js_type(success)}"
            return f"{{ readonly ok: true{value} }} | {{ readonly ok: false; readonly error: {WasmProfile.js_type(failure)} }}"

        if native_type.array_element is not None:
            if native_type.identity[0] == "list":
                return f"ReadonlyArray<{WasmProfile.js_type(native_type.array_element)}>"

            return WASM_ARRAY_TYPES[native_type.array_element.identity[0]]

        if native_type.list_element is not None:
            return f"ReadonlyArray<{WasmProfile.js_type(native_type.list_element)}>"

        if native_type.value_kind:
            return "string" if native_type.value_kind == "POLYGLUE_VALUE_UTF8" else "Uint8Array"

        if native_type.record or native_type.nominal or native_type.interface:
            return native_type.cpp_name

        if native_type.c_name == "void":
            return "void"

        # A date is a calendar wrapper, and a timestamp and a duration are exact bigint microseconds and nanoseconds.
        if native_type.temporal:
            return "PolyGlueDate" if native_type.temporal == "date" else "bigint"

        return "bigint" if TYPES[native_type.c_name][0] == 64 else "number"

    # A returned interface reference is a proxy that the caller closes.
    @staticmethod
    def js_result_type(native_type: NativeType) -> str:
        if native_type.interface:
            return f"{native_type.cpp_name} & {{ close(): void }}"

        return WasmProfile.js_type(native_type)

    @staticmethod
    def lends(operation: NativeOperation) -> bool:
        return any(argument.type.captures_providers for argument in operation.arguments)

    # A call that passes interface references, directly or inside a value, keeps an exchange that decides their ownership.
    @staticmethod
    def exchanges(operation: NativeOperation) -> bool:
        return operation.result.captures_providers or any(argument.type.captures_providers for argument in operation.arguments)

    @staticmethod
    def call_arguments(operation: NativeOperation, receiver: bool) -> str:
        names = ["token"] if receiver else []
        names += [f"argument{index}" for index in range(1, len(operation.arguments) + 1)]

        if operation.result.c_name != "void":
            names.append("&value")

        return ", ".join(names)

    @staticmethod
    def validate(native_type: NativeType, value: str) -> str:
        if native_type.optional_payload is not None:
            present = WasmProfile.validate(native_type.optional_payload, value)
            return f"{value} === null ? null : {present}"

        if native_type.boolean:
            return f"requireBoolean({value})"

        if native_type.float_width:
            return f"requireFloat({value}, {native_type.float_width})"

        if native_type.array_element is not None:
            if native_type.identity[0] == "list":
                kind, check = WasmProfile.scalar_list_codec(native_type)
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
            return f'requireRecord({value}, polyglue{native_type.cpp_name}Instances, "{native_type.cpp_name}")'

        # A reference is checked when it is written, because a JavaScript implementation and a proxy are both valid values.
        if native_type.interface:
            return f'requireObject({value}, "{native_type.cpp_name}")'

        if native_type.nominal:
            return f"polyglueRequire{native_type.cpp_name}({value})"

        if native_type.temporal == "date":
            return f"PolyGlueDate.require({value})"

        if native_type.temporal:
            return f"requireInteger({value}, 64, true)"

        width, signed = TYPES[native_type.c_name]
        return f"requireInteger({value}, {width}, {signed})"

    def encode(self, native_type: NativeType, value: str, words: str, offset: str | int, references: str, invalid: str, exchange: str = "polyglueExchange") -> str:
        # A result is only a direct operation result, so its tag is always the first word.
        if native_type.result_arguments:
            return self.encode_result(native_type, value, words, references, invalid, exchange)

        if native_type.optional_payload is not None:
            payload = self.encode_value(native_type.optional_payload, "polygluePayload", words, f"{offset} + 1", references, invalid, exchange)
            return f"{{ const polygluePayload = {value}; if (polygluePayload === null) {{ {words}[{offset}] = 0n; }} else {{ {words}[{offset}] = 1n; {payload}; }} }}"

        return self.encode_value(native_type, value, words, offset, references, invalid, exchange) + ";"

    def encode_value(self, native_type: NativeType, value: str, words: str, offset: str | int, references: str, invalid: str, exchange: str = "polyglueExchange") -> str:
        # The exchange decides the ownership: a caller lends a reference for the call, and a JavaScript implementation hands its result over to native code.
        if native_type.interface:
            return f"{words}.set(polyglueWrite{native_type.cpp_name}({exchange}, {value}), {offset})"

        if native_type.record:
            payload = f", {references}, {invalid}" if native_type.owned_name else ""
            handles = f", {exchange}" if native_type.captures_providers else ""
            return f"polyglueWrite{native_type.cpp_name}({value}, {words}, {offset}{payload}{handles})"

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
            return f"{words}[{offset}] = BigInt.asUintN(32, BigInt({self.validate(native_type, value)}))"

        if native_type.temporal == "date":
            return f"{words}[{offset}] = BigInt.asUintN(64, BigInt({self.validate(native_type, value)}.epochDays))"

        return f"{words}[{offset}] = BigInt.asUintN(64, BigInt({self.validate(native_type, value)}))"

    @staticmethod
    def decode(native_type: NativeType, words: str, offset: str | int, references: str, exchange: str = "polyglueExchange") -> str:
        if native_type.result_arguments:
            return WasmProfile.decode_result(native_type, words, references, exchange)

        if native_type.optional_payload is not None:
            payload = WasmProfile.decode(native_type.optional_payload, words, f"{offset} + 1", references, exchange)
            return f"decodeOptional({words}[{offset}], () => {payload})"

        if native_type.boolean:
            return f"decodeBoolean({words}[{offset}])"

        if native_type.float_width:
            return f"decodeFloat({words}[{offset}], {native_type.float_width})"

        if native_type.record:
            payload = f", {references}" if native_type.owned_name else ""
            handles = f", {exchange}" if native_type.captures_providers else ""
            return f"polyglueRead{native_type.cpp_name}({words}, {offset}{payload}{handles})"

        # The exchange decides the ownership: a caller adopts the owner a call returns, and a JavaScript implementation retains an argument native code lends for its call.
        if native_type.interface:
            return f"polyglueRead{native_type.cpp_name}({exchange}, {words}, {offset})"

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

        if native_type.temporal:
            return f"decodeInteger({words}[{offset}], 64, true)"

        width, signed = TYPES[native_type.c_name]
        return f"decodeInteger({words}[{offset}], {width}, {signed})"

    # A result is checked once, then its active branch is written after the tag word.
    def encode_result(self, native_type: NativeType, value: str, words: str, references: str, invalid: str, exchange: str = "polyglueExchange") -> str:
        success, failure = native_type.result_arguments
        succeeded = "" if success.c_name == "void" else " " + self.encode(success, "polyglueResult.value", words, 1, references, invalid, exchange)
        failed = self.encode(failure, "polyglueResult.error", words, 1, references, invalid, exchange)
        return f"{{ const polyglueResult = requireResult({value}); if (polyglueResult.ok) {{ {words}[0] = 0n;{succeeded} }} else {{ {words}[0] = 1n; {failed} }} }}"

    @staticmethod
    def decode_result(native_type: NativeType, words: str, references: str, exchange: str = "polyglueExchange") -> str:
        success, failure = native_type.result_arguments
        succeeded = "{ ok: true }" if success.c_name == "void" else f"{{ ok: true, value: {WasmProfile.decode(success, words, 1, references, exchange)} }}"
        failed = f"{{ ok: false, error: {WasmProfile.decode(failure, words, 1, references, exchange)} }}"
        return f"decodeResult({words}[0], () => Object.freeze({succeeded}), () => Object.freeze({failed}))"

    # A constant is a frozen value, and a list or array constant is a frozen JavaScript array, so no caller mutates shared storage.
    @staticmethod
    def constant_value(native_type: NativeType, value: SourceValue) -> str:
        payload = value.payload

        if isinstance(value, CollectionValue):
            element = native_type.array_element or native_type.list_element
            assert element is not None and isinstance(payload, tuple)
            items = ", ".join(WasmProfile.constant_value(element, item) for item in payload)
            return f"Object.freeze([{items}])"

        assert isinstance(payload, int | bytes)

        if isinstance(payload, bytes):
            return json.dumps(payload.decode("utf-8"))

        if native_type.float_width:
            return repr(float_from_bits(payload, native_type.float_width))

        if native_type.boolean:
            return "true" if payload else "false"

        if native_type.c_name in {"int64_t", "uint64_t"}:
            return f"{payload}n"

        return str(payload)

    @staticmethod
    def constant_type(native_type: NativeType) -> str:
        element = native_type.array_element or native_type.list_element

        if element is not None and native_type.identity[0] != "list":
            return f"ReadonlyArray<{WasmProfile.js_type(element)}>"

        return WasmProfile.js_type(native_type)

    @staticmethod
    def array_kind(native_type: NativeType) -> str:
        element = native_type.array_element
        assert element is not None

        # An enum element crosses as a signed 32-bit integer and a flags element as an unsigned bit mask.
        if element.nominal:
            return '"Int32Array"' if element.nominal == "enum" else '"Uint32Array"'

        return '"bool"' if element.boolean else f'"{WASM_ARRAY_TYPES[element.identity[0]]}"'

    @staticmethod
    def scalar_list_codec(native_type: NativeType) -> tuple[str, str]:
        element = native_type.array_element
        assert element is not None
        return WasmProfile.array_kind(native_type), f"(item) => {WasmProfile.validate(element, 'item')}"

    @staticmethod
    def copy_expression(native_type: NativeType, value: str) -> str:
        payload = native_type.optional_payload or native_type

        if payload.value_kind == "POLYGLUE_LIST_BYTES":
            return f"{value}.map((item) => new Uint8Array(item))"

        if payload.identity[0] == "list":
            return f"{value}.slice()"

        return f"new {WasmProfile.js_type(payload)}({value})"

    @staticmethod
    def is_text_list(native_type: NativeType) -> str:
        return "true" if native_type.value_kind == "POLYGLUE_LIST_UTF8" else "false"

    @staticmethod
    def copies_member(native_type: NativeType) -> bool:
        payload = native_type.optional_payload or native_type
        return payload.value_kind == "POLYGLUE_VALUE_BYTES" or payload.array_element is not None or payload.list_element is not None
