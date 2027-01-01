from collections.abc import Iterable
from functools import partial

from jinja2 import Environment

from polyglue.native_bundle import NativeBundle
from polyglue.native_interface import NativeInterface
from polyglue.native_names import module_file_stem, module_folder
from polyglue.native_operation import NativeOperation
from polyglue.native_record import NativeRecord
from polyglue.native_type import NativeType
from polyglue.semantic_error import SemanticError
from polyglue.source_span import SourceSpan
from polyglue.swift_literal import SwiftLiteral
from polyglue.swift_module import SwiftModule
from polyglue.swift_names import swift_argument, swift_identifier, swift_parameter, swift_parameters
from polyglue.swift_spelling import SwiftSpelling

# The names no declaration can take: the modules and keywords a file writes, and the name every generated type writes for itself.
RESERVED_TYPES = frozenset({"Any", "AnyObject", "DerivedInterface", "Foundation", "NativeObject", "PolyGlue", "Self", "Swift"})
# The names the body of an internal method uses besides its parameters.
RESERVED_PARAMETERS = frozenset({"callback", "completion", "cookie", "details", "function", "memory", "object", "operation", "owner", "reply", "result", "self", "storedOwner"})
# The endings of the generated types that stand for a declaration inside the module.
INTERNAL_SUFFIXES = ("Bridge", "Proxy", "Statics")


