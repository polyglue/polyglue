from collections.abc import Mapping
from functools import cached_property

from jinja2 import Environment

from polyglue.jvm_file import JvmFile
from polyglue.jvm_profile import MAX_PARAMETER_SLOTS, TEMPORAL_TYPES, JvmProfile, JvmSource
from polyglue.jvm_type_name import class_descriptor
from polyglue.kotlin_defaults import KOTLIN_ARRAY_ELEMENTS, KotlinDefaults
from polyglue.kotlin_mangling import mangled_name
from polyglue.native_field import NativeField
from polyglue.native_interface import NativeInterface
from polyglue.native_operation import NativeOperation
from polyglue.native_plan import NativePlan
from polyglue.native_type import NativeType
from polyglue.semantic_error import SemanticError
from polyglue.source_span import SourceSpan

SCALARS = {name: f"kotlin.{element}" for name, element in KOTLIN_ARRAY_ELEMENTS.items()}
# The numbers of a model that Java owns, where an unsigned one takes the next larger type.
JAVA_NUMBERS = {"uint8": "kotlin.Short", "uint16": "kotlin.Int", "uint32": "kotlin.Long", "uint64": "java.math.BigInteger"}
DESCRIPTORS = {"bool": "Z", "int8": "B", "int16": "S", "int32": "I", "int64": "J", "uint8": "B", "uint16": "S", "uint32": "I", "uint64": "J", "float32": "F", "float64": "D"}
BOXES = {"bool": "java/lang/Boolean", "int8": "java/lang/Byte", "int16": "java/lang/Short", "int32": "java/lang/Integer", "int64": "java/lang/Long", "float32": "java/lang/Float", "float64": "java/lang/Double"} | {
    f"uint{width}": f"kotlin/U{name}" for width, name in ((8, "Byte"), (16, "Short"), (32, "Int"), (64, "Long"))
}
# The words Kotlin never reads as a name without quotes.
HARD_KEYWORDS = frozenset(["as", "break", "class", "continue", "do", "else", "false", "for", "fun", "if", "in", "interface", "is", "null", "object", "package", "return", "super", "this", "throw", "true", "try", "typealias", "typeof", "val", "var", "when", "while"])
# Kotlin has a class for a lambda of up to this number of parameters, where a suspend one also takes its continuation.
MAX_LAMBDA_PARAMETERS = 22


