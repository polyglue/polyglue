from abc import ABC, abstractmethod
from collections.abc import Collection, Mapping
from functools import cached_property

from jinja2 import Environment

from polyglue.external_target import ExternalTarget
from polyglue.jvm_file import JvmFile
from polyglue.native_bundle import NativeBundle
from polyglue.native_field import NativeField
from polyglue.native_interface import NativeInterface
from polyglue.native_operation import NativeOperation
from polyglue.native_plan import NativePlan
from polyglue.native_type import NativeType
from polyglue.output_files import add_output_file
from polyglue.semantic_error import SemanticError
from polyglue.source_span import SourceSpan

# The members of every object of the JVM, which an operation would replace.
OBJECT_MEMBERS = frozenset({"clone", "finalize", "getClass", "hashCode", "notify", "notifyAll", "toString", "wait"})
MAX_PARAMETER_SLOTS = 240
PARCELABLE_TYPES = frozenset({"ClassLoaderCreator", "Creator"})
TEMPORAL_TYPES = {"date": "java.time.LocalDate", "time": "java.time.LocalTime", "timestamp": "java.time.Instant", "duration": "java.time.Duration"}
WIDE_NUMBERS = frozenset({"int64", "uint64", "float64"})
# The endings of the classes that connect an interface to native code, by their template.
INTERNAL_SUFFIXES = {"callback-proxy": "Proxy", "implementation": "Implementation", "proxy": "Proxy"}
# One file: the name of its type, its templates in order and what they read.
type JvmSource = tuple[str, tuple[str, ...], dict[str, object]]


