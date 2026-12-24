import re
from collections.abc import Sequence

from jinja2 import Environment

from polyglue.instance_naming import InstanceNaming
from polyglue.naming_policy import NamingPolicy
from polyglue.native_constants import c_float, c_string, integer
from polyglue.native_defaults import objc_default
from polyglue.native_field import NativeField
from polyglue.native_interface import NativeInterface
from polyglue.native_names import module_file_stem
from polyglue.native_operation import NativeOperation
from polyglue.native_plan import NativePlan
from polyglue.native_record import NativeRecord
from polyglue.native_type import NativeType
from polyglue.objc_swift_names import ObjcSwiftNames
from polyglue.output_files import add_output_file
from polyglue.scalar_value import ScalarValue
from polyglue.semantic_error import SemanticError
from polyglue.source_span import SourceSpan

METHOD_FAMILY = re.compile(r"(?:alloc|copy|init|mutableCopy|new)(?:[A-Z]|$)")
OBJECT_PROPERTIES = {"autorelease", "class", "dealloc", "debugDescription", "description", "hash", "isProxy", "release", "retain", "retainCount", "self", "superclass"}
# The macros every Foundation header brings, which replace a member of the same name before the compiler sees it. The native contract already refuses the names that C and C++ reserve.
OBJC_MACROS = {"EOF", "FALSE", "INFINITY", "NAN", "NO", "NULL", "Nil", "TRUE", "YES", "nil"}
# Swift imports each generated type under its bare name, so a keyword, a module the importer needs or a support type in the same module would be a real collision there.
# The parameters a generated declaration adds after the IDL ones, and the words a parameter cannot take because Objective-C gives them meaning in a method or block.
OBJC_PARAMETER_NAMES = frozenset({"_cmd", "bycopy", "byref", "completion", "error", "id", "in", "inout", "instancetype", "nil", "oneway", "out", "result", "self", "super"})
IMPORT_TYPES = {"Any", "AnyObject", "Foundation", "NSObject", "ObjcStatus", "ObjectiveC", "ObjectiveCHost", "Self", "Swift", "Type"}
TIME_IMPORTS = {"ObjcDate", "ObjcDuration", "ObjcTimestamp"}
CANCELLATION_IMPORTS = {"ObjcAsyncCall", "ObjcCancellationSource", "ObjcCancellationToken"}
SUPPORT_CLASSES = {
    "NSData",
    "NSDictionary",
    "NSNumber",
    "NSObject",
    "NSSet",
    "NSString",
    "PolyGlueDate",
    "PolyGlueDuration",
    "PolyGlueObjcAsyncCall",
    "PolyGlueObjcCancellationSource",
    "PolyGlueObjcCancellationToken",
    "PolyGlueObjcData",
    "PolyGlueObjcHost",
    "PolyGlueObjcProvider",
    "PolyGlueObjcServiceObservation",
    "PolyGlueObjcWeakRef",
    "PolyGlueStatus",
    "PolyGlueTimestamp",
}
SYSTEM_MODULES = {"Combine", "Darwin", "Dispatch", "Foundation", "ObjectiveC", "Swift"}
TIME_CLASSES = {"date": "PolyGlueDate", "timestamp": "PolyGlueTimestamp", "duration": "PolyGlueDuration"}
VARIANT_MEMBERS = {"tag"}


# A selector keyword is an Objective-C identifier.
SELECTOR_PART = re.compile(r"[A-Za-z][A-Za-z0-9]*")
# A Swift importer name either stands on its own line before a declaration or follows it on the same line, and its argument nests one level of parentheses.
SWIFT_NAMES = re.compile(r"(?m)^NS_SWIFT_NAME\((?:[^()\n]|\([^()\n]*\))*\)\n| NS_SWIFT_(?:ASYNC_)?NAME\((?:[^()\n]|\([^()\n]*\))*\)")