class KotlinProfile(JvmProfile):
    language = "kotlin"
    suffix = "kt"

    def __init__(self, plan: NativePlan, span: SourceSpan, *, package: str | None = None, imports: "Mapping[tuple[str, ...], KotlinProfile] | None" = None, models: JvmProfile | None = None, parcelable: bool = False) -> None:
        # The Java profile of the same module when Java owns its records, enums, flags and variants, which Kotlin then uses.
        self.models = models
        super().__init__(plan, span, package=package, imports=imports, parcelable=parcelable)

    @property
    def extra_types(self) -> tuple[str, ...]:
        return tuple(alias.cpp_name for alias in self.plan.aliases)

    @cached_property
    def declared(self) -> frozenset[str]:
        interfaces = frozenset(interface.cpp_name for interface in self.plan.interfaces)
        return frozenset(self.extra_types) | (super().declared if self.models is None else interfaces)

    def check(self) -> None:
        super().check()

        for interface in self.plan.interfaces:
            if interface.callback and len(interface.operations[0].arguments) + interface.has_async > MAX_LAMBDA_PARAMETERS:
                raise SemanticError("JVM_PARAMETER_LIMIT", f"A Kotlin lambda takes at most {MAX_LAMBDA_PARAMETERS} parameters, and a suspend one has its continuation as another: {interface.cpp_name}. A record or operation takes at most {MAX_PARAMETER_SLOTS} slots", self.plan.place(interface.cpp_name, self.span))

    def owner(self, module: tuple[str, ...]) -> "KotlinProfile":
        profile = super().owner(module)
        assert isinstance(profile, KotlinProfile)
        return profile

    def model_package(self, native_type: NativeType) -> str:
        return self.package if self.models is None or native_type.interface else self.models.package

    # Whether Java declares the class of a record or an enum.
    def java_model(self, native_type: NativeType) -> bool:
        module = native_type.generic_module if native_type.generic else native_type.identity[:-1]
        return bool(module) and not native_type.interface and bool(native_type.nominal or native_type.record or native_type.generic) and self.owner(module).models is not None

    # The arguments of a generic record that Java declares are types of Java.
    def type(self, native_type: NativeType, file: JvmFile, java: bool = False) -> str:
        if native_type.external in self.adapters:
            return file.spelled(self.adapters[native_type.external].type or "")

        if native_type.optional_payload is not None:
            return f"{self.type(native_type.optional_payload, file, java)}?"

        if native_type.result_arguments:
            arguments = ", ".join(self.type(branch, file, java) for branch in native_type.result_arguments)
            return f"{file.name('polyglue.support.PolyGlueResult' if java else 'polyglue.support.kotlin.PolyGlueResult')}<{arguments}>"

        if native_type.map_value is not None and native_type.set_key is not None:
            return f"{file.name('kotlin.collections.Map')}<{self.type(native_type.set_key, file, java)}, {self.type(native_type.map_value, file, java)}>"

        if native_type.set_key is not None:
            return f"{file.name('kotlin.collections.Set')}<{self.type(native_type.set_key, file, java)}>"

        element = native_type.record_element or native_type.list_element or native_type.array_element

        if element is not None and native_type.identity[0] == "array":
            file.unsigned_arrays |= element.identity[0].startswith("uint")
            return file.name(f"{SCALARS[element.identity[0]]}Array")

        if element is not None:
            return f"{file.name('kotlin.collections.List')}<{self.type(element, file, java)}>"

        if native_type.stream_element is not None:
            return f"{file.name('kotlinx.coroutines.flow.Flow')}<{self.type(native_type.stream_element, file, java)}>"

        # A weak reference names an object without keeping it alive, for which Kotlin has no type that reaches another language.
        if native_type.weak_target is not None:
            return f"{file.name('polyglue.support.PolyGlueWeakRef')}<{self.type(native_type.weak_target, file, java)}>"

        if native_type.parameter:
            return native_type.cpp_name

        if native_type.generic:
            arguments = ", ".join(self.type(argument, file, java or self.java_model(native_type)) for argument in native_type.generic_arguments)
            return f"{file.name(self.qualified(native_type))}<{arguments}>"

        if len(native_type.identity) > 1:
            return file.name(self.qualified(native_type))

        name = native_type.identity[0]
        java_number = JAVA_NUMBERS.get(name) if java else None
        return file.name(java_number or {"void": "kotlin.Unit", "string": "kotlin.String", "bytes": "kotlin.ByteArray", "uuid": "java.util.UUID"}.get(name) or TEMPORAL_TYPES.get(name) or SCALARS.get(name) or "polyglue.support.PolyGlueData")

    # The result of a function, which Kotlin leaves out when there is none.
    def returns(self, native_type: NativeType, file: JvmFile) -> str:
        return "" if native_type.c_name == "void" else f": {self.type(native_type, file)}"

    def parameters(self, operation: NativeOperation, file: JvmFile) -> str:
        return ", ".join(f"{self.quoted(argument.cpp_name)}: {self.type(argument.type, file)}" for argument in operation.arguments)

    # A callback is a function type of Kotlin.
    def lambda_type(self, interface: NativeInterface, file: JvmFile, named: bool = True) -> str:
        invoke = interface.operations[0]
        parameters = self.parameters(invoke, file) if named else ", ".join(self.type(argument.type, file) for argument in invoke.arguments)
        return f"{'suspend ' if invoke.asynchronous else ''}({parameters}) -> {self.type(invoke.result, file)}"

    # The class of the JVM behind a function type.
    def callback_class(self, interface: NativeInterface) -> str:
        invoke = interface.operations[0]
        return f"kotlin/jvm/functions/Function{len(invoke.arguments) + invoke.asynchronous}"

    @staticmethod
    def quoted(name: str) -> str:
        return f"`{name}`" if name in HARD_KEYWORDS else name

    def default(self, field: NativeField, file: JvmFile) -> str:
        if field.default is None:
            return "null"

        return KotlinDefaults(file, self.members, lambda native_type: file.name(self.qualified(native_type))).value(field)

    # Whether a constant is a number, a bool or text, which Kotlin keeps as a constant of the compiler.
    @staticmethod
    def compile_time(field: NativeField) -> bool:
        return field.type.boolean or bool(field.type.float_width) or field.type.value_kind == "POLYGLUE_VALUE_UTF8" or field.type.identity[0] in SCALARS

    def method_name(self, operation: NativeOperation) -> str:
        return mangled_name(operation.cpp_name, (*(self.value_class(argument.type) for argument in operation.arguments), *(("",) if operation.asynchronous else ())), self.value_class(operation.result))

    # The value class of Kotlin that a parameter names, which changes the name of its method.
    def value_class(self, native_type: NativeType) -> str:
        payload = native_type.optional_payload or native_type
        unsigned = payload.identity[0].startswith("uint") or (payload.identity[0] == "array" and payload.identity[1].startswith("uint"))

        if payload.external in self.adapters or native_type.external in self.adapters or not unsigned or len(payload.identity) > 2:
            return ""

        name = SCALARS[payload.identity[-1]] + ("Array" if payload.identity[0] == "array" else "")
        return f"{name}?" if native_type.optional_payload is not None else name

    def descriptor(self, native_type: NativeType) -> str:
        payload = native_type.optional_payload

        if native_type.external in self.adapters:
            return class_descriptor(self.adapters[native_type.external].type or "")

        if payload is not None:
            return f"L{BOXES[payload.identity[0]]};" if payload.identity[0] in BOXES and payload.external not in self.adapters else self.descriptor(payload)

        if native_type.callback:
            interface = next(item for item in self.owner(native_type.identity[:-1]).plan.interfaces if item.c_name == native_type.interface)
            return f"L{self.callback_class(interface)};"

        if native_type.identity[0] == "array":
            return f"[{DESCRIPTORS[native_type.identity[1]]}"

        if native_type.identity[0] in DESCRIPTORS:
            return DESCRIPTORS[native_type.identity[0]]

        name = self.type(native_type, JvmFile("kotlin", "", ())).split("<")[0]
        return {"Unit": "V", "String": "Ljava/lang/String;", "ByteArray": "[B", "List": "Ljava/util/List;", "Set": "Ljava/util/Set;", "Map": "Ljava/util/Map;"}.get(name) or class_descriptor(self.erased(native_type))

    # The qualified name of a type without its arguments.
    def erased(self, native_type: NativeType) -> str:
        file = JvmFile("kotlin", "", ())
        name = self.type(native_type, file).split("<")[0]
        return f"{file.imported[name]}.{name}" if name in file.imported else name

    def render(self, environment: Environment) -> dict[str, bytes]:
        environment.filters["kotlin_name"] = self.quoted
        return super().render(environment)

    def file_stem(self, name: str) -> str:
        return self.plan.files.stem(name)

    def public_files(self) -> list[JvmSource]:
        plan = self.plan
        # Java declares its models once, and Kotlin uses them.
        files = super().public_files() if self.models is None else []
        files.extend((alias.cpp_name, ("alias",), {"alias": alias}) for alias in plan.aliases)
        files.extend(self.interface_file(interface) for interface in plan.interfaces)

        if plan.constants and self.models is None:
            files.append(("Constants", ("constants",), {"constants": plan.constants}))

        return files
