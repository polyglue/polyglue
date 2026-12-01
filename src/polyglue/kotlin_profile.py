from jinja2 import Environment

from polyglue.native_defaults import KOTLIN_ARRAY_ELEMENTS, kotlin_default
from polyglue.native_field import NativeField
from polyglue.native_plan import NativePlan
from polyglue.native_type import NativeType
from polyglue.semantic_error import SemanticError
from polyglue.source_span import SourceSpan
from polyglue.word_layout import WordLayout

SCALAR_TYPES = {f"{prefix}int{width}_t": f"kotlin.{unsigned}{name}" for prefix, unsigned in (("", ""), ("u", "U")) for width, name in ((8, "Byte"), (16, "Short"), (32, "Int"), (64, "Long"))} | {"float": "kotlin.Float", "double": "kotlin.Double"}
RESERVED_TYPES = {"PolyGlueCallback", "PolyGlueContext", "PolyGlueProvider", "PolyGlueResult", "PolyGlueRuntimeError", "PolyGlueServiceObserver", "ServiceChanges", "ServiceRegistry"}
OBJECT_MEMBERS = {"clone", "close", "finalize", "getClass", "hashCode", "notify", "notifyAll", "toString", "wait"}
MAX_JVM_PARAMETER_SLOTS = 240


class KotlinProfile:
    def __init__(self, plan: NativePlan, span: SourceSpan, *, package: str | None = None) -> None:
        self.package = package if package is not None else f"polyglue.generated.{plan.namespace.replace('::', '.')}"
        self.package_declaration = ".".join(f"`{part}`" for part in self.package.split("."))
        self.jni_prefix = "Java_" + self.package.replace("_", "_1").replace(".", "_")
        self.unsigned_arrays = any(array.identity[0] == "array" and array.identity[1].startswith("uint") for array in plan.arrays)
        names = RESERVED_TYPES.copy()

        for definition in plan.enums:
            self.reserve(definition.type.cpp_name, names, span)

        for record in plan.records:
            self.reserve(record.type.cpp_name, names, span)
            self.validate_parameters(record.fields, span)

        for interface in plan.interfaces:
            if interface.statics_of:
                continue

            self.reserve(interface.cpp_name, names, span)
            self.reserve(f"{interface.cpp_name}Binding", names, span)
            self.reserve_facade(f"{interface.cpp_name}Registry", names, span)

            # A Kotlin implementation receives and returns plain values. Interface references reach Kotlin only through its own calls.
            if interface.implementable_in("kotlin") and any(item.interface for operation in interface.operations for item in (operation.result, *(argument.type for argument in operation.arguments))):
                raise SemanticError("NATIVE_UNSUPPORTED", f"A Kotlin implementation of {interface.cpp_name} cannot take or return interface references yet. Mark the interface +cpp to call it from Kotlin", span)

            for operation in interface.operations:
                if operation.cpp_name in OBJECT_MEMBERS:
                    raise SemanticError("KOTLIN_NAME_COLLISION", f"Kotlin operation conflicts with a JVM object member: {operation.cpp_name}", span)

                self.validate_parameters(operation.arguments, span)

        self.layout = WordLayout(plan, span, "KOTLIN")

    def render(self, environment: Environment, plan: NativePlan) -> dict[str, bytes]:
        environment.filters["kotlin_default"] = kotlin_default
        directory = "kotlin/" + self.package.replace(".", "/")
        record_template = environment.get_template("kotlin/record.kt.jinja")
        interface_template = environment.get_template("kotlin/interface.kt.jinja")
        binding_template = environment.get_template("kotlin/binding.kt.jinja")
        registry_template = environment.get_template("kotlin/registry.kt.jinja")
        jni_template = environment.get_template("kotlin/bindings.cpp.jinja")
        files = {"polyglue-kotlin.cpp": jni_template.render(plan=plan, profile=self).encode("utf-8")}
        members = plan.enum_member_names

        for definition in plan.enums:
            template = environment.get_template("kotlin/flags.kt.jinja" if definition.flags else "kotlin/enum.kt.jinja")
            files[f"{directory}/{definition.type.cpp_name}.kt"] = template.render(definition=definition, profile=self).encode("utf-8")

        for record in plan.records:
            files[f"{directory}/{record.type.cpp_name}.kt"] = record_template.render(record=record, profile=self, members=members).encode("utf-8")

        if plan.optionals:
            template = environment.get_template("kotlin/optionals.kt.jinja")
            files[f"{directory}/_polyglue-optionals.kt"] = template.render(plan=plan, profile=self).encode("utf-8")

        if plan.arrays:
            template = environment.get_template("kotlin/arrays.kt.jinja")
            files[f"{directory}/_polyglue-arrays.kt"] = template.render(plan=plan, profile=self).encode("utf-8")

        if plan.results:
            template = environment.get_template("kotlin/results.kt.jinja")
            files[f"{directory}/_polyglue-results.kt"] = template.render(plan=plan, profile=self).encode("utf-8")

        for interface in plan.interfaces:
            files[f"{directory}/{interface.cpp_name}.kt"] = interface_template.render(interface=interface, profile=self).encode("utf-8")
            files[f"{directory}/{interface.cpp_name}Binding.kt"] = binding_template.render(interface=interface, profile=self).encode("utf-8")
            files[f"{directory}/{interface.cpp_name}Registry.kt"] = registry_template.render(interface=interface, profile=self).encode("utf-8")

        return files

    @staticmethod
    def validate_parameters(fields: tuple[NativeField, ...], span: SourceSpan) -> None:
        slots = len(fields) + sum(field.type.c_name in {"int64_t", "uint64_t", "double"} for field in fields)

        if slots > MAX_JVM_PARAMETER_SLOTS:
            raise SemanticError("KOTLIN_PARAMETER_LIMIT", f"Kotlin declarations may use at most {MAX_JVM_PARAMETER_SLOTS} JVM parameter slots", span)

    @staticmethod
    def reserve(name: str, names: set[str], span: SourceSpan) -> None:
        if name in names:
            raise SemanticError("KOTLIN_NAME_COLLISION", f"Kotlin type name is already used: {name}", span)

        names.add(name)

    # A file facade is a JVM class of the generated package, not a Kotlin type, so it may share a support type's simple name.
    @staticmethod
    def reserve_facade(name: str, names: set[str], span: SourceSpan) -> None:
        if name in names and name not in RESERVED_TYPES:
            raise SemanticError("KOTLIN_NAME_COLLISION", f"Kotlin type name is already used: {name}", span)

        names.add(name)

    @staticmethod
    def type(native_type: NativeType) -> str:
        if native_type.optional_payload is not None:
            return f"{KotlinProfile.type(native_type.optional_payload)}?"

        if native_type.result_arguments:
            arguments = ", ".join(KotlinProfile.type(branch) for branch in native_type.result_arguments)
            return f"polyglue.support.PolyGlueResult<{arguments}>"

        if native_type.c_name == "void":
            return "kotlin.Unit"

        if native_type.boolean:
            return "kotlin.Boolean"

        if native_type.identity[0] == "list":
            element = native_type.array_element or native_type.list_element
            assert element is not None
            return f"kotlin.collections.List<{KotlinProfile.type(element)}>"

        if native_type.array_element is not None:
            return f"kotlin.{KOTLIN_ARRAY_ELEMENTS[native_type.identity[1]]}Array"

        if native_type.value_kind:
            return "kotlin.String" if native_type.value_kind == "POLYGLUE_VALUE_UTF8" else "kotlin.ByteArray"

        if native_type.record or native_type.nominal or native_type.interface:
            return native_type.cpp_name

        return SCALAR_TYPES[native_type.c_name]

    def decode(self, native_type: NativeType, words: str, offset: str | int, references: str) -> str:
        if native_type.optional_payload is not None:
            payload = f", {references}" if self.layout.byte_slots(native_type) else ""
            return f"polyglueRead_{native_type.c_name}({words}, {offset}{payload})"

        if native_type.result_arguments:
            return f"polyglueRead_{native_type.c_name}({words}, {references})"

        if native_type.boolean:
            return f"polyglue.support.decodeBoolean({words}[{offset}])"

        if native_type.float_width:
            word = f"{words}[{offset}]"
            return f"kotlin.Float.fromBits({word}.toInt())" if native_type.float_width == 32 else f"kotlin.Double.fromBits({word})"

        if native_type.array_element is not None:
            return f"polyglueRead_{native_type.c_name}({references}?.get({offset}))"

        if native_type.list_element is not None:
            reader = "decodeTextList" if native_type.value_kind == "POLYGLUE_LIST_UTF8" else "decodeByteList"
            return f"polyglue.support.{reader}({references}?.get({offset}))"

        if native_type.value_kind:
            decoder = "decodeText" if native_type.value_kind == "POLYGLUE_VALUE_UTF8" else "decodeBytes"
            return f"polyglue.support.{decoder}({references}?.get({offset}))"

        if native_type.record:
            payload = f", {references}" if self.layout.byte_slots(native_type) else ""
            return f"polyglueRead{native_type.cpp_name}({words}, {offset}{payload})"

        # Kotlin only receives interface references as results of its own calls, so it adopts the owner token.
        if native_type.interface:
            return f"{native_type.cpp_name}Binding.adopt({words}, {offset})"

        if native_type.nominal:
            conversion = "fromBits" if native_type.nominal == "flags" else "fromRawValue"
            raw = "UInt" if native_type.nominal == "flags" else "Int"
            return f"{native_type.cpp_name}.{conversion}({words}[{offset}].to{raw}())"

        return f"{words}[{offset}].to{self.type(native_type).removeprefix('kotlin.')}()"

    def needs_failure_status(self, native_type: NativeType) -> bool:
        return any(kind == "POLYGLUE_VALUE_UTF8" or kind.startswith("POLYGLUE_LIST_") for _, _, kind in self.layout.byte_slots(native_type))

    def encode(self, native_type: NativeType, value: str, words: str, offset: str | int, references: str, failure: str) -> str:
        if native_type.optional_payload is not None:
            payload = f", {references}" if self.layout.byte_slots(native_type) else ""

            if self.needs_failure_status(native_type):
                payload += f", {failure}"

            return f"polyglueWrite_{native_type.c_name}({value}, {words}, {offset}{payload})"

        if native_type.result_arguments:
            return f"polyglueWrite_{native_type.c_name}({value}, {words}, {references})"

        if native_type.boolean:
            return f"{words}[{offset}] = if ({value}) 1L else 0L"

        if native_type.float_width:
            bits = f"{value}.toRawBits()"
            return f"{words}[{offset}] = {bits}.toUInt().toLong()" if native_type.float_width == 32 else f"{words}[{offset}] = {bits}"

        if native_type.array_element is not None:
            if native_type.identity[0] == "list":
                return f"{references}[{offset}] = polyglueWrite_{native_type.c_name}({value}, {failure})"

            return f"{references}[{offset}] = polyglueWrite_{native_type.c_name}({value})"

        if native_type.list_element is not None:
            writer = "encodeTextList" if native_type.value_kind == "POLYGLUE_LIST_UTF8" else "encodeByteList"
            return f"{references}[{offset}] = polyglue.support.{writer}({value}, {failure})"

        if native_type.value_kind:
            encoded = f"polyglue.support.encodeText({value}, {failure})" if native_type.value_kind == "POLYGLUE_VALUE_UTF8" else value
            return f"{references}[{offset}] = {encoded}"

        if native_type.record:
            payload = f", {references}" if self.layout.byte_slots(native_type) else ""

            if self.needs_failure_status(native_type):
                payload += f", {failure}"

            return f"polyglueWrite{native_type.cpp_name}({value}, {words}, {offset}{payload})"

        # A lent reference stays valid until the call returns, and the caller then closes the providers it created.
        if native_type.interface:
            return f"{native_type.cpp_name}Binding.lend({value}, polyglueLent).copyInto({words}, {offset})"

        if native_type.nominal:
            return f"{words}[{offset}] = {value}.rawValue.toUInt().toLong()"

        return f"{words}[{offset}] = {value}.toLong()"

    @staticmethod
    def array_element(array: NativeType) -> str:
        return KOTLIN_ARRAY_ELEMENTS[array.identity[1]]
