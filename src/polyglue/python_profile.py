import keyword

from jinja2 import Environment

from polyglue.instance_naming import InstanceNaming
from polyglue.name_words import NAME_WORDS
from polyglue.native_contract import contract_words
from polyglue.native_defaults import python_default
from polyglue.native_field import NativeField
from polyglue.native_interface import NativeInterface
from polyglue.native_names import module_file_stem
from polyglue.native_operation import NativeOperation
from polyglue.native_plan import NativePlan
from polyglue.native_record import NativeRecord
from polyglue.native_type import NativeType
from polyglue.packed_list_layout import PackedListLayout
from polyglue.semantic_error import SemanticError
from polyglue.source_span import SourceSpan

# A date and a uuid are Python's own types, and the exact wrappers of the support runtime hold an instant and a duration, whose range and precision datetime and timedelta do not cover.
TEMPORAL_HINTS = {"date": "datetime.date", "timestamp": "polyglue_timestamp.PolyGlueTimestamp", "duration": "polyglue_duration.PolyGlueDuration"}
INTEGERS = {f"{prefix}int{width}_t": (width, signed) for prefix, signed in (("", True), ("u", False)) for width in (8, 16, 32, 64)}
FLOATS = {"float": 32, "double": 64}
# The members every generated proxy has, so an operation cannot take one of these names.
RESERVED_MEMBERS = frozenset({"polyglue_owned", "polyglue_release", "polyglue_service", "polyglue_stored_token", "polyglue_token", "release"})