# What Kotlin and Java share: the names and packages of a module, the checks of its declarations and the files each declaration has. The file of a type also has the classes that connect it to native code, which are private in Kotlin and seen only by their package in Java.
class JvmProfile(ABC):
    language = ""
    suffix = ""

    def __init__(self, plan: NativePlan, span: SourceSpan, *, package: str | None = None, imports: "Mapping[tuple[str, ...], JvmProfile] | None" = None, parcelable: bool = False) -> None:
        self.plan = plan
        self.span = span
        self.module = plan.module
        self.package = package if package is not None else plan.namespace.replace("::", ".")
        self.internal = f"{self.package}.internal"
        self.imports = dict(imports or {})
        # Whether the records and variants implement android.os.Parcelable, so an Android app can put them in a Bundle.
        self.parcelable = parcelable
        self.check()

    # The external types an adapter of the app converts, with those of the modules this one reaches.
    @cached_property
    def adapters(self) -> dict[tuple[str, ...], ExternalTarget]:
        return {identity: mapping for profile in (*self.imports.values(), self) for identity, mapping in profile.plan.adapters.items()}

    # The enums whose members a default can name.
    @cached_property
    def members(self) -> dict[tuple[str, int], str]:
        return self.plan.enum_member_names

    # The type names the public package declares, which hide a type of another package.
    @cached_property
    def declared(self) -> frozenset[str]:
        plan = self.plan
        generics = {generic.cpp_name for generic in plan.generics}
        records = {record.type.cpp_name for record in plan.records if not record.type.generic}
        return frozenset({definition.type.cpp_name for definition in plan.enums} | generics | records | {interface.cpp_name for interface in plan.interfaces})

    def owner(self, module: tuple[str, ...]) -> "JvmProfile":
        return self if module == self.module else self.imports[module]

    def implementable(self, interface: NativeInterface) -> bool:
        return interface.implementable_in(self.language)

    # Every declaration can cross once its names are free and JNI can tell its methods apart.
    def check(self) -> None:
        plan = self.plan
        names: set[str] = set()

        for name in (*(definition.type.cpp_name for definition in plan.enums), *(record.type.cpp_name for record in plan.records if not record.type.generic), *(generic.cpp_name for generic in plan.generics), *(interface.cpp_name for interface in plan.interfaces), *self.extra_types):
            if name in names:
                raise self.collision(f"type name is already used: {name}", name)

            names.add(name)

        # The classes that connect an interface to native code share the package of its type.
        for interface in plan.interfaces:
            for template in self.interface_file(interface)[1][1:]:
                name = f"{interface.cpp_name}{INTERNAL_SUFFIXES[template]}"

                if name in names:
                    raise self.collision(f"type has the name of a generated class: {name}", name)

        for record in plan.records:
            self.check_parameters(record.type.cpp_name, record.fields)

        for interface in plan.interfaces:
            for operation in (*interface.operations, *interface.statics):
                if operation.cpp_name in OBJECT_MEMBERS:
                    raise self.collision(f"operation conflicts with a member of every JVM object: {interface.cpp_name}.{operation.cpp_name}", f"{interface.cpp_name}.{operation.cpp_name}")

                self.check_parameters(f"{interface.cpp_name}.{operation.cpp_name}", operation.arguments)

            self.check_erasure(interface.cpp_name, NativeBundle.operations(interface))
            self.check_erasure(interface.cpp_name, interface.statics)

            # A class that implements a derived interface also implements its bases, so a base the language only calls cannot have a derived interface it implements.
            if self.implementable(interface) and not all(self.implementable(ancestor) for ancestor in interface.ancestors):
                raise SemanticError("NATIVE_UNSUPPORTED", f"{self.language.capitalize()} can implement {interface.cpp_name} only when it can also implement every interface it inherits", plan.place(interface.cpp_name, self.span))

        if self.parcelable:
            self.check_parcelable()

    @property
    @abstractmethod
    def extra_types(self) -> tuple[str, ...]:
        """The names of other types the language declares for the module."""

    # A name of the module that the language cannot use, with the way to rename it.
    def collision(self, message: str, name: str) -> SemanticError:
        return SemanticError(f"{self.language.upper()}_NAME_COLLISION", f"{self.language.capitalize()} {message}. Rename it with @{self.language}.name", self.plan.place(name, self.span))

    def check_parameters(self, owner: str, fields: tuple[NativeField, ...]) -> None:
        if len(fields) + sum(field.type.identity[0] in WIDE_NUMBERS for field in fields) > MAX_PARAMETER_SLOTS:
            raise SemanticError("JVM_PARAMETER_LIMIT", f"{owner} needs more than {MAX_PARAMETER_SLOTS} JVM parameter slots, where a 64-bit number takes two", self.plan.place(owner, self.span))

    # Overloads become JVM methods, so two whose parameters have the same JVM types cannot both exist.
    def check_erasure(self, owner: str, operations: tuple[NativeOperation, ...]) -> None:
        signatures = set()

        for operation in operations:
            signature = (self.method_name(operation), tuple(self.descriptor(argument.type) for argument in operation.arguments))

            if signature in signatures:
                raise self.collision(f"overloads of {owner}.{operation.cpp_name} erase to the same JVM signature", f"{owner}.{operation.cpp_name}")

            signatures.add(signature)

    # Android can read a saved value in a new process, where an object that lived in the old one no longer exists. Inside a class that implements Parcelable, its nested types hide types of the package with the same names.
    def check_parcelable(self) -> None:
        for name in sorted(self.declared & PARCELABLE_TYPES):
            raise SemanticError(f"{self.language.upper()}_NAME_COLLISION", f"{name} is also a type of android.os.Parcelable, so targets.{self.language}.parcelable needs another name. Rename it with @{self.language}.name", self.plan.place(name, self.span))

        for record in self.plan.records:
            for field in record.fields:
                if field.type.captures_tokens:
                    raise SemanticError(
                        "PARCELABLE_FIELD",
                        f"{record.type.cpp_name}.{field.cpp_name} holds a live object, such as an interface, a callback or a DataRef, which cannot be stored in a Parcel. Move {record.type.cpp_name} to a module without targets.{self.language}.parcelable",
                        self.plan.place(f"{record.type.cpp_name}.{field.cpp_name}", self.span),
                    )

    # The name of the JVM method of an operation.
    def method_name(self, operation: NativeOperation) -> str:
        return operation.cpp_name

    @abstractmethod
    def descriptor(self, native_type: NativeType) -> str:
        """How the JVM writes the type of a parameter or a result."""

    @abstractmethod
    def type(self, native_type: NativeType, file: JvmFile) -> str:
        """How the source of the language writes the type."""

    # A declaration with its package, wherever it is.
    def qualified(self, native_type: NativeType) -> str:
        module = native_type.generic_module if native_type.generic else native_type.identity[:-1]
        return f"{self.owner(module).model_package(native_type)}.{native_type.generic or native_type.cpp_name}"

    # The package of a declaration of this module.
    def model_package(self, native_type: NativeType) -> str:
        return self.package

    def interface_type(self, interface: NativeInterface, file: JvmFile) -> str:
        return file.name(f"{self.owner(NativeBundle.module_of(interface)).package}.{interface.cpp_name}")

    # Whether a value holds an array, which the JVM compares by identity.
    def compares_content(self, native_type: NativeType) -> bool:
        return any(item.external not in self.adapters and (item.value_kind == "POLYGLUE_VALUE_BYTES" or (item.array_element is not None and item.identity[0] == "array")) for item in NativePlan.nested(native_type))

    def content_fields(self, fields: tuple[NativeField, ...]) -> bool:
        return any(self.compares_content(field.type) for field in fields)

    # The class the IDL names for an interface. A name without a package belongs to the package of the module.
    def implementation(self, interface: NativeInterface, file: JvmFile) -> str:
        name = interface.implementation
        return file.name(name if "." in name else f"{self.package}.{name}")

    def render(self, environment: Environment) -> dict[str, bytes]:
        files: dict[str, bytes] = {}

        for name, templates, context in self.public_files():
            self.add(files, environment, self.package, name, templates, context)

        # An external type is a class of the app, so its conversion has a file of its own.
        for identity, representation in self.converted.items():
            self.add(files, environment, self.internal, f"{identity[-1]}Conversion", ("conversion",), {"name": identity[-1], "mapping": self.adapters[identity], "representation": representation})

        return files

    # Renders one file from its templates. The body comes first, because it finds the imports.
    def add(self, files: dict[str, bytes], environment: Environment, package: str, name: str, templates: tuple[str, ...], context: dict[str, object]) -> None:
        nested: Collection[str] = context.pop("nested", ())
        file = JvmFile(self.language, package, self.declared if package == self.package else (), nested)
        body = "\n".join(environment.get_template(f"{self.language}/{template}.{self.suffix}.jinja").render(profile=self, file=file, **context) for template in templates)
        text = environment.get_template(f"{self.language}/file.{self.suffix}.jinja").render(file=file, body=body)
        add_output_file(files, f"{self.language}/{package.replace('.', '/')}/{self.file_stem(name)}.{self.suffix}", text, self.span)

    def file_stem(self, name: str) -> str:
        return name

    # The files of the package an app reads, one for each type of the IDL.
    def public_files(self) -> list[JvmSource]:
        plan = self.plan
        files: list[JvmSource] = [(definition.type.cpp_name, ("flags" if definition.flags else "enum",), {"definition": definition}) for definition in plan.enums]

        for record in plan.records:
            name = record.type.cpp_name

            if record.type.variant:
                files.append((name, ("variant",), {"variant": record, "nested": tuple(case.cpp_name for case in record.fields)}))
            elif not record.type.generic:
                files.append((name, ("record",), {"record": record, "name": name, "key": record.type.c_name, "parameters": (), "content": self.content_fields(record.fields)}))

        for generic in plan.generics:
            # The class compares content when one of its instances holds an array.
            content = any(self.content_fields(record.fields) for record in plan.records if record.type.generic == generic.cpp_name)
            files.append((generic.cpp_name, ("record",), {"record": generic, "name": generic.cpp_name, "key": generic.c_name, "parameters": generic.parameters, "content": content}))

        return files

    # The file of an interface or a callback, with the classes that connect it to native code below it.
    def interface_file(self, interface: NativeInterface) -> JvmSource:
        if interface.callback:
            return interface.cpp_name, ("callback", "callback-proxy"), {"interface": interface}

        templates = ("interface", *(("proxy",) if not interface.pure_static else ()), *(("implementation",) if interface.implementation else ()))
        return interface.cpp_name, templates, {"interface": interface}

    # The external types this module describes whose adapter the language calls, with their representation.
    @cached_property
    def converted(self) -> dict[tuple[str, ...], NativeType]:
        return {identity: representation for identity, representation in self.plan.cpp_representations.items() if identity in self.plan.adapters and identity[:-1] == self.module}
