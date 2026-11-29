from polyglue.native_field import NativeField
from polyglue.native_plan import NativePlan
from polyglue.native_type import NativeType
from polyglue.semantic_error import SemanticError
from polyglue.source_span import SourceSpan

_MAX_WORDS = 256


class WordLayout:
    def __init__(self, plan: NativePlan, span: SourceSpan, target: str) -> None:
        self.records = {}
        self.record_booleans: dict[str, tuple[int, ...]] = {}

        for record in plan.records:
            self.records[record.type.c_name] = self.checked_width(record.fields, span, target)
            self.record_booleans[record.type.c_name] = self.field_booleans(record.fields)

        for interface in plan.interfaces:
            for operation in interface.operations:
                self.checked_width(operation.arguments, span, target)

    def width(self, native_type: NativeType) -> int:
        if native_type.record:
            return self.records[native_type.c_name]

        return int(native_type.c_name != "void")

    def fields(self, fields: tuple[NativeField, ...]) -> list[tuple[NativeField, int]]:
        offset = 0
        result = []

        for field in fields:
            result.append((field, offset))
            offset += self.width(field.type)

        return result

    def field_width(self, fields: tuple[NativeField, ...]) -> int:
        return sum(self.width(field.type) for field in fields)

    def boolean_offsets(self, native_type: NativeType) -> tuple[int, ...]:
        if native_type.boolean:
            return (0,)

        return self.record_booleans.get(native_type.c_name, ())

    def field_booleans(self, fields: tuple[NativeField, ...]) -> tuple[int, ...]:
        return tuple(offset + leaf for field, offset in self.fields(fields) for leaf in self.boolean_offsets(field.type))

    def checked_width(self, fields: tuple[NativeField, ...], span: SourceSpan, target: str) -> int:
        width = self.field_width(fields)

        if width > _MAX_WORDS:
            raise SemanticError(f"{target}_BRIDGE_LIMIT", f"{target} bridge values may contain at most {_MAX_WORDS} scalar fields", span)

        return width