# The Python target: a package of frozen dataclasses, enums, interface classes and service slots over one generated CPython extension. Values cross as the 64-bit words and byte slots of the shared word glue.
class PythonProfile:
    def __init__(self, plan: NativePlan, span: SourceSpan, *, binary: str, package: str | None = None, header: str | None = None) -> None:
        plan = InstanceNaming.plan(plan)
        self.span = span
        self.package = package or "_".join(plan.module)
        self.header = header or f'"{module_file_stem(plan.module)}.h"'
        # The glue of this module is a submodule of the app binary, which is a top-level extension module next to the package.
        self.glue_module = "_".join(plan.module)

        if self.package == binary:
            raise SemanticError("PYTHON_NAME_COLLISION", f"The Python package {self.package} has the name of the app binary, so Python cannot import both. Set targets.python.package or name the app binary in project.binary or module.binary", span)

        self.glue = plan
        self.members = plan.enum_member_names
        self.layout = PackedListLayout(plan, span, "PYTHON")
        self.contract = contract_words(plan)
        self.check_plan(plan)

    def render(self, environment: Environment, plan: NativePlan) -> dict[str, bytes]:
        plan = InstanceNaming.plan(plan)
        context = {"plan": plan, "profile": self}
        root = f"python/{self.package}"
        return {
            f"{module_file_stem(plan.module)}-python.cpp": environment.get_template("python/bindings.cpp.jinja").render(context).encode("utf-8"),
            f"{root}/__init__.py": b"",
            f"{root}/bindings.py": environment.get_template("python/bindings.py.jinja").render(context).encode("utf-8"),
            f"{root}/api.py": environment.get_template("python/api.py.jinja").render(context).encode("utf-8"),
        }

    # The target implements a coherent subset today. Every declaration outside it fails here with its reason, never with a partial binding.
    def check_plan(self, plan: NativePlan) -> None:
        names = {record.type.cpp_name for record in plan.records} | {definition.type.cpp_name for definition in plan.enums} | {interface.cpp_name for interface in plan.interfaces}

        for constant in plan.constants:
            self.check_name(constant.cpp_name)
            self.check_value(constant.type, nested=False)

        for record in plan.records:
            self.check_name(record.type.cpp_name)

            for field in record.fields:
                if field.type.c_name != "void":
                    self.check_value(field.type, nested=True)

                if not record.type.variant:
                    self.check_name(field.cpp_name)

            for case in record.fields if record.type.variant else ():
                self.check_generated(PythonProfile.case_name(record.type, case.cpp_name), names)

        for definition in plan.enums:
            self.check_name(definition.type.cpp_name)

            for member in definition.members:
                self.check_name(member.cpp_name)

        for interface in plan.interfaces:
            self.check_interface(interface, names)

    def check_interface(self, interface: NativeInterface, names: set[str]) -> None:
        self.check_name(interface.cpp_name)

        if interface.callback:
            raise self.unsupported(f"Python callbacks are not implemented yet: {interface.cpp_name}")

        if interface.implementable_in("python"):
            self.check_generated(f"{interface.cpp_name}Proxy", names)

        for operation in (*interface.operations, *interface.statics):
            if operation.async_contract is not None:
                raise self.unsupported(f"Python async operations are not implemented yet: {interface.cpp_name}.{operation.cpp_name}")

            self.check_name(operation.cpp_name)

            if operation.cpp_name in RESERVED_MEMBERS:
                raise SemanticError("PYTHON_NAME_COLLISION", f"{interface.cpp_name}.{operation.cpp_name} collides with a member of the generated Python proxy. Rename it with @python.name", self.span)

            for argument in operation.arguments:
                self.check_name(argument.cpp_name)
                self.check_value(argument.type, nested=False)

            if operation.result.c_name != "void":
                self.check_value(operation.result, nested=False)

    def check_generated(self, name: str, names: set[str]) -> None:
        if name in names:
            raise SemanticError("PYTHON_NAME_COLLISION", f"The generated Python name {name} collides with a declaration of the module", self.span)

    def check_name(self, name: str) -> None:
        if keyword.iskeyword(name):
            raise SemanticError("PYTHON_NAME_COLLISION", f"{name} is a Python keyword. Rename it with @python.name", self.span)

    def check_value(self, native_type: NativeType, *, nested: bool) -> None:
        if native_type.optional_payload is not None:
            if native_type.optional_payload.interface:
                raise self.unsupported("Optional interface references are not implemented for Python yet")

            self.check_value(native_type.optional_payload, nested=nested)
            return

        if native_type.interface:
            if nested:
                raise self.unsupported("Interface references inside records are not implemented for Python yet")

            return

        if native_type.record:
            return

        if native_type.boolean or native_type.float_width or native_type.nominal or native_type.temporal or native_type.uuid or native_type.c_name in INTEGERS:
            return

        if native_type.value_kind in {"POLYGLUE_VALUE_UTF8", "POLYGLUE_VALUE_BYTES"} and native_type.list_element is None and native_type.array_element is None:
            return

        raise self.unsupported(f"The Python target does not implement this type yet: {native_type.cpp_name or native_type.c_name}")

    # A module that imports another needs a shared support package and cross-package imports, which the Python target does not generate yet.
    @staticmethod
    def check_imports(plan: NativePlan, span: SourceSpan) -> None:
        if plan.imports:
            raise SemanticError("NATIVE_UNSUPPORTED", "Python bindings for modules that import other modules are not implemented yet", span)

    def unsupported(self, message: str) -> SemanticError:
        return SemanticError("NATIVE_UNSUPPORTED", message, self.span)

    # The modules the type hints of the package name: datetime, uuid and the support wrappers of an instant and a duration.
    @staticmethod
    def hint_modules(plan: NativePlan) -> set[str]:
        types = [field.type for record in plan.records for field in record.fields]
        types.extend(item for interface in plan.interfaces for operation in (*interface.operations, *interface.statics) for item in (operation.result, *(argument.type for argument in operation.arguments)))
        payloads = [native_type.optional_payload or native_type for native_type in types]
        modules = {native_type.temporal for native_type in payloads if native_type.temporal}
        return modules | ({"uuid"} if any(native_type.uuid for native_type in payloads) else set())

    # The Python literal of a declared default or constant.
    def default(self, field: NativeField) -> str:
        return python_default(field, self.members)

    # A dataclass cannot put a field without a default after one with a default, so a record with defaults takes its fields by keyword.
    @staticmethod
    def keyword_only(record: NativeRecord) -> bool:
        return any(field.default is not None for field in record.fields)

    @staticmethod
    def case_name(variant: NativeType, case: str) -> str:
        return variant.cpp_name + NAME_WORDS.resolve(case, "PascalCase")

    @staticmethod
    def provides(plan: NativePlan) -> bool:
        return any(interface.implementable_in("python") for interface in plan.interfaces)

    @staticmethod
    def proxy(interface: NativeInterface) -> str:
        return f"{interface.cpp_name}Proxy" if interface.implementable_in("python") else interface.cpp_name

    # A hint that names a generated class is a string, because Python 3.12 evaluates annotations when it defines a function or class, before a later or enclosing class exists.
    @staticmethod
    def type_hint(native_type: NativeType) -> str:
        payload = native_type.optional_payload or native_type
        hint = PythonProfile.bare_hint(native_type)
        return f'"{hint}"' if payload.interface or payload.record or payload.nominal else hint

    @staticmethod
    def bare_hint(native_type: NativeType) -> str:
        if native_type.optional_payload is not None:
            return f"{PythonProfile.bare_hint(native_type.optional_payload)} | None"

        if native_type.c_name == "void":
            return "None"

        if native_type.boolean:
            return "bool"

        if native_type.float_width:
            return "float"

        if native_type.value_kind == "POLYGLUE_VALUE_UTF8":
            return "str"

        if native_type.value_kind == "POLYGLUE_VALUE_BYTES":
            return "bytes"

        if native_type.interface or native_type.record or native_type.nominal:
            return native_type.cpp_name

        if native_type.temporal:
            return TEMPORAL_HINTS[native_type.temporal]

        if native_type.uuid:
            return "uuid.UUID"

        return "int"

    def width(self, native_type: NativeType) -> int:
        return self.layout.width(native_type)

    def slots(self, native_type: NativeType) -> bool:
        return bool(self.layout.byte_slots(native_type))

    def argument_width(self, operation: NativeOperation) -> int:
        return self.layout.field_width(operation.arguments)

    def argument_slots(self, operation: NativeOperation) -> bool:
        return bool(self.layout.field_byte_slots(operation.arguments))

    def fields(self, operation: NativeOperation) -> list[tuple[object, int]]:
        return self.layout.fields(operation.arguments)

    def record_fields(self, record: object) -> list[tuple[object, int]]:
        return self.layout.fields(record.fields)

    # The Python statement that writes one value at a word offset. Text and bytes go to the byte slot of the same index.
    def encode(self, native_type: NativeType, value: str, offset: str, mode: str = "lend") -> str:
        if native_type.optional_payload is not None:
            payload = self.encode(native_type.optional_payload, "polyglue_present", f"{offset} + 1", mode)
            lines = [f"polyglue_present = {value}", "if polyglue_present is None:", f"    words[{offset}] = 0", "else:", f"    words[{offset}] = 1", *(f"    {line}" for line in payload.splitlines())]
            return "\n".join(lines)

        if native_type.boolean:
            return f"words[{offset}] = polyglue_words.Words.encode_bool({value})"

        if native_type.float_width:
            return f"words[{offset}] = polyglue_words.Words.encode_float({value}, {native_type.float_width})"

        if native_type.value_kind == "POLYGLUE_VALUE_UTF8":
            return f"values[{offset}] = polyglue_words.Words.encode_text({value})"

        if native_type.value_kind == "POLYGLUE_VALUE_BYTES":
            return f"values[{offset}] = polyglue_words.Words.encode_bytes({value})"

        if native_type.nominal:
            return f"words[{offset}] = polyglue_write_{native_type.c_name}({value})"

        if native_type.temporal:
            return f"words[{offset}] = polyglue_words.Words.encode_{native_type.temporal}({value})"

        if native_type.uuid:
            return f"words[{offset} : {offset} + 2] = polyglue_words.Words.encode_uuid({value})"

        if native_type.record:
            return f"polyglue_write_{native_type.c_name}({value}, words, values, {offset})"

        if native_type.interface:
            return f"words[{offset} : {offset} + 4] = polyglue_{mode}_{native_type.interface}({value}, exchange)"

        width, signed = INTEGERS[native_type.c_name]
        return f"words[{offset}] = polyglue_words.Words.encode_integer({value}, {width}, {signed})"

    # The Python expression that reads one value at a word offset. A received reference is owned by a caller and borrowed by an implementation.
    def decode(self, native_type: NativeType, offset: str, owned: bool = True) -> str:
        if native_type.optional_payload is not None:
            payload = self.decode(native_type.optional_payload, f"{offset} + 1", owned)
            return f"(None if polyglue_words.Words.decode_tag(words[{offset}], 2) == 0 else {payload})"

        if native_type.boolean:
            return f"polyglue_words.Words.decode_bool(words[{offset}])"

        if native_type.float_width:
            return f"polyglue_words.Words.decode_float(words[{offset}], {native_type.float_width})"

        if native_type.value_kind == "POLYGLUE_VALUE_UTF8":
            return f"polyglue_words.Words.decode_text(values[{offset}])"

        if native_type.value_kind == "POLYGLUE_VALUE_BYTES":
            return f"polyglue_words.Words.decode_bytes(values[{offset}])"

        if native_type.nominal:
            return f"polyglue_read_{native_type.c_name}(words[{offset}])"

        if native_type.temporal:
            return f"polyglue_words.Words.decode_{native_type.temporal}(words[{offset}])"

        if native_type.uuid:
            return f"polyglue_words.Words.decode_uuid(words[{offset}], words[{offset} + 1])"

        if native_type.record:
            return f"polyglue_read_{native_type.c_name}(words, values, {offset})"

        if native_type.interface:
            return f"polyglue_receive_{native_type.interface}(polyglue_token(words, {offset}), {owned})"

        width, signed = INTEGERS[native_type.c_name]
        return f"polyglue_words.Words.decode_integer(words[{offset}], {width}, {signed})"
