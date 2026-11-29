from jinja2 import Environment

from polyglue.native_field import NativeField
from polyglue.native_plan import NativePlan
from polyglue.native_type import NativeType
from polyglue.semantic_error import SemanticError
from polyglue.source_span import SourceSpan

_INTEGER_TYPES = {f"{prefix}int{width}_t": f"kotlin.{unsigned}{name}" for prefix, unsigned in (("", ""), ("u", "U")) for width, name in ((8, "Byte"), (16, "Short"), (32, "Int"), (64, "Long"))}
_RESERVED_TYPES = {"PolyGlueCallback", "PolyGlueContext", "PolyGlueProvider", "PolyGlueRuntimeError"}
_OBJECT_MEMBERS = {"clone", "finalize", "getClass", "hashCode", "notify", "notifyAll", "toString", "wait"}
_MAX_WORDS = 256
_MAX_JVM_PARAMETER_SLOTS = 240


class KotlinProfile:
    def __init__(self, plan: NativePlan, span: SourceSpan) -> None:
        self.package = f"polyglue.generated.{plan.namespace.replace('::', '.')}"
        self.package_declaration = ".".join(f"`{part}`" for part in self.package.split("."))
        self.jni_prefix = "Java_" + self.package.replace("_", "_1").replace(".", "_")
        names = _RESERVED_TYPES.copy()
        self.widths = {name: 1 for name in _INTEGER_TYPES} | {"void": 0}

        for record in plan.records:
            self.reserve(record.type.cpp_name, names, span)
            self.validate_parameters(record.fields, span)
            self.widths[record.type.c_name] = self.field_width(record.fields, span)

        for interface in plan.interfaces:
            self.reserve(interface.cpp_name, names, span)
            self.reserve(f"{interface.cpp_name}Binding", names, span)

            for operation in interface.operations:
                if operation.cpp_name in _OBJECT_MEMBERS:
                    raise SemanticError("KOTLIN_NAME_COLLISION", f"Kotlin operation conflicts with a JVM object member: {operation.cpp_name}", span)

                self.validate_parameters(operation.arguments, span)
                self.field_width(operation.arguments, span)

    def render(self, environment: Environment, plan: NativePlan) -> dict[str, bytes]:
        directory = "kotlin/" + self.package.replace(".", "/")
        record_template = environment.get_template("kotlin/record.kt.jinja")
        interface_template = environment.get_template("kotlin/interface.kt.jinja")
        binding_template = environment.get_template("kotlin/binding.kt.jinja")
        jni_template = environment.get_template("kotlin/bindings.cpp.jinja")
        files = {"polyglue-kotlin.cpp": jni_template.render(plan=plan, profile=self).encode("utf-8")}

        for record in plan.records:
            files[f"{directory}/{record.type.cpp_name}.kt"] = record_template.render(record=record, profile=self).encode("utf-8")

        for interface in plan.interfaces:
            files[f"{directory}/{interface.cpp_name}.kt"] = interface_template.render(interface=interface, profile=self).encode("utf-8")
            files[f"{directory}/{interface.cpp_name}Binding.kt"] = binding_template.render(interface=interface, profile=self).encode("utf-8")

        return files

    def fields(self, fields: tuple[NativeField, ...]) -> list[tuple[NativeField, int]]:
        offset = 0
        result = []

        for field in fields:
            result.append((field, offset))
            offset += self.widths[field.type.c_name]

        return result

    def field_width(self, fields: tuple[NativeField, ...], span: SourceSpan) -> int:
        width = self.argument_width(fields)

        if width > _MAX_WORDS:
            raise SemanticError("KOTLIN_BRIDGE_LIMIT", f"Kotlin bridge values may contain at most {_MAX_WORDS} integer fields", span)

        return width

    def argument_width(self, fields: tuple[NativeField, ...]) -> int:
        return sum(self.widths[field.type.c_name] for field in fields)

    @staticmethod
    def validate_parameters(fields: tuple[NativeField, ...], span: SourceSpan) -> None:
        slots = len(fields) + sum(field.type.c_name in {"int64_t", "uint64_t"} for field in fields)

        if slots > _MAX_JVM_PARAMETER_SLOTS:
            raise SemanticError("KOTLIN_PARAMETER_LIMIT", f"Kotlin declarations may use at most {_MAX_JVM_PARAMETER_SLOTS} JVM parameter slots", span)

    @staticmethod
    def reserve(name: str, names: set[str], span: SourceSpan) -> None:
        if name in names:
            raise SemanticError("KOTLIN_NAME_COLLISION", f"Kotlin type name is already used: {name}", span)

        names.add(name)

    @staticmethod
    def type(native_type: NativeType) -> str:
        if native_type.record:
            return native_type.cpp_name

        return _INTEGER_TYPES[native_type.c_name]

    def decode(self, native_type: NativeType, words: str, offset: str | int) -> str:
        if native_type.record:
            return f"_pgRead{native_type.cpp_name}({words}, {offset})"

        return f"{words}[{offset}].to{self.type(native_type).removeprefix('kotlin.')}()"

    @staticmethod
    def encode(native_type: NativeType, value: str, words: str, offset: str | int) -> str:
        if native_type.record:
            return f"_pgWrite{native_type.cpp_name}({value}, {words}, {offset})"

        return f"{words}[{offset}] = {value}.toLong()"
