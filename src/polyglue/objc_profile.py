import re

from jinja2 import Environment

from polyglue.native_defaults import objc_default
from polyglue.native_interface import NativeInterface
from polyglue.native_plan import NativePlan
from polyglue.native_type import NativeType
from polyglue.semantic_error import SemanticError
from polyglue.source_span import SourceSpan

METHOD_FAMILY = re.compile(r"(?:alloc|copy|init|mutableCopy|new)(?:[A-Z]|$)")
OBJECT_PROPERTIES = {"class", "debugDescription", "description", "hash", "isProxy", "superclass"}
IMPORT_TYPES = {"Any", "AnyObject", "Error", "Foundation", "NSObject", "ObjcProvider", "Self", "Swift"}
SYSTEM_MODULES = {"Combine", "Darwin", "Dispatch", "Foundation", "ObjectiveC", "Swift"}


class ObjcProfile:
    def __init__(self, plan: NativePlan, span: SourceSpan, *, module: str | None, prefix: str | None) -> None:
        default_scope = "".join(word.capitalize() for word in plan.namespace.replace("::", "_").split("_"))
        self.module = module if module is not None else default_scope
        self.prefix = prefix if prefix is not None else f"PolyGlue{default_scope}"
        self.call_only = frozenset(interface.cpp_name for interface in plan.interfaces if not interface.implementable_in("objc"))

        if self.module in SYSTEM_MODULES:
            raise SemanticError("OBJC_NAME_COLLISION", f"Objective-C module conflicts with an Apple SDK module: {self.module}", span)

        symbols = {f"{self.prefix}{record.type.cpp_name}" for record in plan.records}

        for interface in plan.interfaces:
            for suffix in ("", "Bind", "Connect", "Service"):
                symbol = f"{self.prefix}{interface.cpp_name}{suffix}"

                if symbol in symbols:
                    raise SemanticError("OBJC_NAME_COLLISION", f"Objective-C interface symbol is already used: {symbol}", span)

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

            for field in record.fields:
                if field.cpp_name in OBJECT_PROPERTIES or METHOD_FAMILY.match(field.cpp_name):
                    raise SemanticError("OBJC_NAME_COLLISION", f"Objective-C property conflicts with an NSObject member or ARC convention: {field.cpp_name}", span)

        for interface in plan.interfaces:
            self.validate_type(interface.cpp_name, span)

            for operation in (*interface.operations, *interface.statics):
                if METHOD_FAMILY.match(operation.cpp_name):
                    raise SemanticError("OBJC_NAME_COLLISION", f"Objective-C operation conflicts with an ARC method family: {operation.cpp_name}", span)

            values = any(item.interface for operation in interface.operations for item in (operation.result, *(argument.type for argument in operation.arguments)))

            # Objective-C calls static operations through the class of a call-only interface, and its own implementations exchange only plain values.
            if interface.implementable_in("objc") and interface.statics:
                raise SemanticError("NATIVE_UNSUPPORTED", f"Objective-C calls static operations only on an interface it cannot implement. Remove +objc from {interface.cpp_name} or move the static operations", span)

            if interface.implementable_in("objc") and values and not interface.statics_of:
                raise SemanticError("NATIVE_UNSUPPORTED", f"An Objective-C implementation of {interface.cpp_name} cannot take or return interface references yet. Mark the interface +cpp to call it from Objective-C", span)

    def validate_type(self, name: str, span: SourceSpan) -> None:
        if name in IMPORT_TYPES or f"{self.prefix}{name}" in {"NSData", "NSNumber", "NSObject", "NSString", "PolyGlueObjcProvider"}:
            raise SemanticError("OBJC_NAME_COLLISION", f"Objective-C type conflicts with a Swift importer name or Foundation declaration: {name}", span)

    def type(self, native_type: NativeType) -> str:
        payload = native_type.optional_payload

        if payload is not None:
            return self.type(payload) if self.is_object(payload) else "NSNumber *"

        if native_type.boolean:
            return "BOOL"

        if native_type.list_element is not None:
            return f"NSArray<{self.type(native_type.list_element)}> *"

        if native_type.array_element is not None:
            return "NSArray<NSNumber *> *" if self.is_scalar_list(native_type) else f"{self.prefix}{self.array_name(native_type)} *"

        if native_type.value_kind:
            return "NSString *" if native_type.value_kind == "POLYGLUE_VALUE_UTF8" else "NSData *"

        if native_type.record:
            return f"{self.prefix}{native_type.cpp_name} *"

        if native_type.nominal:
            return f"{self.prefix}{native_type.cpp_name}"

        # A call-only interface is a class Objective-C calls, and an implementable one is a protocol its own objects adopt.
        if native_type.interface:
            return f"{self.prefix}{native_type.cpp_name} *" if native_type.cpp_name in self.call_only else f"id<{self.prefix}{native_type.cpp_name}>"

        return native_type.c_name

    @staticmethod
    def is_object(native_type: NativeType) -> bool:
        return native_type.record or bool(native_type.value_kind) or bool(native_type.interface) or native_type.optional_payload is not None

    @staticmethod
    def array_name(native_type: NativeType) -> str:
        element = native_type.identity[1].capitalize().replace("Uint", "UInt")
        return f"{element}Array"

    @staticmethod
    def copies_field(native_type: NativeType) -> bool:
        payload = native_type.optional_payload or native_type
        return payload.identity[0] == "list" or payload.value_kind in {"POLYGLUE_VALUE_BYTES", "POLYGLUE_VALUE_UTF8"}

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

    @staticmethod
    def interface_types(interface: NativeInterface) -> list[NativeType]:
        return [native_type for operation in (*interface.operations, *interface.statics) for native_type in (*(argument.type for argument in operation.arguments), operation.result)]

    @staticmethod
    def interface_imports(interface: NativeInterface) -> list[str]:
        types = ObjcProfile.interface_types(interface)
        arrays = {ObjcProfile.stem((native_type.optional_payload or native_type).c_name) for native_type in types if ObjcProfile.is_array(native_type.optional_payload or native_type)}
        nominals = {ObjcProfile.stem(native_type.c_name) for native_type in types if native_type.nominal}
        return sorted(arrays | nominals)

    def interface_classes(self, interface: NativeInterface) -> list[str]:
        types = self.interface_types(interface)
        records = {f"{self.prefix}{(native_type.optional_payload or native_type).cpp_name}" for native_type in types if (native_type.optional_payload or native_type).record}
        calls = {f"{self.prefix}{native_type.cpp_name}" for native_type in types if native_type.interface and native_type.cpp_name in self.call_only}
        return sorted(records | calls)

    def interface_protocols(self, interface: NativeInterface) -> list[str]:
        return sorted({f"{self.prefix}{native_type.cpp_name}" for native_type in self.interface_types(interface) if native_type.interface and native_type.cpp_name not in self.call_only})

    @staticmethod
    def stem(c_name: str) -> str:
        return c_name.replace("_", "-")

    def render(self, environment: Environment, plan: NativePlan) -> dict[str, bytes]:
        environment.filters["objc_default"] = objc_default
        files = {}

        for template, name in (("umbrella.h", "polyglue-objc.h"), ("module.modulemap", "module.modulemap"), ("records-private.h", "records-private.h")):
            contents = environment.get_template(f"objc/{template}.jinja").render(plan=plan, profile=self)
            files[f"objc/{name}"] = contents.encode("utf-8")

        for definition in plan.enums:
            contents = environment.get_template("objc/enum.h.jinja").render(definition=definition, profile=self)
            files[f"objc/{self.stem(definition.type.c_name)}.h"] = contents.encode("utf-8")

        for array in self.arrays(plan):
            for extension in ("h", "mm"):
                contents = environment.get_template(f"objc/array.{extension}.jinja").render(array=array, profile=self)
                files[f"objc/{self.stem(array.c_name)}.{extension}"] = contents.encode("utf-8")

        for record in plan.records:
            groups = ("", "-options") if record.omittable_fields else ("",)

            for suffix in groups:
                for extension in ("h", "mm"):
                    contents = environment.get_template(f"objc/record{suffix}.{extension}.jinja").render(record=record, profile=self)
                    files[f"objc/{self.stem(record.type.c_name)}{suffix}.{extension}"] = contents.encode("utf-8")

        if plan.interfaces:
            contents = environment.get_template("objc/interfaces-private.h.jinja").render(plan=plan, profile=self)
            files["objc/interfaces-private.h"] = contents.encode("utf-8")

        for interface in plan.interfaces:
            for extension in ("h", "mm"):
                contents = environment.get_template(f"objc/interface.{extension}.jinja").render(interface=interface, profile=self)
                files[f"objc/{self.stem(interface.c_name)}.{extension}"] = contents.encode("utf-8")

        return files
