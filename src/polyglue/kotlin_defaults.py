from dataclasses import replace

from polyglue.collection_value import CollectionValue
from polyglue.jvm_defaults import JvmDefaults
from polyglue.native_field import NativeField

KOTLIN_ARRAY_ELEMENTS = {"bool": "Boolean", "float32": "Float", "float64": "Double"} | {f"{prefix}int{width}": unsigned + name for prefix, unsigned in (("", ""), ("u", "U")) for width, name in ((8, "Byte"), (16, "Short"), (32, "Int"), (64, "Long"))}


# The value of a default or a constant in Kotlin, where a number takes the type of its declaration.
class KotlinDefaults(JvmDefaults):
    def value(self, field: NativeField) -> str:
        assert field.default is not None
        native_type = field.type.optional_payload or field.type
        payload = field.default.payload

        if payload is None:
            return "null"

        if isinstance(field.default, CollectionValue):
            element = native_type.array_element or native_type.list_element
            assert element is not None
            values = ", ".join(self.value(replace(field, type=element, default=value)) for value in field.default.payload)
            return f"listOf({values})" if native_type.identity[0] == "list" else f"{KOTLIN_ARRAY_ELEMENTS[element.identity[0]].lower()}ArrayOf({values})"

        # A byte of Kotlin is signed, so each one above 127 is written as its two's complement value.
        if isinstance(payload, bytes) and native_type.value_kind == "POLYGLUE_VALUE_BYTES":
            return f"byteArrayOf({', '.join(str(byte - 256 if byte > 127 else byte) for byte in payload)})"

        shared = self.shared(native_type, payload)

        if shared is not None:
            return shared

        assert isinstance(payload, int)
        kind = native_type.identity[0]
        return self.long(payload) if kind == "int64" else f"{payload}{'uL' if kind == 'uint64' else 'u' if kind.startswith('uint') else ''}"