class SwiftProfile:
    def __init__(self, module: SwiftModule, span: SourceSpan) -> None:
        self.module = module
        self.plan = module.plan
        self.span = span
        # The interfaces of other modules that an interface of this one extends.
        self.foreign = {ancestor.c_name: ancestor for interface in self.plan.interfaces for ancestor in interface.ancestors if tuple(ancestor.identity.split(".")[:-1]) != self.plan.module}
        self.validate()

    def validate(self) -> None:
        self.validate_names()
        self.validate_modules()

        for record in self.plan.records:
            # A record without references is Hashable, so no field or case can take the name of its hashValue property.
            if not record.type.holds_capability and any(field.cpp_name[:1].lower() + field.cpp_name[1:] == "hashValue" for field in record.fields):
                raise SemanticError("SWIFT_NAME_COLLISION", f"Swift records reserve the member name hashValue: {record.type.cpp_name}. Rename it with @swift.name", self.plan.place(record.type.cpp_name, self.span))

        for interface in self.plan.interfaces:
            self.validate_interface(interface)

    def validate_names(self) -> None:
        names = [*self.module.names.values(), *(alias.cpp_name for alias in self.plan.aliases)]
        generated = {f"{name}{suffix}" for name in names for suffix in INTERNAL_SUFFIXES}

        # An instance of a generic record can have the name of another declaration.
        for name in sorted(names):
            if names.count(name) > 1:
                raise SemanticError("SWIFT_NAME_COLLISION", f"Swift type name is used twice: {name}. Rename one with @swift.name", self.plan.place(name, self.span))

            if name in RESERVED_TYPES:
                raise SemanticError("SWIFT_NAME_COLLISION", f"Swift reserves the type name {name}. Rename it with @swift.name", self.plan.place(name, self.span))

            if name in generated:
                raise SemanticError("SWIFT_NAME_COLLISION", f"Swift type has the name of a generated type: {name}. Rename it with @swift.name", self.plan.place(name, self.span))

    # Swift reads the name of a module as a type when a visible type has the same name.
    def validate_modules(self) -> None:
        modules = {module.name for module in self.module.reached.values() if module is not self.module}

        for module in self.module.reached.values():
            for name in sorted(modules & set(module.names.values())):
                raise SemanticError("SWIFT_NAME_COLLISION", f"The Swift module {name} has the name of the type {'.'.join(module.plan.module)}.{name}, so no other module can name its types. Rename the module with targets.swift.module", self.span)

    def validate_interface(self, interface: NativeInterface) -> None:
        implemented = interface.implementable_in("swift")
        # A class that Swift only calls inherits the static members of its base class, and Swift cannot declare one again.
        inherited = {constant.cpp_name for ancestor in interface.ancestors if not ancestor.implementable_in("swift") for constant in ancestor.constants}
        repeated = [constant.cpp_name for constant in interface.constants if constant.cpp_name in inherited and not implemented]

        if repeated:
            raise SemanticError("SWIFT_NAME_COLLISION", f"The Swift class {interface.cpp_name} already inherits the constant {repeated[0]}. Rename it with @swift.name", self.plan.place(f"{interface.cpp_name}.{repeated[0]}", self.span))

        # A Swift protocol can refine another protocol but not a class, so an interface Swift implements cannot inherit one Swift only calls.
        if interface.ancestors and implemented and not interface.ancestors[0].implementable_in("swift"):
            raise SemanticError("NATIVE_UNSUPPORTED", f"Swift implements {interface.cpp_name} but only calls its base {interface.ancestors[0].cpp_name}, so it cannot inherit it", self.plan.place(interface.cpp_name, self.span))

    def render(self, environment: Environment) -> dict[str, bytes]:
        plan = self.plan
        environment.filters.update(swift_id=swift_identifier, swift_argument=swift_argument, swift_parameter=swift_parameter)
        environment.globals.update(swift_parameters=lambda arguments, reserved: swift_parameters(arguments, frozenset(reserved), plan.words), swift_labels=lambda arguments: tuple(argument.cpp_name for argument in arguments), reserved=RESERVED_PARAMETERS)
        files: dict[str, str] = {}

        for definition in plan.enums:
            template = "flags" if definition.flags else "enum"
            self.add(files, definition.type.cpp_name, self.text(environment, (template,), (), definition=definition, conformances=self.conformances(definition.type, definition.flags)))

        for record in plan.records:
            self.render_record(environment, record, files)

        for alias in plan.aliases:
            self.add(files, alias.cpp_name, self.text(environment, ("alias",), (alias.type,), alias=alias))

        for interface in plan.interfaces:
            self.render_interface(environment, interface, files)

        for name, ancestor in sorted(self.foreign.items()):
            owner = self.module.reached[tuple(ancestor.identity.split(".")[:-1])]
            descendants = self.descendants(ancestor)
            self.add(files, ancestor.cpp_name, self.text(environment, ("bridge-extended",), (), (owner.name,), interface=ancestor, module=owner.name, descendants=descendants), True)

        for identity, representation in plan.external_representations.items():
            if identity in self.module.adapters:
                mapping = self.module.adapters[identity]
                references = (*mapping.references, *(mapping.adapter.references if mapping.adapter is not None else ()))
                self.add(files, identity[-1], self.text(environment, ("bridge-external",), (representation,), references, name=identity[-1], mapping=mapping, representation=representation), True)

        if plan.constants:
            self.add(files, "Constants", self.text(environment, ("constants",), tuple(constant.type for constant in plan.constants)))

        files |= self.implementations(environment)
        files["c/module.c"] = environment.get_template("swift/module.c.jinja").render()
        files["c/module.modulemap"] = environment.get_template("swift/module.modulemap.jinja").render(module=self.module.name, folder=module_folder(plan.module))
        return {name: text.encode("utf-8") for name, text in files.items()}

    # Two declarations never share a file, also where the file system ignores case. An internal file converts a type that this module does not declare.
    def add(self, files: dict[str, str], name: str, text: str, internal: bool = False) -> None:
        stem = self.plan.files.stem(name)
        path = f"swift/internal/{stem}+Bridge.swift" if internal else f"swift/{stem}.swift"

        if path.casefold() in {known.casefold() for known in files}:
            raise SemanticError("SWIFT_NAME_COLLISION", f"Two Swift declarations give the same file {path}. Rename one with @swift.name", self.plan.place(name, self.span))

        files[path] = text

    # Renders one file from its templates, with one spelling for the types they name. A file that converts values imports the support and the C module.
    def text(self, environment: Environment, templates: tuple[str, ...], types: Iterable[NativeType], references: tuple[str, ...] = (), **context: object) -> str:
        names = SwiftSpelling(self.module, types, frozenset(self.foreign))
        imports = {*names.imports, *references}

        if any(template.startswith("bridge-") for template in templates):
            imports |= {"PolyGlue", f"{self.module.name}C", *names.converters}

        header = environment.get_template("swift/imports.jinja").render(imports=sorted(imports))
        literal = SwiftLiteral(names, self.plan.enum_member_names)
        return header + "\n".join(environment.get_template(f"swift/{template}.swift.jinja").render(names=names, literal=literal, plan=self.plan, **context) for template in templates)

    def conformances(self, native_type: NativeType, hashable: bool) -> str:
        names = SwiftSpelling(self.module, ())
        failure = native_type.c_name in self.module.errors
        return ", ".join(names.standard(name) for name in (*(("Error",) if failure else ()), *(("Hashable",) if hashable else ()), "Sendable"))

    def render_record(self, environment: Environment, record: NativeRecord, files: dict[str, str]) -> None:
        name = record.type.cpp_name
        types = tuple(field.type for field in record.fields)
        template = "variant" if record.type.variant else "record"
        conformances = self.conformances(record.type, not record.type.holds_capability)
        self.add(files, name, self.text(environment, (template, f"bridge-{template}"), types, record=record, type_name=name, conformances=conformances, measured=self.measured(record)))

    # Whether Swift would compare a field in another way than the other languages: a number that is not one, a zero with a sign, or a success without a value.
    def measured(self, record: NativeRecord) -> bool:
        names = SwiftSpelling(self.module, ())
        return not record.type.holds_capability and any(field.type.c_name != "void" and names.exact(field.type, "value") != "value" for field in record.fields)

    def render_interface(self, environment: Environment, interface: NativeInterface, files: dict[str, str]) -> None:
        signatures = NativeBundle.signature_types(interface)

        if interface.callback:
            self.add(files, interface.cpp_name, self.text(environment, ("callback", "bridge-callback"), signatures, interface=interface))
            return

        constants = tuple(constant.type for constant in interface.constants)

        if interface.constant_group:
            self.add(files, interface.cpp_name, self.text(environment, ("interface",), constants, interface=interface, own=()))
            return

        inherited = SwiftProfile.inherited(interface)
        own = () if interface.implementable_in("swift") else tuple(operation for _, operation in inherited)
        methods = [(interface, operation) for operation in (*interface.statics, *interface.operations)] + inherited
        table = [(owner, operation) for owner in (*reversed(interface.ancestors), interface) for operation in owner.operations]
        types = (*(SwiftSpelling.reference(ancestor) for ancestor in interface.ancestors), *constants, *signatures, *SwiftProfile.types(own))
        self.add(files, interface.cpp_name, self.text(environment, ("interface", "bridge-interface"), types, interface=interface, own=own, methods=methods, table=table, descendants=self.descendants(interface)))

    @staticmethod
    def types(operations: Iterable[NativeOperation]) -> tuple[NativeType, ...]:
        return tuple(item for operation in operations for item in (operation.result, *(argument.type for argument in operation.arguments)))

    # The operations a class declares again: a class that Swift only calls inherits the ones of its base class, and a proxy or a class writes the ones of a protocol.
    @staticmethod
    def inherited(interface: NativeInterface) -> list[tuple[NativeInterface, NativeOperation]]:
        inherited = []

        for ancestor in interface.ancestors:
            if not interface.implementable_in("swift") and not ancestor.implementable_in("swift"):
                break

            inherited.extend((ancestor, operation) for operation in ancestor.operations)

        return inherited

    # The interfaces of this module that extend an interface, with the most derived ones first.
    def descendants(self, interface: NativeInterface) -> tuple[NativeInterface, ...]:
        found = (item for item in self.plan.interfaces if any(ancestor.c_name == interface.c_name for ancestor in item.ancestors))
        return tuple(sorted(found, key=lambda item: (-len(item.ancestors), item.c_name)))

    # The files of the classes that the IDL names. The app compiles the Swift file, because the module cannot name a class of the app.
    def implementations(self, environment: Environment) -> dict[str, str]:
        created = [interface for interface in self.plan.interfaces if interface.implementation]
        stem = self.plan.files.stem(f"{module_file_stem(self.plan.module)}-implementations")
        render = partial(self.implementation, environment, created)
        return {f"swift/implementations/{stem}.{extension}": render(extension) for extension in ("c", "swift")} if created else {}

    def implementation(self, environment: Environment, created: list[NativeInterface], extension: str) -> str:
        return environment.get_template(f"swift/implementations.{extension}.jinja").render(plan=self.plan, interfaces=created, module=self.module.name)
