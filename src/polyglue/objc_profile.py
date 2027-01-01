from collections.abc import Mapping, Sequence

from jinja2 import Environment

from polyglue.instance_naming import InstanceNaming
from polyglue.naming_policy import NamingPolicy
from polyglue.native_field import NativeField
from polyglue.native_interface import NativeInterface
from polyglue.native_names import module_file_stem
from polyglue.native_operation import NativeOperation
from polyglue.native_plan import NativePlan
from polyglue.native_record import NativeRecord
from polyglue.native_type import NativeType
from polyglue.note_renderer import NoteRenderer
from polyglue.objc_bridge import ObjcBridge
from polyglue.objc_literal import ObjcLiteral
from polyglue.objc_methods import ObjcMethods
from polyglue.objc_names import METHOD_FAMILY, OBJECT_PROPERTIES, check_cpp_macros, check_macro, objc_parameters
from polyglue.objc_swift_names import ObjcSwiftNames
from polyglue.objc_types import ObjcTypes
from polyglue.output_files import add_output_file
from polyglue.semantic_error import SemanticError
from polyglue.source_span import SourceSpan

# Swift imports each generated type under its bare name, so a keyword or a module the importer needs would be a real collision there.
IMPORT_TYPES = frozenset({"Any", "AnyObject", "Foundation", "NSObject", "ObjectiveC", "Self", "Swift", "Type"})
SUPPORT_CLASSES = frozenset({"NSData", "NSDate", "NSDateComponents", "NSDictionary", "NSNumber", "NSObject", "NSSet", "NSString", "PolyGlueAsyncCall", "PolyGlueData", "PolyGlueObject", "PolyGlueResult", "PolyGlueServiceRegistry", "PolyGlueStatus", "PolyGlueStream", "PolyGlueWeakRef"})
SYSTEM_MODULES = frozenset({"Combine", "Darwin", "Dispatch", "Foundation", "ObjectiveC", "PolyGlueObjC", "Swift"})


