from polyglue.native_field import NativeField
from polyglue.native_plan import NativePlan
from polyglue.native_type import NativeType
from polyglue.semantic_error import SemanticError
from polyglue.source_span import SourceSpan

MAX_WORDS = 256


class WordLayout:
    def __init__(self, plan: NativePlan, span: SourceSpan, target: str) -> None:
        self.records = {}
        self.record_checks: dict[str, tuple[tuple[int, int], ...]] = {}
        self.record_byte_slots: dict[str, tuple[tuple[int, str, str], ...]] = {}

        for record in plan.records:
            if record.type.variant:
                self.add_variant(record.type, record.fields, span, target)
                continue

            self.records[record.type.c_name] = self.checked_width(record.fields, span, target)
            self.record_checks[record.type.c_name] = self.field_checks(record.fields)
            self.record_byte_slots[record.type.c_name] = self.field_byte_slots(record.fields)

        for interface in plan.interfaces:
            for operation in interface.operations:
                self.checked_width(operation.arguments, span, target)
                self.check_width(self.width(operation.result), span, target)

    # A variant crosses as its tag word followed by the active case, so its width is the widest case and its byte slots are those of every case after the tag.
    def add_variant(self, variant: NativeType, cases: tuple[NativeField, ...], span: SourceSpan, target: str) -> None:
        payloads = [case.type for case in cases if case.type.c_name != "void"]
        width = 1 + max((self.width(payload) for payload in payloads), default=0)
        self.check_width(width, span, target)
        self.records[variant.c_name] = width
        self.record_checks[variant.c_name] = ((0, len(cases) - 1),)
        self.record_byte_slots[variant.c_name] = tuple((index + 1, f".payload.{case.c_member}{path}", kind) for case in cases if case.type.c_name != "void" for index, path, kind in self.byte_slots(case.type))

    def width(self, native_type: NativeType) -> int:
        if native_type.optional_payload is not None:
            return 1 + self.width(native_type.optional_payload)

        if native_type.result_arguments:
            return 1 + max(self.width(branch) for branch in native_type.result_arguments)

        if native_type.record:
            return self.records[native_type.c_name]

        # An interface reference crosses as the four words of its owner token, a weak reference as the four words of its weak ticket, a cancellation token as the four words of the token a call borrows, a stream as the four words of its source ticket and a buffer as the four words of the DataRef owner whose storage a view borrows.
        if native_type.interface or native_type.cancellation or native_type.stream or native_type.buffer or native_type.weak_target is not None:
            return 4

        # A uuid crosses as two words, bytes 0 to 7 and then bytes 8 to 15, each most significant byte first.
        if native_type.uuid:
            return 2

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

    def checks(self, native_type: NativeType) -> tuple[tuple[int, int], ...]:
        if native_type.boolean:
            return ((0, 1),)

        if native_type.float_width == 32 or native_type.nominal:
            return ((0, (1 << 32) - 1),)

        return self.record_checks.get(native_type.c_name, ())

    def field_checks(self, fields: tuple[NativeField, ...]) -> tuple[tuple[int, int], ...]:
        return tuple((offset + leaf, maximum) for field, offset in self.fields(fields) for leaf, maximum in self.checks(field.type))

    def byte_slots(self, native_type: NativeType) -> tuple[tuple[int, str, str], ...]:
        if native_type.optional_payload is not None:
            return tuple((index + 1, f".value{path}", kind) for index, path, kind in self.byte_slots(native_type.optional_payload))

        if native_type.result_arguments:
            names = ("success", "failure")
            return tuple((index + 1, f".payload.{name}{path}", kind) for name, branch in zip(names, native_type.result_arguments, strict=True) for index, path, kind in self.byte_slots(branch))

        if native_type.value_kind:
            return ((0, "", native_type.value_kind),)

        return self.record_byte_slots.get(native_type.c_name, ())

    def field_byte_slots(self, fields: tuple[NativeField, ...]) -> tuple[tuple[int, str, str], ...]:
        return tuple((offset + index, f".{field.c_name}{path}", kind) for field, offset in self.fields(fields) for index, path, kind in self.byte_slots(field.type))

    def checked_width(self, fields: tuple[NativeField, ...], span: SourceSpan, target: str) -> int:
        width = self.field_width(fields)
        self.check_width(width, span, target)
        return width

    @staticmethod
    def check_width(width: int, span: SourceSpan, target: str) -> None:
        if width > MAX_WORDS:
            raise SemanticError(f"{target}_BRIDGE_LIMIT", f"{target} bridge values may contain at most {MAX_WORDS} scalar fields", span)
