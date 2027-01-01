from polyglue.java_defaults import JAVA_SCALARS, JavaDefaults
from polyglue.jvm_file import JvmFile
from polyglue.jvm_profile import OBJECT_MEMBERS, TEMPORAL_TYPES, JvmProfile, JvmSource
from polyglue.jvm_type_name import class_descriptor
from polyglue.native_bundle import NativeBundle
from polyglue.native_field import NativeField
from polyglue.native_interface import NativeInterface
from polyglue.native_operation import NativeOperation
from polyglue.native_record import NativeRecord
from polyglue.native_type import NativeType

BOXED_TYPES = {"boolean": "Boolean", "byte": "Byte", "short": "Short", "int": "Integer", "long": "Long", "float": "Float", "double": "Double"}
PRIMITIVE_DESCRIPTORS = {"boolean": "Z", "byte": "B", "short": "S", "int": "I", "long": "J", "float": "F", "double": "D", "void": "V"}
# Java has no quotes for names, so these cannot be the name of a declaration.
DECLARATION_KEYWORDS = "abstract assert boolean break byte case catch char class const continue default do double else enum extends false final finally float for goto if implements import instanceof int interface long"
STATEMENT_KEYWORDS = "native new null package private protected public return short static strictfp super switch synchronized this throw throws transient true try void volatile while var yield record sealed permits _"
JAVA_KEYWORDS = frozenset(DECLARATION_KEYWORDS.split()) | frozenset(STATEMENT_KEYWORDS.split())


