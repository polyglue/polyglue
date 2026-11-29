import json
from hashlib import sha256

from jinja2 import Environment

from polyglue.native_plan import NativePlan
from polyglue.native_type import NativeType
from polyglue.semantic_error import SemanticError
from polyglue.source_span import SourceSpan
from polyglue.word_layout import WordLayout

_TYPES = {f"{prefix}int{width}_t": (width, signed) for prefix, signed in (("", "true"), ("u", "false")) for width in (8, 16, 32, 64)}
_RESERVED_TYPES = {"BigInt", "BigUint64Array", "Bindings", "Context", "Error", "Object", "PolyGlueError", "ProviderOwner", "TypeError", "WasmBridge", "WeakSet"}


class WasmProfile:
    def __init__(self, plan: NativePlan, span: SourceSpan) -> None:
        self.layout = WordLayout(plan, span, "WASM")
        records = [(record.type.identity, [(field.logical_name, field.type.identity) for field in record.fields]) for record in plan.records]
        interfaces = [interface.contract.hex() for interface in plan.interfaces]
        descriptor = json.dumps((plan.module, records, interfaces), separators=(",", ":")).encode("ascii")
        digest = sha256(descriptor).digest()
        self.contract = tuple(int.from_bytes(digest[index : index + 8], "little") for index in range(0, len(digest), 8))

        names = {record.type.cpp_name for record in plan.records} | {interface.cpp_name for interface in plan.interfaces}
        conflicts = names & _RESERVED_TYPES

        if conflicts:
            raise SemanticError("WASM_NAME_COLLISION", f"WebAssembly bindings reserve the JavaScript type name: {min(conflicts)}", span)

        for interface in plan.interfaces:
            for operation in interface.operations:
                if operation.cpp_name in {"close", "then"}:
                    raise SemanticError("WASM_NAME_COLLISION", f"WebAssembly bindings reserve the JavaScript method name: {operation.cpp_name}", span)

    def render(self, environment: Environment, plan: NativePlan) -> dict[str, bytes]:
        return {f"polyglue-wasm.{extension}": environment.get_template(f"wasm/bindings.{extension}.jinja").render(plan=plan, profile=self).encode("utf-8") for extension in ("cpp", "mjs", "d.mts")}

    @staticmethod
    def js_type(native_type: NativeType) -> str:
        if native_type.record:
            return native_type.cpp_name

        if native_type.c_name == "void":
            return "void"

        return "bigint" if _TYPES[native_type.c_name][0] == 64 else "number"

    @staticmethod
    def validate(native_type: NativeType, value: str) -> str:
        if native_type.record:
            return f'requireRecord({value}, _pg{native_type.cpp_name}Instances, "{native_type.cpp_name}")'

        width, signed = _TYPES[native_type.c_name]
        return f"requireInteger({value}, {width}, {signed})"

    def encode(self, native_type: NativeType, value: str, words: str, offset: str | int) -> str:
        if native_type.record:
            return f"_pgWrite{native_type.cpp_name}({value}, {words}, {offset})"

        return f"{words}[{offset}] = BigInt.asUintN(64, BigInt({self.validate(native_type, value)}))"

    @staticmethod
    def decode(native_type: NativeType, words: str, offset: str | int) -> str:
        if native_type.record:
            return f"_pgRead{native_type.cpp_name}({words}, {offset})"

        width, signed = _TYPES[native_type.c_name]
        return f"decodeInteger({words}[{offset}], {width}, {signed})"