class ObjcProfile:
    def __init__(self, plan: NativePlan, span: SourceSpan, *, module: str | None, prefix: str | None, imports: "Mapping[tuple[str, ...], ObjcProfile]", swift_names: ObjcSwiftNames, cancellable: bool, naming: NamingPolicy) -> None:
        plan = InstanceNaming.plan(plan)
        default_scope = "".join(word.capitalize() for word in plan.namespace.replace("::", "_").split("_"))
        self.module = module if module is not None else default_scope
        self.prefix = prefix if prefix is not None else default_scope
        self.plan = plan
        self.span = span
        self.imports = imports
        self.swift_names = swift_names
        self.cancellable = cancellable
        self.naming = naming
        self.types = ObjcTypes(plan, self.prefix, {item.module: imports[item.module].types for item in plan.imports})
        self.methods = ObjcMethods(self.types, swift_names.enabled)
        self.literal = ObjcLiteral(self.types, plan.enum_member_names)
        self.validate()

    def validate(self) -> None:
        if self.module in SYSTEM_MODULES:
            raise SemanticError("OBJC_NAME_COLLISION", f"Objective-C module conflicts with an Apple SDK module: {self.module}", self.span)

        self.validate_symbols()

        for record in self.plan.records:
            self.validate_type(record.type.cpp_name)
            self.validate_record(record)

        for definition in self.plan.enums:
            self.validate_type(definition.type.cpp_name)

        for interface in self.plan.interfaces:
            self.validate_type(interface.cpp_name)
            self.validate_interface(interface)

    def place(self, name: str) -> SourceSpan:
        return self.plan.place(name, self.span)

    def validate_type(self, name: str) -> None:
        if name in IMPORT_TYPES or f"{self.prefix}{name}" in SUPPORT_CLASSES:
            raise SemanticError("OBJC_NAME_COLLISION", f"Objective-C type conflicts with a Swift importer name or Foundation declaration: {name}. Rename it with @objc.name", self.place(name))

    # Every name of a module is global in Objective-C.
    def validate_symbols(self) -> None:
        symbols: set[str] = set()
        plan = self.plan
        names = [self.types.name(item.type) for item in (*plan.records, *plan.enums)] + [self.types.interface_name(interface) for interface in plan.interfaces]
        names += [f"{self.types.name(record.type)}Tag" for record in plan.records if record.type.variant]
        names += [f"{self.types.interface_name(interface)}Proxy" for interface in plan.interfaces if not interface.callback and interface.implementable_in("objc")]
        names += [f"{self.types.name(definition.type)}{member.cpp_name}" for definition in plan.enums for member in definition.members]
        names += [self.constant_name(constant) for constant in plan.constants] + [self.member_name(interface, constant) for interface in plan.interfaces for constant in interface.constants]

        for symbol in names:
            if symbol in symbols:
                raise SemanticError("OBJC_NAME_COLLISION", f"Objective-C symbol is already used: {symbol}", self.span)

            symbols.add(symbol)

    def validate_record(self, record: NativeRecord) -> None:
        for field in record.fields:
            name = self.case_name(field) if record.type.variant else field.cpp_name
            owner = f"{record.type.cpp_name}.{field.cpp_name}"
            check_macro(name, f"field {owner}", self.place(owner))

            if name in OBJECT_PROPERTIES or METHOD_FAMILY.match(name) or (record.type.variant and name == "tag"):
                raise SemanticError("OBJC_NAME_COLLISION", f"Objective-C property conflicts with an NSObject member, the tag of a variant or an ARC convention: {owner}. Rename it with @objc.name", self.place(owner))

    def validate_interface(self, interface: NativeInterface) -> None:
        implemented = interface.implementable_in("objc")

        # A protocol cannot inherit a class, so an interface Objective-C implements needs a base that Objective-C may implement too.
        if implemented and interface.ancestors and not interface.ancestors[0].implementable_in("objc"):
            raise SemanticError("NATIVE_UNSUPPORTED", f"Interface {interface.cpp_name} is implemented in Objective-C but inherits {interface.ancestors[0].cpp_name}, which Objective-C only calls", self.place(interface.cpp_name))

        # Objective-C calls static operations through a class.
        if implemented and interface.statics:
            raise SemanticError("NATIVE_UNSUPPORTED", f"Objective-C calls static operations only on an interface it cannot implement. Remove +objc from {interface.cpp_name} or move the static operations", self.place(interface.cpp_name))

        for operation in (*interface.operations, *interface.statics):
            self.validate_operation(interface, operation)

        # Overloads and renamed operations must still end with distinct selectors, separately for instance and class methods. An interface also has the methods of every interface it inherits.
        chain = (*interface.ancestors, interface)

        for operations in ([(owner, operation) for owner in chain for operation in owner.operations], [(owner, operation) for owner in chain for operation in owner.statics]):
            selectors: set[str] = set()

            for method, selector in ((operation, selector) for owner, operation in operations for selector in self.selectors(owner, operation)):
                if selector in selectors:
                    raise SemanticError("OBJC_NAME_COLLISION", f"Objective-C selector is already used in {interface.cpp_name}: {selector}. Give each overload a distinct @objc.name", self.place(f"{interface.cpp_name}.{method.cpp_name}"))

                selectors.add(selector)

    def validate_operation(self, interface: NativeInterface, operation: NativeOperation) -> None:
        owner = f"{interface.cpp_name}.{operation.cpp_name}"
        self.methods.check_selector(operation, self.place(owner))

        if self.methods.gives_ownership(operation):
            raise SemanticError("OBJC_NAME_COLLISION", f"Objective-C callers own the object that a method such as {owner} returns, because of how its name starts. Rename it with @objc.name", self.place(owner))

        if interface.callback:
            return

        check_macro(operation.cpp_name, f"operation {owner}", self.place(owner))

        # Swift reads a method named subscript as a subscript, which needs another declaration.
        if operation.cpp_name == "subscript" and self.swift_names.enabled:
            raise SemanticError("OBJC_NAME_COLLISION", f"Swift imports no Objective-C method named subscript, so it cannot name the operation {owner}. Rename it with @objc.name", self.place(owner))

        for argument in operation.arguments[1:]:
            check_macro(argument.cpp_name, f"parameter {argument.cpp_name} of {owner}", self.place(owner))

    def selectors(self, interface: NativeInterface, operation: NativeOperation) -> list[str]:
        keywords = [self.methods.keywords(operation), *([self.methods.start_keywords(operation)] if operation.asynchronous and self.starts(interface) else [])]
        return [self.methods.selector(names) for names in keywords]

    # With the cancellable setting of its module, a class that Objective-C only calls also starts each of its async operations as a call it can cancel.
    def starts(self, interface: NativeInterface) -> bool:
        owner = self.imports.get(tuple(interface.identity.split(".")[:-1]), self)
        return owner.cancellable and not interface.implementable_in("objc")

    # The systems that have an operation, when other systems have its interface.
    @staticmethod
    def guard(interface: NativeInterface, operation: NativeOperation, notes: NoteRenderer) -> str:
        owner = next(item for item in (interface, *interface.ancestors) if operation in item.operations)
        return notes.guard(interface.c_name, f"{owner.c_name}.{operation.c_name}")

    # A class inherits the methods of its base class, and writes the ones of a protocol.
    @staticmethod
    def inherits_methods(interface: NativeInterface) -> bool:
        return bool(interface.ancestors) and not interface.implementable_in("objc") and not interface.ancestors[0].implementable_in("objc")

    # A case is a class factory and a property, both named after it in lower camel case.
    @staticmethod
    def case_name(case: NativeField) -> str:
        return case.cpp_name[:1].lower() + case.cpp_name[1:]

    def constant_name(self, constant: NativeField) -> str:
        return f"{self.prefix}{constant.cpp_name}"

    # A constant of an interface joins the name of the interface and its own, such as AppThemeDark for Theme.Dark.
    def member_name(self, interface: NativeInterface, constant: NativeField) -> str:
        return f"{self.prefix}{interface.cpp_name}{constant.cpp_name[:1].upper()}{constant.cpp_name[1:]}"

    # The instance variable behind each property of a record. A name that another property has takes a Value suffix, because a synthesized property hides the variable.
    @staticmethod
    def stored_names(record: NativeRecord) -> tuple[str, ...]:
        properties = {field.cpp_name for field in record.fields}
        names: list[str] = []

        for field in record.fields:
            name = f"stored{field.cpp_name[:1].upper()}{field.cpp_name[1:]}"

            while name in properties or name in names:
                name += "Value"

            names.append(name)

        return tuple(names)

    # A record whose fields declare defaults has a second initializer, which takes only the fields that need a value.
    @staticmethod
    def defaults(record: NativeRecord) -> bool:
        return any(field.default is not None for field in record.fields)

    @staticmethod
    def required(record: NativeRecord) -> list[NativeField]:
        return [field for field in record.fields if not field.omittable]

    def default_values(self, record: NativeRecord, literal: ObjcLiteral) -> list[str]:
        names = iter(objc_parameters(field.cpp_name for field in self.required(record)))
        return [next(names) if not field.omittable else "nil" if field.default is None else literal.value(field.type, field.default) for field in record.fields]

    # The Swift name of a type drops only the affixes Objective-C naming added: the class prefix, and the naming prefix and suffix when the name came from the naming policy rather than an explicit name.
    def swift_type(self, item: NativeType | NativeInterface) -> str:
        interface = isinstance(item, NativeInterface)
        logical = item.identity.split(".")[-1] if isinstance(item, NativeInterface) else item.identity[-1]
        category = "interfaces" if interface or item.variant else "flags" if item.nominal == "flags" else "enums" if item.nominal else "records"
        rule = self.naming.rule(category)
        core = item.cpp_name

        if self.naming.apply(category, logical) == core:
            core = core.removesuffix(rule.suffix or "") if self.swift_names.remove_suffix else core
            core = core.removeprefix(rule.prefix or "") if self.swift_names.remove_prefix else core

        return core if self.swift_names.remove_prefix else self.prefix + core

    # Swift takes the Objective-C name when a declaration gives no other one.
    def swift_attribute(self, name: str, item: NativeType | NativeInterface, suffix: str = "") -> str:
        swift = f"{self.swift_type(item)}{suffix}"
        return f" NS_SWIFT_NAME({swift})" if self.swift_names.enabled and swift != name else ""

    def swift_name(self, name: str, item: NativeType | NativeInterface) -> str:
        attribute = self.swift_attribute(name, item)
        return f"{attribute.strip()}\n" if attribute else ""

    # The importer drops a word that repeats a type, so a name with more than one word is written out.
    def initializer_name(self, fields: Sequence[NativeField]) -> str:
        plain = all(field.cpp_name.islower() for field in fields if self.types.is_object(field.type))
        return "" if plain or not self.swift_names.enabled else f" NS_SWIFT_NAME(init({''.join(f'{field.cpp_name}:' for field in fields)}))"

    def factory_name(self, variant: NativeType, case: NativeField) -> str:
        name = self.case_name(case)
        plain = name.islower() and not variant.cpp_name.lower().endswith(name)
        return "" if plain or not self.swift_names.enabled else f" NS_SWIFT_NAME({name}({'' if case.type.c_name == 'void' else '_:'}))"

    # Swift reads a constant in camelCase, and an explicit @objc.name keeps its spelling.
    def constant_attribute(self, constant: NativeField) -> str:
        return f" NS_SWIFT_NAME({self.constant_swift_name(constant)})" if self.swift_names.enabled else ""

    def constant_swift_name(self, constant: NativeField) -> str:
        policy = self.naming.apply("constants", constant.logical_name) == constant.cpp_name
        return self.plan.words.resolve(constant.logical_name, "camelCase") if policy else constant.cpp_name

    # Swift reads the constant as a member of the class. A protocol has no such members, so there it keeps one flat name.
    def member_attribute(self, interface: NativeInterface, constant: NativeField) -> str:
        name = self.member_name(interface, constant).removeprefix(self.prefix) if interface.implementable_in("objc") else f"{self.swift_type(interface)}.{self.constant_swift_name(constant)}"
        return f" NS_SWIFT_NAME({name})" if self.swift_names.enabled else ""

    # The line that opens the class or the protocol of an interface.
    def declaration(self, interface: NativeInterface) -> str:
        name = self.types.interface_name(interface)
        base = interface.ancestors[0] if interface.ancestors else None

        if interface.implementable_in("objc"):
            return f"@protocol {name} <{self.types.interface_name(base) if base is not None else 'NSObject'}>"

        if self.inherits_methods(interface):
            return f"@interface {name} : {self.types.interface_name(interface.ancestors[0])}"

        return f"@interface {name} : NSObject{f' <{self.types.interface_name(base)}>' if base is not None else ''}"

    def interface_types(self, interface: NativeInterface) -> list[NativeType]:
        operations = (*interface.operations, *interface.statics)
        return [native_type for operation in operations for native_type in (operation.result, *(argument.type for argument in operation.arguments))] + [constant.type for constant in interface.constants]

    def render(self, environment: Environment) -> dict[str, bytes]:
        bundle = environment.globals["bundle"]
        check_cpp_macros(bundle.plan, self.span)
        environment.globals.update(profile=self, plan=self.plan, types=self.types, methods=self.methods, literal=self.literal, objc_parameters=objc_parameters)
        headers = self.headers(environment)
        files = headers | {f"internal/{name}": text for name, text in (self.constants(environment) | ObjcBridge(bundle, self.types).render(environment)).items()}
        files["module.modulemap"] = environment.get_template("objc/module.modulemap.jinja").render(headers=sorted(headers))
        output: dict[str, bytes] = {}

        for name, text in files.items():
            add_output_file(output, f"objc/{name}", text, self.span)

        return output

    def headers(self, environment: Environment) -> dict[str, str]:
        files: dict[str, str] = {}
        plan = self.plan

        for definition in plan.enums:
            files[f"{self.types.type_stem(definition.type)}.h"] = environment.get_template("objc/enum.h.jinja").render(definition=definition)

        for record in plan.records:
            template = "variant" if record.type.variant else "record"
            scope = self.types.scope((field.type for field in record.fields), self.types.name(record.type))
            files[f"{self.types.type_stem(record.type)}.h"] = environment.get_template(f"objc/{template}.h.jinja").render(record=record, variant=record, scope=scope, required=self.required(record), defaults=self.defaults(record))

        for interface in plan.interfaces:
            support = ("async-call",) if self.starts(interface) and any(operation.asynchronous for operation in (*interface.operations, *interface.statics)) else ()
            scope = self.types.scope(self.interface_types(interface), self.types.interface_name(interface), () if interface.callback else support, interface.ancestors[:1])
            template = "callback" if interface.callback else "interface"
            files[self.header(interface.c_name)] = environment.get_template(f"objc/{template}.h.jinja").render(interface=interface, scope=scope, declaration=self.declaration(interface))

        if plan.constants:
            files[self.header(self.constants_name)] = environment.get_template("objc/constants.h.jinja").render(scope=self.types.scope(constant.type for constant in plan.constants))

        return files

    @property
    def constants_name(self) -> str:
        return f"{module_file_stem(self.plan.module)}-constants"

    def header(self, c_name: str) -> str:
        return f"{self.types.stem(self.plan.module, c_name)}.h"

    # An object cannot be a constant of a header, so its value is in the file of its interface, or in one of its own.
    def objects(self, interface: NativeInterface) -> list[tuple[NativeField, str]]:
        return [(constant, self.member_name(interface, constant)) for constant in interface.constants if self.types.is_object(constant.type)]

    def constants(self, environment: Environment) -> dict[str, str]:
        groups = {self.constants_name: [(constant, self.constant_name(constant)) for constant in self.plan.constants if self.types.is_object(constant.type)]}
        groups |= {interface.c_name: self.objects(interface) for interface in self.plan.interfaces if interface.constant_group}
        template = environment.get_template("objc/constants.mm.jinja")
        return {f"{self.types.stem(self.plan.module, name)}.mm": template.render(constants=constants, header=self.header(name)) for name, constants in groups.items() if constants}