class JavaProfile(JvmProfile):
    language = "java"
    suffix = "java"

    @property
    def extra_types(self) -> tuple[str, ...]:
        return (self.constants,) if self.plan.constants else ()

    # The class that holds the constants of the module.
    @property
    def constants(self) -> str:
        return "".join(self.plan.words.resolve(part, "PascalCase") for part in self.module) + "Constants"

    def check(self) -> None:
        super().check()
        plan = self.plan
        names = [*self.declared, *(constant.cpp_name for constant in plan.constants)]
        names += [f"{definition.type.cpp_name}.{member.cpp_name}" for definition in plan.enums for member in definition.members]
        names += [f"{interface.cpp_name}.{constant.cpp_name}" for interface in plan.interfaces for constant in interface.constants]

        for record in plan.records:
            names += [f"{record.type.cpp_name}.{field.cpp_name}" for field in record.fields]

            for field in record.fields:
                if not record.type.variant and field.cpp_name in OBJECT_MEMBERS:
                    raise self.collision(f"accessor conflicts with a java.lang.Object member: {record.type.cpp_name}.{field.cpp_name}", f"{record.type.cpp_name}.{field.cpp_name}")

        for interface in plan.interfaces:
            for operation in (*interface.operations, *interface.statics):
                owner = f"{interface.cpp_name}.{operation.cpp_name}"
                names += [owner, *(f"{owner}.{argument.cpp_name}" for argument in operation.arguments)]

        for name in names:
            if name.split(".")[-1] in JAVA_KEYWORDS:
                raise self.collision(f"identifier is a keyword: {name}", name)

    def check_parcelable(self) -> None:
        super().check_parcelable()

        for record in self.plan.records:
            if not record.type.variant and any(field.cpp_name == "describeContents" for field in record.fields):
                raise self.collision(f"accessor conflicts with a member of android.os.Parcelable: {record.type.cpp_name}.describeContents", f"{record.type.cpp_name}.describeContents")

    # A type of Java, where only an object can be null or an argument of another type.
    def type(self, native_type: NativeType, file: JvmFile, boxed: bool = False) -> str:
        if native_type.external in self.adapters:
            return file.spelled(self.adapters[native_type.external].type or "")

        if native_type.optional_payload is not None:
            return self.type(native_type.optional_payload, file, True)

        if native_type.result_arguments:
            return f"{file.name('polyglue.support.PolyGlueResult')}<{', '.join(self.type(branch, file, True) for branch in native_type.result_arguments)}>"

        if native_type.map_value is not None and native_type.set_key is not None:
            return f"{file.name('java.util.Map')}<{self.type(native_type.set_key, file, True)}, {self.type(native_type.map_value, file, True)}>"

        if native_type.set_key is not None:
            return f"{file.name('java.util.Set')}<{self.type(native_type.set_key, file, True)}>"

        element = native_type.record_element or native_type.list_element or native_type.array_element

        if element is not None and native_type.identity[0] == "array":
            return f"{file.name(JAVA_SCALARS[element.identity[0]])}[]"

        if element is not None:
            return f"{file.name('java.util.List')}<{self.type(element, file, True)}>"

        if native_type.stream_element is not None:
            return f"{file.name('java.util.concurrent.Flow')}.Publisher<{self.type(native_type.stream_element, file, True)}>"

        # A weak reference names an object without keeping it alive, for which Java has no type that reaches another language.
        if native_type.weak_target is not None:
            return f"{file.name('polyglue.support.PolyGlueWeakRef')}<{self.type(native_type.weak_target, file, True)}>"

        if native_type.parameter:
            return native_type.cpp_name

        if native_type.generic:
            return f"{file.name(self.qualified(native_type))}<{', '.join(self.type(argument, file, True) for argument in native_type.generic_arguments)}>"

        if len(native_type.identity) > 1:
            return file.name(self.qualified(native_type))

        name = native_type.identity[0]

        if name == "void":
            return "Void" if boxed else "void"

        if name in JAVA_SCALARS:
            return BOXED_TYPES.get(JAVA_SCALARS[name], file.name(JAVA_SCALARS[name])) if boxed else file.name(JAVA_SCALARS[name])

        return file.name({"string": "java.lang.String", "bytes": "byte[]", "uuid": "java.util.UUID"}.get(name) or TEMPORAL_TYPES.get(name) or "polyglue.support.PolyGlueData")

    def returns(self, operation: NativeOperation, file: JvmFile) -> str:
        if operation.asynchronous:
            return f"{file.name('java.util.concurrent.CompletableFuture')}<{self.type(operation.result, file, True)}>"

        return self.type(operation.result, file)

    def parameters(self, fields: tuple[NativeField, ...], file: JvmFile) -> str:
        return ", ".join(f"{self.type(field.type, file)} {field.cpp_name}" for field in fields)

    @staticmethod
    def arguments(operation: NativeOperation) -> str:
        return ", ".join(argument.cpp_name for argument in operation.arguments)

    def default(self, field: NativeField, file: JvmFile) -> str:
        return JavaDefaults(file, self.members, lambda native_type: file.name(self.qualified(native_type))).value(field)

    # What the shorter constructor of a record passes on: each parameter, or the default the IDL declares.
    def defaulted(self, record: NativeRecord, file: JvmFile) -> str:
        return ", ".join(field.cpp_name if field.default is None else self.default(field, file) for field in record.fields)

    # An array can change, so a constant that holds one is a method that makes it, with a name of a method.
    def constant_method(self, constant: NativeField) -> str:
        return self.plan.words.resolve(constant.cpp_name.lower(), "camelCase")

    def callback_class(self, interface: NativeInterface) -> str:
        return f"{self.owner(NativeBundle.module_of(interface)).package.replace('.', '/')}/{interface.cpp_name}"

    def descriptor(self, native_type: NativeType) -> str:
        if native_type.external in self.adapters:
            return class_descriptor(self.adapters[native_type.external].type or "")

        file = JvmFile("java", "", ())
        name = self.type(native_type, file).split("<")[0]
        dimensions = name.count("[]")
        name = name.removesuffix("[]")
        plain = PRIMITIVE_DESCRIPTORS.get(name) or class_descriptor(f"{file.imported.get(name.split('.')[0], 'java.lang')}.{name}")
        return "[" * dimensions + plain

    def public_files(self) -> list[JvmSource]:
        plan = self.plan
        files = super().public_files()
        files.extend(self.interface_file(interface) for interface in plan.interfaces)

        if plan.constants:
            files.append((self.constants, ("constants",), {"constants": plan.constants, "name": self.constants}))

        return files
