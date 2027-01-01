from dataclasses import replace

from polyglue.collection_value import CollectionValue
from polyglue.jvm_defaults import JvmDefaults
from polyglue.native_field import NativeField

# The type Java gives each number. An unsigned one takes the next larger type.
JAVA_SCALARS = {"bool": "boolean", "int8": "byte", "int16": "short", "int32": "int", "int64": "long", "uint8": "short", "uint16": "int", "uint32": "long", "uint64": "java.math.BigInteger", "float32": "float", "float64": "double"}
SMALLEST_INTEGERS = {"int32": ("Integer", -(1 << 31)), "int64": ("Long", -(1 << 63))}


# The value of a default or a constant in Java.
class JavaDefaults(JvmDefaults):
    # Java does not box the literal of an int into a Byte or a Short, so a boxed one names its box.
    def value(self, field: NativeField, boxed: bool = False) -> str:
        assert field.default is not None
        native_type = field.type.optional_payload or field.type
        payload = field.default.payload
        boxed = boxed or field.type.optional_payload is not None

        if payload is None:
            return "null"

        if isinstance(field.default, CollectionValue):
            element = native_type.array_element or native_type.list_element
            assert element is not None
            listed = native_type.identity[0] == "list"
            values = ", ".join(self.value(replace(field, type=element, default=value), listed) for value in field.default.payload)
            return f"{self.file.name('java.util.List')}.of({values})" if listed else f"new {self.file.name(JAVA_SCALARS[element.identity[0]])}[] {{{values}}}"

        if isinstance(payload, bytes) and native_type.value_kind == "POLYGLUE_VALUE_BYTES":
            return f"new byte[] {{{', '.join(str(byte - 256 if byte > 127 else byte) for byte in payload)}}}"

        shared = self.shared(native_type, payload)

        if shared is not None:
            return shared

        assert isinstance(payload, int)
        kind = native_type.identity[0]

        if kind == "uint64":
            return f'new {self.file.name("java.math.BigInteger")}("{payload}")'

        if kind in SMALLEST_INTEGERS and payload == SMALLEST_INTEGERS[kind][1]:
            return f"{SMALLEST_INTEGERS[kind][0]}.MIN_VALUE"

        if kind in {"int64", "uint32"}:
            return f"{payload}L"

        if kind in {"int8", "int16", "uint8"}:
            primitive = JAVA_SCALARS[kind]
            literal = f"({primitive}) {payload}"
            return f"{primitive.capitalize()}.valueOf({literal})" if boxed else literal

        return str(payload)
