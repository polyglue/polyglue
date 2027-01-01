from collections.abc import Iterable, Mapping
from dataclasses import dataclass

from polyglue.external_target import ExternalTarget
from polyglue.name_words import NAME_WORDS
from polyglue.native_interface import NativeInterface
from polyglue.native_plan import NativePlan
from polyglue.native_type import NativeType

TEMPORAL_TYPES = {"date": "NSDateComponents *", "time": "NSDateComponents *", "timestamp": "NSDate *", "duration": "NSTimeInterval"}
BUFFER_TYPES = {"view": "NSData *", "mutable": "NSMutableData *", "reference": "PolyGlueData *"}


# What a header needs before its declaration: the headers it imports, and the classes and protocols it only names.
@dataclass(frozen=True, slots=True)
class HeaderScope:
    imports: tuple[str, ...]
    classes: tuple[str, ...]
    protocols: tuple[str, ...]


# The Objective-C types of one module.
class ObjcTypes:
    def __init__(self, plan: NativePlan, prefix: str, imports: "Mapping[tuple[str, ...], ObjcTypes]") -> None:
        self.plan = plan
        self.prefix = prefix
        self.adapters: Mapping[tuple[str, ...], ExternalTarget] = plan.adapters
        # The modules that declare the types this one uses.
        self.imports = imports
        reached = (*plan.interfaces, *(ancestor for interface in plan.interfaces for ancestor in interface.ancestors))
        # A class stands for an interface that Objective-C only calls, and a protocol for one that its own objects implement.
        self.classes = frozenset(interface.c_name for interface in reached if not interface.callback and not interface.implementable_in("objc"))

    # The module that declares a type, which is this one for a built-in type.
    def owner(self, module: tuple[str, ...]) -> "ObjcTypes":
        return self.imports.get(module, self)

    # The name of a record, a variant, an enum, a callback or an interface in the module that declares it, or the class of the app for an external type.
    def name(self, native_type: NativeType) -> str:
        if native_type.external in self.adapters:
            return self.adapters[native_type.external].type or ""

        return f"{self.owner(native_type.identity[:-1]).prefix}{native_type.cpp_name}"

    def interface_name(self, interface: NativeInterface) -> str:
        return f"{self.owner(tuple(interface.identity.split('.')[:-1])).prefix}{interface.cpp_name}"

    # The file of a declaration without its extension.
    def stem(self, module: tuple[str, ...], c_name: str) -> str:
        return self.owner(module).plan.files.stem(c_name.replace("_", "-"))

    # An instance of a generic record has the file of its own name, which its C name does not have.
    def type_stem(self, native_type: NativeType) -> str:
        owner = self.owner(native_type.identity[:-1])
        c_name = f"{owner.plan.prefix}_{NAME_WORDS.resolve(native_type.cpp_name, 'snake_case')}" if native_type.instance else native_type.interface or native_type.c_name
        return self.stem(native_type.identity[:-1], c_name)

    def is_class(self, native_type: NativeType) -> bool:
        return native_type.interface in self.owner(native_type.identity[:-1]).classes

    def type(self, native_type: NativeType) -> str:
        if native_type.external in self.adapters:
            return f"{self.name(native_type)} *"

        if native_type.optional_payload is not None:
            return self.boxed(native_type.optional_payload)

        if native_type.boolean:
            return "BOOL"

        # Its items are objects, as in a set or a dictionary.
        if native_type.stream_element is not None:
            return f"PolyGlueStream<{self.item(native_type.stream_element)}> *"

        element = native_type.array_element or native_type.list_element or native_type.record_element

        if element is not None:
            return f"NSArray<{self.item(element)}> *"

        if native_type.map_value is not None and native_type.set_key is not None:
            return f"NSDictionary<{self.item(native_type.set_key)}, {self.item(native_type.map_value)}> *"

        if native_type.set_key is not None:
            return f"NSSet<{self.item(native_type.set_key)}> *"

        if native_type.result_arguments:
            return f"PolyGlueResult<{', '.join('NSNull *' if argument.c_name == 'void' else self.item(argument) for argument in native_type.result_arguments)}> *"

        if native_type.value_kind:
            return "NSString *" if native_type.value_kind == "POLYGLUE_VALUE_UTF8" else "NSData *"

        if native_type.buffer:
            return BUFFER_TYPES[native_type.buffer]

        if native_type.temporal:
            return TEMPORAL_TYPES[native_type.temporal]

        if native_type.uuid:
            return "NSUUID *"

        if native_type.weak_target is not None:
            return f"PolyGlueWeakRef<{self.type(native_type.weak_target)}> *"

        if native_type.record or (native_type.interface and self.is_class(native_type)):
            return f"{self.name(native_type)} *"

        if native_type.nominal or native_type.callback:
            return self.name(native_type)

        return f"id<{self.name(native_type)}>" if native_type.interface else native_type.c_name

    # A number, a bool, an enum, flags or a duration is an NSNumber where only an object fits.
    def boxed(self, native_type: NativeType) -> str:
        return self.type(native_type) if self.is_object(native_type) else "NSNumber *"

    # An item of a collection, where NSNull stands for an absent value.
    def item(self, native_type: NativeType) -> str:
        return "id" if native_type.optional_payload is not None else self.boxed(native_type)

    def is_object(self, native_type: NativeType) -> bool:
        return self.type(native_type).endswith(("*", ">")) or native_type.callback

    def returns_object(self, native_type: NativeType) -> bool:
        return native_type.c_name != "void" and self.is_object(native_type) and native_type.optional_payload is None

    # A type and a name. A pointer ends with its star, and a block or a number is separated from the name.
    def variable(self, native_type: NativeType, name: str) -> str:
        spelled = self.type(native_type)
        return f"{spelled}{'' if spelled.endswith('*') else ' '}{name}"

    # A type in parentheses, for a parameter or a pointer to a result.
    def parameter(self, native_type: NativeType) -> str:
        return f"{'nullable ' if native_type.optional_payload is not None else ''}{self.type(native_type)}"

    def output(self, native_type: NativeType) -> str:
        spelled = self.type(native_type)
        separator = "" if spelled.endswith("*") else " "
        return f"{spelled}{separator}{'_Nullable ' if native_type.optional_payload is not None else ''}*{'_Nonnull ' if native_type.optional_payload is not None else ''}".rstrip()

    # A property copies an object that may be mutable, such as an NSMutableString. The app's own type decides itself whether it can be copied, so its object is kept as it is.
    def copies(self, native_type: NativeType) -> bool:
        payload = native_type.optional_payload or native_type

        if payload.external in self.adapters:
            return False

        collection = payload.array_element or payload.list_element or payload.record_element or payload.set_key
        return collection is not None or bool(payload.value_kind) or payload.temporal in {"date", "time"} or payload.callback

    # The attributes of a property. The payload of a variant is nil while the variant holds another case.
    def attributes(self, native_type: NativeType, payload: bool = False) -> str:
        parts = ["nonatomic", "readonly"]
        parts += ["nullable"] if native_type.optional_payload is not None or (payload and self.is_object(native_type)) else []
        parts += ["copy"] if self.copies(native_type) else []
        return ", ".join(parts)

    # What the header of a declaration needs for the types it names. A class or a protocol of another module comes with its header, because Swift reads each module on its own.
    def scope(self, types: Iterable[NativeType], own: str = "", support: Iterable[str] = (), bases: Iterable[NativeInterface] = ()) -> HeaderScope:
        imports = {f"<polyglue/objc/{name}.h>" for name in support}
        imports |= {f'"{self.stem(tuple(base.identity.split(".")[:-1]), base.c_name)}.h"' for base in bases}
        classes = set()
        protocols = set()

        for item in NativePlan.reached(types):
            imports |= {f"<polyglue/objc/{name}.h>" for name, used in (("result", item.result_arguments), ("stream", item.stream_element), ("weak-ref", item.weak_target), ("data", item.data_ref)) if used}

            if item.external in self.adapters:
                classes.add(self.name(item))
                continue

            if not (item.record or item.nominal or item.interface) or self.name(item) == own:
                continue

            module = item.identity[:-1]

            if module in self.imports or item.nominal or item.callback:
                imports.add(f'"{self.type_stem(item)}.h"')
            elif item.interface and not self.is_class(item):
                protocols.add(self.name(item))
            else:
                classes.add(self.name(item))

        return HeaderScope(tuple(sorted(imports, key=lambda name: (name[0] == '"', name))), tuple(sorted(classes)), tuple(sorted(protocols)))