class ObjcProfile:
    def __init__(self, plan: NativePlan, span: SourceSpan, *, module: str | None, prefix: str | None, imports: "dict[tuple[str, ...], ObjcProfile] | None" = None, header: str | None = None, swift_names: ObjcSwiftNames | None = None, naming: NamingPolicy | None = None) -> None:
        plan = InstanceNaming.plan(plan)
        default_scope = "".join(word.capitalize() for word in plan.namespace.replace("::", "_").split("_"))
        self.module = module if module is not None else default_scope
        self.prefix = prefix if prefix is not None else default_scope
        self.header = header or module_file_stem(plan.module)
        self.files = plan.files
        self.umbrella = self.file(f"{module_file_stem(plan.module)}-objc.h")
        self.span = span
        # The external types whose Objective-C mapping names a host class and adapter, which the public API uses in place of the representation.
        self.adapters = plan.adapters
        self.plan = plan
        self.swift_names = swift_names or ObjcSwiftNames()
        self.naming = naming
        imports = imports or {}
        # A declaration of a dependency keeps the Objective-C name its own module gives it, and that module's Clang module and private header declare it.
        self.external = {native_type.identity: imports[item.module] for item in plan.imports for native_type in item.types}
        # The result classes an inherited operation names belong to the module that declares the operation.
        self.containers = {name: imports[module] for name, module in plan.inherited_containers.items()}
        self.dependencies = sorted({imports[item.module].module: imports[item.module] for item in plan.imports}.values(), key=lambda dependency: dependency.module)
        # A base of another module is a class or a protocol here too, so a derived interface subclasses or refines it.
        self.call_only = frozenset(interface.cpp_name for interface in (*plan.interfaces, *(ancestor for interface in plan.interfaces for ancestor in interface.ancestors)) if not interface.callback and not interface.implementable_in("objc"))
        self.callbacks = {interface.c_name: interface for interface in plan.interfaces if interface.callback}
        self.interfaces = tuple(interface for interface in plan.interfaces if not interface.callback)

        # A protocol cannot inherit a class, so an interface Objective-C implements needs a base that Objective-C may implement too.
        for interface in self.interfaces:
            if interface.ancestors and interface.cpp_name not in self.call_only and interface.ancestors[0].cpp_name in self.call_only:
                raise SemanticError("NATIVE_UNSUPPORTED", f"Interface {interface.cpp_name} is implemented in Objective-C but inherits {interface.ancestors[0].cpp_name}, which Objective-C only calls", span)
        plan_types = [field.type for record in plan.records for field in record.fields] + [native_type for interface in plan.interfaces for native_type in self.interface_types(interface)] + [constant.type for constant in plan.constants]
        time_types = TIME_IMPORTS if self.uses_time(plan_types) else set()
        cancellation_types = CANCELLATION_IMPORTS if self.uses_cancellation(plan_types) or any(self.declares_async(interface) for interface in self.interfaces) else set()
        service_types = {"ServiceObservation"} if any(not interface.pure_static for interface in self.interfaces) else set()
        data_types = {"ObjcData"} if plan.uses_buffers else set()
        self.weak = self.uses_weak(plan_types)
        weak_types = {"ObjcWeakRef"} if self.weak else set()
        self.import_types = IMPORT_TYPES | time_types | cancellation_types | service_types | data_types | weak_types

        if self.module in SYSTEM_MODULES:
            raise SemanticError("OBJC_NAME_COLLISION", f"Objective-C module conflicts with an Apple SDK module: {self.module}", span)

        symbols = {f"{self.prefix}{record.type.cpp_name}" for record in plan.records}

        for interface in plan.interfaces:
            for suffix in ("", "Bind", "Connect", "Service"):
                symbol = f"{self.prefix}{interface.cpp_name}{suffix}"

                if symbol in symbols:
                    raise SemanticError("OBJC_NAME_COLLISION", f"Objective-C interface symbol is already used: {symbol}", span)

                symbols.add(symbol)

        for result in plan.results:
            symbol = f"{self.prefix}{self.result_name(result)}"

            if symbol in symbols:
                raise SemanticError("OBJC_NAME_COLLISION", f"Objective-C result symbol is already used: {symbol}", span)

            symbols.add(symbol)

        for constant in plan.constants:
            symbol = self.constant_name(constant)

            if symbol in symbols:
                raise SemanticError("OBJC_NAME_COLLISION", f"Objective-C constant symbol is already used: {symbol}", span)

            symbols.add(symbol)

        for array in self.arrays(plan):
            symbol = f"{self.prefix}{self.array_name(array)}"

            if symbol in symbols:
                raise SemanticError("OBJC_NAME_COLLISION", f"Objective-C array symbol is already used: {symbol}", span)

            symbols.add(symbol)

        for definition in plan.enums:
            name = definition.type.cpp_name
            self.validate_type(name, span)
            public_name = f"{self.prefix}{name}"

            for symbol in (public_name, *(f"{public_name}{member.cpp_name}" for member in definition.members)):
                if symbol in symbols:
                    raise SemanticError("OBJC_NAME_COLLISION", f"Objective-C nominal symbol is already used: {symbol}", span)

                symbols.add(symbol)

        for record in plan.records:
            self.validate_type(record.type.cpp_name, span)

            if record.omittable_fields:
                options_symbol = f"{self.prefix}{record.type.cpp_name}Options"

                if options_symbol in symbols:
                    raise SemanticError("OBJC_NAME_COLLISION", f"Objective-C options symbol is already used: {options_symbol}", span)

                symbols.add(options_symbol)

            if record.type.variant:
                tag_symbol = self.variant_tag(record.type)

                if tag_symbol in symbols:
                    raise SemanticError("OBJC_NAME_COLLISION", f"Objective-C variant tag symbol is already used: {tag_symbol}", span)

                symbols.add(tag_symbol)

                for case in record.fields:
                    name = self.case_name(case)
                    self.validate_member(name, f"variant case {record.type.cpp_name}.{case.cpp_name}", span)

                    if name in OBJECT_PROPERTIES or name in VARIANT_MEMBERS or METHOD_FAMILY.match(name):
                        raise SemanticError("OBJC_NAME_COLLISION", f"Objective-C variant case conflicts with an NSObject member, the tag property or an ARC convention: {case.cpp_name}", span)

                continue

            for field in record.fields:
                self.validate_macro(field.cpp_name, f"field {record.type.cpp_name}.{field.cpp_name}", span)

                if field.cpp_name in OBJECT_PROPERTIES or METHOD_FAMILY.match(field.cpp_name):
                    raise SemanticError("OBJC_NAME_COLLISION", f"Objective-C property conflicts with an NSObject member or ARC convention: {field.cpp_name}", span)

        for interface in plan.interfaces:
            self.validate_type(interface.cpp_name, span)

            for operation in (*interface.operations, *interface.statics):
                self.check_selector(operation, span)

                if not interface.callback:
                    self.validate_member(operation.cpp_name, f"operation {interface.cpp_name}.{operation.cpp_name}", span)

                    for argument in operation.arguments[1:]:
                        self.validate_macro(argument.cpp_name, f"parameter {argument.cpp_name} of {interface.cpp_name}.{operation.cpp_name}", span)

                if METHOD_FAMILY.match(operation.cpp_name):
                    raise SemanticError("OBJC_NAME_COLLISION", f"Objective-C operation conflicts with an ARC method family: {operation.cpp_name}", span)

            # Overloads and renamed operations must still end with distinct selectors, separately for instance and class methods. An async operation of a class also has a start method.
            for operations in (interface.operations, interface.statics):
                selectors: set[str] = set()

                for operation in operations:
                    for selector in self.selectors(interface, operation):
                        if selector in selectors:
                            raise SemanticError("OBJC_NAME_COLLISION", f"Objective-C selector is already used in {interface.cpp_name}: {selector}. Give each overload a distinct @objc.name", span)

                        selectors.add(selector)

            # Objective-C calls static operations through the class of a call-only interface.
            if interface.implementable_in("objc") and interface.statics:
                raise SemanticError("NATIVE_UNSUPPORTED", f"Objective-C calls static operations only on an interface it cannot implement. Remove +objc from {interface.cpp_name} or move the static operations", span)

    def validate_type(self, name: str, span: SourceSpan) -> None:
        if name in self.import_types or f"{self.prefix}{name}" in SUPPORT_CLASSES:
            raise SemanticError("OBJC_NAME_COLLISION", f"Objective-C type conflicts with a Swift importer name or Foundation declaration: {name}", span)

    def validate_macro(self, name: str, owner: str, span: SourceSpan) -> None:
        if name in OBJC_MACROS:
            raise SemanticError("OBJC_NAME_COLLISION", f"{name} is a macro in Objective-C, so it cannot name the {owner}. Rename it with @objc.name", span)

    # Swift reads a method named subscript as a subscript, which needs another declaration.
    def validate_member(self, name: str, owner: str, span: SourceSpan) -> None:
        self.validate_macro(name, owner, span)

        if name == "subscript" and self.swift_names.enabled:
            raise SemanticError("OBJC_NAME_COLLISION", f"Swift imports no Objective-C method named subscript, so it cannot name the {owner}. Rename it with @objc.name", span)

    def type(self, native_type: NativeType) -> str:
        if native_type.external in self.adapters:
            return f"{self.name(native_type)} *"

        owner = self.external.get(native_type.identity)

        if owner is not None:
            return owner.type(native_type)

        payload = native_type.optional_payload

        if payload is not None:
            return self.type(payload) if self.is_object(payload) else "NSNumber *"

        if native_type.boolean:
            return "BOOL"

        # A stream is read once with completion blocks, and its items are objects as in a set or dictionary.
        if native_type.stream_element is not None:
            return f"PolyGlueObjcStream<{self.boxed_type(native_type.stream_element)}> *"

        if native_type.list_element is not None:
            return f"NSArray<{self.type(native_type.list_element)}> *"

        if native_type.record_element is not None:
            return f"NSArray<{self.element_type(native_type.record_element)}> *"

        if native_type.map_value is not None:
            return f"NSDictionary<{self.boxed_type(native_type.set_key)}, {self.boxed_type(native_type.map_value)}> *"

        if native_type.set_key is not None:
            return f"NSSet<{self.boxed_type(native_type.set_key)}> *"

        if native_type.result_arguments:
            return f"{self.containers.get(native_type.c_name, self).prefix}{self.result_name(native_type)} *"

        if native_type.array_element is not None:
            return "NSArray<NSNumber *> *" if self.is_scalar_list(native_type) else f"{self.prefix}{self.array_name(native_type)} *"

        if native_type.value_kind:
            return "NSString *" if native_type.value_kind == "POLYGLUE_VALUE_UTF8" else "NSData *"

        # A view borrows the caller's bytes for the call, writing in place when it is mutable, and a DataRef owns shared native bytes (section 12.3).
        if native_type.buffer:
            return {"view": "NSData *", "mutable": "NSMutableData *", "reference": "PolyGlueObjcData *"}[native_type.buffer]

        if native_type.temporal:
            return TIME_CLASSES[native_type.temporal] + " *"

        if native_type.uuid:
            return "NSUUID *"

        if native_type.cancellation:
            return "PolyGlueObjcCancellationToken *"

        # A weak reference names an implementation without keeping it alive, and lock opens it as its interface while it lives.
        if native_type.weak_target is not None:
            return f"PolyGlueObjcWeakRef<{self.type(native_type.weak_target)}> *"

        if native_type.record:
            return f"{self.prefix}{native_type.cpp_name} *"

        if native_type.nominal:
            return f"{self.prefix}{native_type.cpp_name}"

        # A callback is a block type named after the callback.
        if native_type.callback:
            return f"{self.prefix}{native_type.cpp_name}"

        # A call-only interface is a class Objective-C calls, and an implementable one is a protocol its own objects adopt.
        if native_type.interface:
            return f"{self.prefix}{native_type.cpp_name} *" if native_type.cpp_name in self.call_only else f"id<{self.prefix}{native_type.cpp_name}>"

        return native_type.c_name

    # The prefix of the module that declares a type, which an imported enum default keeps.
    def prefix_of(self, native_type: NativeType) -> str:
        owner = self.external.get(native_type.identity)
        return self.prefix if owner is None else owner.prefix_of(native_type)

    # The bare Objective-C name of a record, interface, enum or array class, in the module that declares it, or the app's class of an adapted external type.
    def name(self, native_type: NativeType) -> str:
        if native_type.external in self.adapters:
            return self.adapters[native_type.external].type

        owner = self.external.get(native_type.identity)

        if owner is not None:
            return owner.name(native_type)

        return f"{self.prefix}{self.array_name(native_type) if self.is_array(native_type) else native_type.cpp_name}"

    # An NSArray holds objects only, so an absent optional element is NSNull and the element type is id.
    def element_type(self, native_type: NativeType) -> str:
        return "id" if native_type.optional_payload is not None else self.type(native_type)

    # A set or dictionary holds objects only, so a scalar, enum or flags value is boxed in an NSNumber.
    def boxed_type(self, native_type: NativeType) -> str:
        if native_type.optional_payload is not None:
            return "id"

        objc_type = self.type(native_type)
        return objc_type if objc_type.endswith("*") or native_type.interface else "NSNumber *"

    def is_object(self, native_type: NativeType) -> bool:
        if native_type.external in self.adapters:
            return True

        boxed = native_type.optional_payload is not None or native_type.record_element is not None or native_type.set_key is not None or bool(native_type.result_arguments)
        return boxed or bool(native_type.stream) or native_type.record or bool(native_type.value_kind) or bool(native_type.interface) or bool(native_type.temporal) or native_type.uuid or native_type.cancellation or bool(native_type.buffer) or native_type.weak_target is not None

    # A result class is named after its success and failure types, such as ItemLoadErrorResult.
    @classmethod
    def result_name(cls, native_type: NativeType) -> str:
        success, failure = native_type.result_arguments
        return f"{cls.type_word(success)}{cls.type_word(failure)}Result"

    @classmethod
    def type_word(cls, native_type: NativeType) -> str:
        # A result of an external type holds the app's class, so its name never repeats the one of a result of the representation.
        if native_type.external:
            return native_type.external[-1]

        if native_type.optional_payload is not None:
            return f"{cls.type_word(native_type.optional_payload)}Optional"

        if native_type.map_value is not None:
            return f"{cls.type_word(native_type.set_key)}{cls.type_word(native_type.map_value)}Map"

        if native_type.set_key is not None:
            return f"{cls.type_word(native_type.set_key)}Set"

        element = native_type.record_element or native_type.array_element or native_type.list_element

        if element is not None:
            return f"{cls.type_word(element)}{'Array' if native_type.identity[0] == 'array' else 'List'}"

        if native_type.value_kind:
            return "String" if native_type.value_kind == "POLYGLUE_VALUE_UTF8" else "Bytes"

        if native_type.weak_target is not None:
            return f"{cls.type_word(native_type.weak_target)}Weak"

        if native_type.record or native_type.nominal or native_type.interface:
            return native_type.cpp_name

        if native_type.boolean:
            return "Bool"

        return native_type.identity[0].capitalize().replace("Uint", "UInt")

    def constant_name(self, constant: NativeField) -> str:
        name = constant.logical_name

        if "_" in name or name.isupper():
            return self.prefix + "".join(word.capitalize() for word in name.lower().split("_") if word)

        return f"{self.prefix}{name[:1].upper()}{name[1:]}"

    @staticmethod
    def constant_swift_name(constant: NativeField) -> str:
        name = constant.logical_name

        if "_" in name or name.isupper():
            words = [word for word in name.lower().split("_") if word]
            return words[0] + "".join(word.capitalize() for word in words[1:])

        return f"{name[:1].lower()}{name[1:]}"

    def nested_types(self, native_type: NativeType) -> list[NativeType]:
        found = [native_type]

        for inner in (native_type.optional_payload, native_type.record_element, native_type.set_key, native_type.map_value, native_type.stream_element, native_type.weak_target, *native_type.result_arguments):
            if inner is not None:
                found.extend(self.nested_types(inner))

        return found

    # Records and interfaces reached through optionals, lists and results are declared ahead, and enums and arrays are imported.
    def forward_declarations(self, types: list[NativeType]) -> tuple[list[str], list[str], list[str]]:
        nested = [inner for native_type in types for inner in self.nested_types(native_type) if inner.identity not in self.external]
        imports = {self.stem(inner.c_name) for inner in nested if inner.nominal or self.is_array(inner)} | {self.stem(inner.c_name) for inner in nested if inner.result_arguments} | {self.stem(inner.interface) for inner in nested if inner.callback}
        classes = {f"{self.prefix}{inner.cpp_name}" for inner in nested if inner.record or (inner.interface and not inner.callback and inner.cpp_name in self.call_only)}
        classes.update(self.adapters[inner.external].type for inner in nested if inner.external in self.adapters)
        protocols = {f"{self.prefix}{inner.cpp_name}" for inner in nested if inner.interface and not inner.callback and inner.cpp_name not in self.call_only}
        return sorted(imports), sorted(classes), sorted(protocols)

    # A header that reaches a type at any depth, such as inside an optional, a list, a map or a result, imports the support class that holds it.
    def uses_data(self, types: list[NativeType]) -> bool:
        return any(inner.buffer for native_type in types for inner in self.nested_types(native_type))

    def uses_cancellation(self, types: list[NativeType]) -> bool:
        return any(inner.cancellation for native_type in types for inner in self.nested_types(native_type))

    def uses_weak(self, types: list[NativeType]) -> bool:
        return any(inner.weak_target is not None for native_type in types for inner in self.nested_types(native_type))

    # The stream types an Objective-C implementation returns, which each get a writer that offers one item to the native stream.
    @staticmethod
    def produced_streams(plan: NativePlan) -> set[str]:
        return {operation.result.stream for interface in plan.interfaces if interface.implementable_in("objc") for operation in interface.operations if operation.result.stream}

    @staticmethod
    def uses_streams(types: list[NativeType]) -> bool:
        return any(native_type.stream for native_type in types)

    def uses_time(self, types: list[NativeType]) -> bool:
        return any(inner.temporal for native_type in types for inner in self.nested_types(native_type))

    # A variant case is a class factory and an accessor, both named after the case in lower camel case.
    @staticmethod
    def case_name(case: NativeField) -> str:
        return case.cpp_name[:1].lower() + case.cpp_name[1:]

    def variant_tag(self, variant: NativeType) -> str:
        return f"{self.prefix}{variant.cpp_name}Tag"

    # A string or bytes constant is built from its exact bytes, so embedded NUL and every scalar value survive. An absent optional is nil.
    def constant_object(self, native_type: NativeType, value: ScalarValue, members: dict[tuple[str, int], str]) -> str:
        native_type = native_type.optional_payload or native_type

        if value.payload is None:
            return "nil"

        if native_type.value_kind == "POLYGLUE_VALUE_BYTES":
            assert isinstance(value.payload, bytes)
            return f"[NSData dataWithBytes:{c_string(value.payload)} length:{len(value.payload)}]"

        if isinstance(value.payload, bytes):
            return f"[[NSString alloc] initWithBytes:{c_string(value.payload)} length:{len(value.payload)} encoding:NSUTF8StringEncoding]"

        return f"@({self.constant_value(native_type, value, members)})"

    def constant_value(self, native_type: NativeType, value: ScalarValue, members: dict[tuple[str, int], str]) -> str:
        payload = value.payload
        assert isinstance(payload, int)

        if native_type.nominal == "enum":
            return f"{self.prefix_of(native_type)}{native_type.cpp_name}{members[native_type.c_name, payload]}"

        if native_type.nominal == "flags":
            return f"(({self.prefix_of(native_type)}{native_type.cpp_name})UINT32_C({payload}))"

        if native_type.boolean:
            return "YES" if payload else "NO"

        if native_type.float_width:
            return c_float(native_type.float_width, payload)

        return integer(native_type.c_name, payload)

    @staticmethod
    def array_name(native_type: NativeType) -> str:
        element = native_type.identity[1].capitalize().replace("Uint", "UInt")
        return f"{element}Array"

    # A BOOL that Objective-C code holds. The app's own class of an adapted external type is an object, whatever its representation is.
    def is_boolean(self, native_type: NativeType) -> bool:
        return native_type.boolean and native_type.external not in self.adapters

    # The width of a float that compares by its bits, or 0 for any other value, which includes the app's own class.
    def float_width(self, native_type: NativeType) -> int:
        return 0 if native_type.external in self.adapters else native_type.float_width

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

    # A property copies an object that may be mutable, such as an NSMutableString. The app's own type decides itself whether it can be copied, so its object is kept as it is.
    def copies_field(self, native_type: NativeType) -> bool:
        payload = native_type.optional_payload or native_type

        if payload.external in self.adapters:
            return False

        return payload.identity[0] in {"list", "set", "map"} or payload.value_kind in {"POLYGLUE_VALUE_BYTES", "POLYGLUE_VALUE_UTF8"} or payload.callback

    # Declares a property. An object type is a pointer that ends with its star, and a block or a scalar is separated from the name.
    def property(self, native_type: NativeType, name: str) -> str:
        payload = native_type.optional_payload or native_type
        separator = "" if self.is_object(native_type) and not payload.callback else " "
        return f"{self.type(native_type)}{separator}{name}"

    @staticmethod
    def is_scalar_list(native_type: NativeType) -> bool:
        return native_type.array_element is not None and native_type.identity[0] == "list"

    @staticmethod
    def is_array(native_type: NativeType) -> bool:
        return native_type.array_element is not None and native_type.identity[0] == "array"

    def arrays(self, plan: NativePlan) -> tuple[NativeType, ...]:
        return tuple(array for array in plan.arrays if self.is_array(array))

    def scalar_lists(self, plan: NativePlan) -> tuple[NativeType, ...]:
        return tuple(array for array in plan.arrays if self.is_scalar_list(array))

    def returns_object(self, native_type: NativeType) -> bool:
        return self.is_object(native_type) and native_type.optional_payload is None

    def parameter_type(self, native_type: NativeType) -> str:
        return self.type(native_type) + (" _Nullable" if native_type.optional_payload is not None else "")

    # The selector keywords mirror the generated method declaration: the operation name, the argument labels, then the result and error parameters, or the completion block of an async operation. @objc.selector replaces them with the same number of keywords.
    def selector_parts(self, operation: NativeOperation) -> list[str]:
        if operation.selector:
            return operation.selector.split(":")[:-1]

        return self.default_selector_parts(operation)

    def default_selector_parts(self, operation: NativeOperation) -> list[str]:
        parts = [operation.cpp_name if index == 0 else argument.cpp_name for index, argument in enumerate(operation.arguments)]

        if operation.async_prefix:
            parts.append("completion" if operation.arguments else f"{operation.cpp_name}WithCompletion")
            return parts

        if self.returns_value(operation):
            parts.append("result" if operation.arguments else f"{operation.cpp_name}WithResult")

        parts.append("error" if operation.arguments or self.returns_value(operation) else f"{operation.cpp_name}WithError")
        return parts

    def returns_value(self, operation: NativeOperation) -> bool:
        return not self.returns_object(operation.result) and operation.result.c_name != "void"

    def selector(self, operation: NativeOperation) -> str:
        return "".join(f"{part}:" for part in self.selector_parts(operation))

    # Every selector an operation declares. A class that Objective-C only calls also starts each async operation as a call it can cancel.
    def selectors(self, interface: NativeInterface, operation: NativeOperation) -> list[str]:
        start = f"start{operation.cpp_name[0].upper()}{operation.cpp_name[1:]}"

        if not operation.async_prefix or interface.cpp_name not in self.call_only:
            return [self.selector(operation)]

        labels = [start, *(argument.cpp_name for argument in operation.arguments[1:]), "completion"] if operation.arguments else [f"{start}WithCompletion"]
        return [self.selector(operation), "".join(f"{label}:" for label in labels)]

    # A selector names every parameter of the Objective-C method, including the result, error and completion parameters, so its keyword count must match them.
    def check_selector(self, operation: NativeOperation, span: SourceSpan) -> None:
        if not operation.selector:
            return

        expected = len(self.default_selector_parts(operation))
        parts = operation.selector.split(":")

        if not operation.selector.endswith(":") or len(parts) - 1 != expected or any(SELECTOR_PART.fullmatch(part) is None for part in parts[:-1]):
            raise SemanticError("OBJC_SELECTOR", f"@objc.selector for {operation.logical_name} must have {expected} keywords, each ending with a colon: {operation.selector}", span)

    # An async completion block receives the result or an error. An optional result may be nil on success, which Swift imports as an optional result.
    def completion_value(self, operation: NativeOperation) -> str:
        result = operation.result

        if result.optional_payload is not None:
            return f"{self.type(result)} _Nullable_result"

        return f"{self.type(result)} _Nullable" if self.returns_object(result) else self.type(result)

    def completion_block(self, operation: NativeOperation, name: str = "") -> str:
        parameters = ["NSError * _Nullable error"] if operation.result.c_name == "void" else [f"{self.completion_value(operation)} result", "NSError * _Nullable error"]
        return f"void (^{name})({', '.join(parameters)})"

    # The C++ alias of an async completion block type, such as CompletionPolyglueDemoAsyncStoreLoad.
    @staticmethod
    def completion_type(operation: NativeOperation) -> str:
        return "".join(word.capitalize() for word in f"completion_{operation.function}".split("_"))

    # An operation with a required object argument rejects nil before it reaches native code.
    def requires_objects(self, operation: NativeOperation) -> bool:
        return any(self.is_object(argument.type) and argument.type.optional_payload is None for argument in operation.arguments)

    # A declaration names each parameter after the IDL, and a name Objective-C or the declaration already uses takes a Value suffix until it is unique. A definition keeps its private names, which its body uses.
    @staticmethod
    def parameter_names(parameters: Sequence[NativeField], added: tuple[str, ...] = ()) -> tuple[str, ...]:
        names: list[str] = []

        for parameter in parameters:
            name = parameter.cpp_name

            while name in OBJC_PARAMETER_NAMES or name in OBJC_MACROS or name in added or name in names:
                name += "Value"

            names.append(name)

        return tuple(names)

    # A callback block mirrors a generated method: an object result is nil on failure, and any other result is written through a pointer while the block returns NO on failure.
    def callback_block(self, callback: NativeInterface, name: str = "", named: bool = False) -> str:
        invoke = callback.operations[0]
        local_names = self.parameter_names(invoke.arguments) if named else tuple(f"arg{index}" for index in range(1, len(invoke.arguments) + 1))
        parameters = [f"{self.parameter_type(argument.type)} {local}" for argument, local in zip(invoke.arguments, local_names, strict=True)]
        error = "NSError * _Nullable * _Nullable error"

        if self.returns_object(invoke.result):
            return f"{self.type(invoke.result)} _Nullable (^{name})({', '.join([*parameters, error])})"

        if invoke.result.c_name != "void":
            parameters.append(f"{self.parameter_type(invoke.result)} *{' _Nonnull' if invoke.result.optional_payload else ''} result")

        return f"BOOL (^{name})({', '.join([*parameters, error])})"

    @staticmethod
    def interface_types(interface: NativeInterface) -> list[NativeType]:
        return [native_type for operation in (*interface.operations, *interface.statics) for native_type in (*(argument.type for argument in operation.arguments), operation.result)]

    # A base of another module comes with the umbrella header of its module.
    def interface_imports(self, interface: NativeInterface) -> list[str]:
        parent = [self.stem(interface.ancestors[0].c_name)] if interface.ancestors and self.interface_owner(interface.ancestors[0]) is None else []
        return sorted({*parent, *self.forward_declarations(self.interface_types(interface))[0]})

    # A call-only interface whose base is call-only too subclasses the base class and inherits its methods. Every other derived type declares the inherited operations itself.
    def subclasses_base(self, interface: NativeInterface) -> bool:
        return bool(interface.ancestors) and interface.cpp_name in self.call_only and interface.ancestors[0].cpp_name in self.call_only

    def inherited_operations(self, interface: NativeInterface) -> list[NativeOperation]:
        return [] if self.subclasses_base(interface) else [operation for ancestor in reversed(interface.ancestors) for operation in ancestor.operations]

    # The profile of the module that declares an interface of another module, or None for an interface of this module.
    def interface_owner(self, interface: NativeInterface) -> "ObjcProfile | None":
        return self.external.get(tuple(interface.identity.split(".")))

    # The Objective-C name of an interface, in the module that declares it.
    def interface_name(self, interface: NativeInterface) -> str:
        owner = self.interface_owner(interface)
        return f"{self.prefix}{interface.cpp_name}" if owner is None else owner.interface_name(interface)

    # The cancellable start of an async operation uses the cancellation support classes.
    def declares_async(self, interface: NativeInterface) -> bool:
        return any(operation.async_prefix for operation in (*interface.operations, *interface.statics, *self.inherited_operations(interface)))

    def object_type(self, interface: NativeInterface) -> str:
        name = self.interface_name(interface)
        return f"{name} *" if interface.cpp_name in self.call_only else f"id<{name}>"

    def interface_classes(self, interface: NativeInterface) -> list[str]:
        return self.forward_declarations(self.interface_types(interface))[1]

    def interface_protocols(self, interface: NativeInterface) -> list[str]:
        return self.forward_declarations(self.interface_types(interface))[2]

    # A private header named after the module lets an importing module reach this module's conversions without clashing with its own private headers.
    # A call whose arguments or result reach an adapted external type can fail to convert, so its body catches the failure.
    def converts_externally(self, operation: NativeOperation) -> bool:
        types = (*(argument.type for argument in operation.arguments), operation.result)
        return any(self.plan.adapts(native_type, "objc") for native_type in types)

    # A call lends the object of an interface reference directly, while a resource with an adapter is converted first, like a value.
    def lends(self, native_type: NativeType) -> bool:
        return bool(native_type.interface) and native_type.external not in self.adapters

    # The arguments whose conversion owns native storage or lent objects until the call returns.
    def captured_arguments(self, operation: NativeOperation) -> list[NativeType]:
        types = [argument.type for argument in operation.arguments]
        return [native_type for native_type in types if native_type.owned_name and not (self.lends(native_type) or native_type.data_ref or native_type.weak_target)]

    # An adapter returns nil to reject a value, so a number, a boolean, an enum or a flags representation crosses it as an NSNumber.
    def adapter_type(self, representation: NativeType) -> str:
        return self.type(representation) if self.is_object(representation) else "NSNumber *"

    # The headers of the host classes and adapters of the external types, which the conversions import.
    def adapter_headers(self) -> list[str]:
        return sorted({header for mapping in self.adapters.values() for header in (*mapping.references, *(mapping.adapter.references if mapping.adapter is not None else ()))})

    def private_header(self) -> str:
        stem = re.sub(r"(?<=[a-z0-9])(?=[A-Z])", "-", self.module).lower()
        return self.file(f"{stem}-private.h")

    # NS_SWIFT_NAME expands its argument, so a member named like a macro gives its name as a string.
    def member_swift_name(self, name: str) -> str:
        if name in OBJC_MACROS:
            return f' __attribute__((swift_name("{name}")))' if self.swift_names.enabled else ""

        return f" NS_SWIFT_NAME({name})"

    # The Swift name of a type drops only the affixes Objective-C naming added: the class prefix, and the naming prefix and suffix when the name came from the naming policy rather than an explicit name.
    def swift_type(self, name: str, logical: str, category: str) -> str:
        rule = self.naming.rule(category) if self.naming is not None else None
        policy = rule is not None and self.naming.apply(category, logical) == name
        core = name

        if policy and self.swift_names.remove_suffix and rule.suffix:
            core = core.removesuffix(rule.suffix)

        if policy and self.swift_names.remove_prefix and rule.prefix:
            core = core.removeprefix(rule.prefix)

        return core if self.swift_names.remove_prefix else self.prefix + core

    # With swift_names.enabled false the headers carry no Swift importer names, so Swift imports every declaration under its Objective-C spelling.
    def importer_metadata(self, files: dict[str, bytes]) -> dict[str, bytes]:
        if self.swift_names.enabled:
            return files

        return {name: SWIFT_NAMES.sub("", contents.decode("utf-8")).encode("utf-8") if name.endswith(".h") else contents for name, contents in files.items()}

    # The configured name of a file from its built-in one.
    def file(self, name: str) -> str:
        stem, _, extension = name.partition(".")
        return f"{self.files.stem(stem)}.{extension}"

    # The file name of a declaration without its extension, and with a suffix the name of a header that belongs to it.
    def stem(self, c_name: str, suffix: str = "") -> str:
        return self.files.stem(c_name.replace("_", "-") + suffix)

    # The C++ class that runs the adapter of an external type, named after this module and the type, because a module sees the private headers of every module it imports.
    def external_converter(self, identity: tuple[str, ...]) -> str:
        return "ObjcExternal" + "".join(part[:1].upper() + part[1:] for part in (*self.plan.module, *identity))

    def render(self, environment: Environment, plan: NativePlan) -> dict[str, bytes]:
        environment.filters["objc_default"] = objc_default
        environment.globals.update(objc_adapters=self.adapters, objc_external_converter=self.external_converter)
        plan = InstanceNaming.plan(plan)
        files: dict[str, bytes] = {}

        for template, name in (("umbrella.h", self.umbrella), ("module.modulemap", "module.modulemap"), ("records-private.h", self.file("records-private.h")), ("module-private.h", self.private_header())):
            contents = environment.get_template(f"objc/{template}.jinja").render(plan=plan, profile=self)
            add_output_file(files, f"objc/{name}", contents, self.span)

        for definition in plan.enums:
            contents = environment.get_template("objc/enum.h.jinja").render(definition=definition, profile=self)
            add_output_file(files, f"objc/{self.stem(definition.type.c_name)}.h", contents, self.span)

        for array in self.arrays(plan):
            for extension in ("h", "mm"):
                contents = environment.get_template(f"objc/array.{extension}.jinja").render(array=array, profile=self)
                add_output_file(files, f"objc/{self.stem(array.c_name)}.{extension}", contents, self.span)

        for record in plan.records:
            if record.type.variant:
                for template, name in (("variant-tag.h", f"{self.stem(record.type.c_name, '-tag')}.h"), ("variant.h", f"{self.stem(record.type.c_name)}.h"), ("variant.mm", f"{self.stem(record.type.c_name)}.mm")):
                    contents = environment.get_template(f"objc/{template}.jinja").render(variant=record, profile=self)
                    add_output_file(files, f"objc/{name}", contents, self.span)

                continue

            groups = ("", "-options") if record.omittable_fields else ("",)

            for suffix in groups:
                for extension in ("h", "mm"):
                    contents = environment.get_template(f"objc/record{suffix}.{extension}.jinja").render(record=record, profile=self)
                    add_output_file(files, f"objc/{self.stem(record.type.c_name, suffix)}.{extension}", contents, self.span)

        for result in plan.results:
            for extension in ("h", "mm"):
                contents = environment.get_template(f"objc/result.{extension}.jinja").render(result=result, profile=self)
                add_output_file(files, f"objc/{self.stem(result.c_name)}.{extension}", contents, self.span)

        if plan.constants:
            for extension in ("h", "mm"):
                contents = environment.get_template(f"objc/constants.{extension}.jinja").render(plan=plan, profile=self)
                add_output_file(files, f"objc/{self.file(f'constants.{extension}')}", contents, self.span)

        if plan.interfaces:
            contents = environment.get_template("objc/interfaces-private.h.jinja").render(plan=plan, profile=self)
            add_output_file(files, f"objc/{self.file('interfaces-private.h')}", contents, self.span)

        for interface in plan.interfaces:
            for extension in ("h", "mm"):
                template = "callback" if interface.callback else "interface"
                contents = environment.get_template(f"objc/{template}.{extension}.jinja").render(interface=interface, profile=self)
                add_output_file(files, f"objc/{self.stem(interface.c_name)}.{extension}", contents, self.span)

        return self.importer_metadata(files)
