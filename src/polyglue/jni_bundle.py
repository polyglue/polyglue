from collections.abc import Iterable

from jinja2 import Environment

from polyglue.jni_spelling import JniSpelling
from polyglue.jvm_profile import JvmProfile
from polyglue.kotlin_profile import KotlinProfile
from polyglue.native_bundle import NativeBundle
from polyglue.native_interface import NativeInterface
from polyglue.native_operation import NativeOperation
from polyglue.native_plan import NativePlan
from polyglue.native_record import NativeRecord
from polyglue.native_type import NativeType

JNI_TYPES = {"Z": "jboolean", "B": "jbyte", "S": "jshort", "I": "jint", "J": "jlong", "F": "jfloat", "D": "jdouble", "V": "void"}
CONTINUATION = "Lkotlin/coroutines/Continuation;"


# Renders the C++ files that connect a module to one language of the JVM. They name the classes and the methods of the language, and the support does the rest.
class JniBundle:
    def __init__(self, bundle: NativeBundle, profile: JvmProfile) -> None:
        self.bundle = bundle
        self.profile = profile
        self.language = profile.language
        self.tag = f"polyglue::jni::{self.language.capitalize()}"
        self.module = bundle.module
        # The plan of the JVM names the same declarations as the one of C++, in the same order.
        self.plan = profile.plan
        namespaces = {name: module.namespace for name, module in bundle.modules.modules.items()}
        self.spelling = JniSpelling(bundle.plan, bundle.module.namespace, namespaces, self.language, frozenset(profile.adapters))
        self.records = {record.type.c_name: record for module in bundle.modules.modules.values() for record in module.plan.records}
        self.callbacks = {interface.c_name: interface for module in bundle.modules.modules.values() for interface in module.plan.interfaces if interface.callback}

    def render(self, environment: Environment) -> dict[str, bytes]:
        environment.globals.update(jni=self, profile=self.profile)
        files = self.value_files(environment) | self.interface_files(environment)
        return {f"bridge/jni/{self.language}/{path}": text.encode("utf-8") for path, text in files.items()}

    @property
    def types_header(self) -> str:
        return f"bridge/jni/{self.language}/{self.module.types_header}"

    # The classes of the values and the callbacks share one header. The parcels of the records and variants are a part of the program, so they have a source file.
    def value_files(self, environment: Environment) -> dict[str, str]:
        files = {}
        shared = isinstance(self.profile, KotlinProfile) and self.profile.models is not None
        plan = self.bundle.plan
        includes = {"polyglue/jni/class.hpp", "polyglue/jni/language.hpp"}
        named_types: list[NativeType] = []
        parts = []
        generics: dict[str, list[tuple[NativeRecord, NativeRecord]]] = {}

        def text(template: str, **context: object) -> str:
            return environment.get_template(f"jni/{template}.jinja").render(**context)

        for definition, named in zip(plan.enums, self.plan.enums, strict=True):
            includes.add(self.bundle.cpp_header(definition.type.c_name))
            parts.append(text("enum.hpp", definition=definition, named=named, shared=shared))

        for record, named in zip(plan.records, self.plan.records, strict=True):
            # The name of an instance of a generic record also names its arguments.
            includes |= {self.bundle.record_header(record), *self.bundle.named_headers(record.type.generic_arguments)}
            generics.setdefault(record.type.generic or record.type.c_name, []).append((record, named))

            if self.profile.parcelable and not shared and not record.type.generic:
                path = self.module.cpp_path(record.type.cpp_name)
                files[f"{path}.cpp"] = text("parcel.cpp", record=record, path=path, includes=self.headers((record.type,)))

        for records in generics.values():
            parts.append(text("record.hpp", records=records, shared=shared))

            if not shared:
                named_types.extend(self.named_types(records))

        if parts and shared:
            includes.add(f"bridge/jni/java/{self.module.types_header}")

        if named_types:
            includes.add("tuple")

        for identity in self.profile.converted:
            representation = plan.cpp_representations[identity]
            includes |= {"polyglue/jni/adapted.hpp", *self.external_headers(identity, representation)}
            named_types.append(representation)
            parts.append(text("external.hpp", identity=identity, representation=representation))

        for interface, named in zip(plan.interfaces, self.plan.interfaces, strict=True):
            if interface.callback:
                includes |= {"polyglue/jni/callback.hpp", self.bundle.cpp_header(interface.c_name)}
                named_types.extend(NativeBundle.signature_types(interface) if self.signature(interface.operations[0]) else ())
                parts.append(text("callback.hpp", interface=interface, named=named))

        if parts:
            includes |= self.bundle.named_headers(tuple(named_types))
            files[self.module.types_header] = environment.get_template("bridge/types.hpp.jinja").render(includes=sorted(includes), forwards=self.forwards(tuple(named_types)), parts=parts)

        return files

    def interface_files(self, environment: Environment) -> dict[str, str]:
        files = {}

        for interface, named in zip(self.bundle.plan.interfaces, self.plan.interfaces, strict=True):
            if interface.constant_group:
                continue

            path = self.module.cpp_path(interface.cpp_name)
            includes = {*self.headers(NativeBundle.signature_types(interface)), *((self.types_header,) if interface.callback else ())}
            context = {"interface": interface, "named": named, "path": path, "includes": sorted(includes)}
            files[f"{path}.cpp"] = environment.get_template("jni/callback.cpp.jinja" if interface.callback else "jni/interface.cpp.jinja").render(**context)

        return files

    # The headers of the C++ type of an external type: its adapter in C++, or its representation.
    def external_headers(self, identity: tuple[str, ...], representation: NativeType) -> tuple[str, ...]:
        if identity in self.bundle.plan.cpp_adapters:
            return (self.bundle.external_header("bridge/common", identity),)

        declared = {self.bundle.cpp_header(representation.interface or representation.c_name)} if len(representation.identity) > 1 else set()
        return tuple(sorted(self.bundle.spelling.headers((representation,)) | declared))

    # The name of a class as JNI writes it.
    @staticmethod
    def class_name(package: str, name: str) -> str:
        return f"{package}.{name}".replace(".", "/")

    # The generated headers that the values of the given types need, at any depth: their classes, their description for the bridge and the types that tell two types of the JVM apart.
    def headers(self, types: tuple[NativeType, ...]) -> tuple[str, ...]:
        found: set[str] = set()
        reached: dict[tuple[str, tuple[str, ...], str], NativeType] = {}
        pending: list[tuple[NativeType, JvmProfile]] = [(native_type, self.profile) for native_type in types]

        while pending:
            root, profile = pending.pop()

            for item in NativePlan.reached((root,)):
                key = (profile.language, item.external, item.interface or item.c_name)

                if key in reached:
                    continue

                reached[key] = item
                folder = f"bridge/jni/{profile.language}"

                if item.external in profile.adapters:
                    found.add(self.bundle.external_header(folder, item.external))

                if item.callback:
                    found.add(self.bundle.types_header(folder, item.interface))
                    pending.extend((native_type, profile) for native_type in NativeBundle.signature_types(self.callbacks[item.interface]))
                elif item.nominal or item.record:
                    found.add(self.bundle.types_header(folder, item.c_name))
                    record = self.records.get(item.c_name)
                    models = profile.owner(self.bundle.modules.owners[item.c_name].plan.module).models if isinstance(profile, KotlinProfile) else None
                    pending.extend((field.type, models or profile) for field in (record.fields if record is not None else ()))

        return tuple(sorted(found | set(self.bundle.described_headers(tuple(reached.values())))))

    # The C++ namespaces and names of the generated types that a header names before they are complete.
    def forwards(self, types: tuple[NativeType, ...]) -> list[tuple[str, list[str]]]:
        found: dict[str, set[str]] = {}

        for item in NativePlan.reached(types):
            if item.external in self.profile.adapters or item.callback:
                external = item.external in self.profile.adapters
                owner = self.bundle.modules.owner(item.external[:-1] if external else item.identity[:-1])
                found.setdefault(f"{owner.namespace}::{self.language}", set()).add(item.external[-1] if external else item.cpp_name)

        return [(scope, sorted(names)) for scope, names in sorted(found.items())]

    # The type of a field for JNI. The JVM erases the type parameter of a generic record, so such a field holds any object.
    def field(self, record: NativeRecord, index: int) -> str:
        field = record.fields[index]
        spelled = "void" if field.type.c_name == "void" else self.spelling.qualified(field.type)

        if not record.type.generic:
            return spelled

        generic = next(generic for generic in self.bundle.modules.owner(record.type.generic_module).plan.generics if generic.cpp_name == record.type.generic)
        declared = generic.fields[index].type
        return f"polyglue::jni::Erased<{spelled}>" if (declared.optional_payload or declared).parameter else spelled

    # The types of the fields or the cases that C++ does not tell the support, or nothing.
    def types(self, record: NativeRecord) -> str:
        fields = [self.field(record, index) for index in range(len(record.fields))]
        plain = ["void" if field.type.c_name == "void" else self.bundle.spelling.qualified(field.type) for field in record.fields]

        if fields == plain:
            return ""

        return ", ".join(f"std::type_identity<{field}>" for field in fields) if record.type.variant else ", ".join(fields)

    # The field types of the records whose description names them.
    def named_types(self, records: Iterable[tuple[NativeRecord, NativeRecord]]) -> tuple[NativeType, ...]:
        return tuple(field.type for record, _ in records if self.types(record) for field in record.fields)

    # The signature of a method for JNI when its C++ one does not tell the types apart.
    def signature(self, operation: NativeOperation) -> str:
        signature = f"{self.spelling.qualified(operation.result)}({', '.join(self.spelling.qualified(argument.type) for argument in operation.arguments)})"
        return "" if signature == self.bundle.signature(operation, False) else signature

    # The type of a parameter or a result in the native function.
    def native_type(self, native_type: NativeType) -> str:
        return JNI_TYPES.get(self.profile.descriptor(native_type), "jobject")

    def result_type(self, operation: NativeOperation) -> str:
        return "jobject" if operation.asynchronous else self.native_type(operation.result)

    # The class of a Kotlin function overrides one that returns any type, so a signed number or a bool comes back as an object there.
    def callback_result(self, operation: NativeOperation) -> str:
        name = operation.result.identity[0]
        boxed = self.language == "kotlin" and operation.result.c_name != "void" and not name.startswith("uint")
        return "jobject" if boxed else self.result_type(operation)

    # The parameters of the native function of a method. Kotlin adds the continuation of its caller to an async one.
    def parameters(self, operation: NativeOperation) -> tuple[tuple[str, str], ...]:
        names = NativeBundle.free_names((argument.cpp_name for argument in operation.arguments), frozenset({"continuation", "env", "self"}))
        continuation = (("jobject", "continuation"),) if operation.asynchronous and self.language == "kotlin" else ()
        return (*((self.native_type(argument.type), name) for argument, name in zip(operation.arguments, names, strict=True)), *continuation)

    def proxy_class(self, interface: NativeInterface) -> str:
        return f"{self.profile.package}.{interface.cpp_name}Proxy"

    # The class that declares the static native functions of an interface. A Java interface cannot declare one, so its proxy does.
    def static_class(self, interface: NativeInterface) -> str:
        if interface.pure_static:
            return f"{self.profile.package}.{interface.cpp_name}"

        return f"{self.profile.package}.{interface.cpp_name}$Companion" if self.language == "kotlin" else self.proxy_class(interface)

    # The native functions of the class of a function, whose names tell overloads apart.
    def siblings(self, interface: NativeInterface, static: bool) -> tuple[NativeOperation, ...]:
        operations = NativeBundle.operations(interface)

        if self.language == "java":
            return (*interface.statics, *operations)

        return interface.statics if static else operations

    # The name under which the JVM looks for the native function of a method. Overloads of one class also name the types of their parameters.
    def symbol(self, class_name: str, operation: NativeOperation, siblings: tuple[NativeOperation, ...]) -> str:
        name = self.profile.method_name(operation)
        symbol = f"Java_{JniBundle.escaped(f'{class_name}.{name}')}"

        if sum(self.profile.method_name(item) == name for item in siblings) == 1:
            return symbol

        descriptors = "".join(self.profile.descriptor(argument.type) for argument in operation.arguments)
        return f"{symbol}__{JniBundle.escaped(descriptors + (CONTINUATION if operation.asynchronous and self.language == 'kotlin' else ''))}"

    @staticmethod
    def escaped(name: str) -> str:
        replaced = {"_": "_1", ";": "_2", "[": "_3", ".": "_", "/": "_"}
        units = (name.encode("utf-16-be")[index : index + 2] for index in range(0, len(name.encode("utf-16-be")), 2))
        characters = (chr(int.from_bytes(unit, "big")) for unit in units)
        return "".join(replaced.get(character) or (character if character.isascii() and character.isalnum() else f"_0{ord(character):04x}") for character in characters)

    # The operations of an interface with the names of C++ and of the JVM.
    def named_operations(self, interface: NativeInterface, named: NativeInterface) -> tuple[tuple[NativeOperation, NativeOperation], ...]:
        return tuple(zip(NativeBundle.operations(interface), NativeBundle.operations(named), strict=True))

    @staticmethod
    def named_statics(interface: NativeInterface, named: NativeInterface) -> tuple[tuple[NativeOperation, NativeOperation], ...]:
        return tuple(zip(interface.statics, named.statics, strict=True))
