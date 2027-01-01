from collections.abc import Iterable
from dataclasses import dataclass
from functools import cached_property

from jinja2 import Environment

from polyglue.c_spelling import CSpelling
from polyglue.canonical_encoding import canonical_digest
from polyglue.cpp_literal import CppLiteral
from polyglue.cpp_spelling import CppSpelling
from polyglue.name_words import NAME_WORDS
from polyglue.native_constants import c_scalar, c_string
from polyglue.native_field import NativeField
from polyglue.native_interface import NativeInterface
from polyglue.native_module import CONSTANTS, NativeModule, NativeModules
from polyglue.native_operation import NativeOperation
from polyglue.native_plan import NativePlan
from polyglue.native_record import NativeRecord
from polyglue.native_type import NativeType
from polyglue.native_use import NativeUse
from polyglue.note_renderer import NoteRenderer

# The names a C function of a module gives its own parameters.
C_PARAMETERS = frozenset({"completion", "cookie", "destroy", "details", "implementation", "operation", "owner", "reply", "result", "scope", "self"})


# What one file includes and declares ahead: the headers before its declaration, the types it names before they are complete, and the headers that complete them.
@dataclass(frozen=True, slots=True)
class FileScope:
    includes: tuple[str, ...]
    forwards: tuple[tuple[str, tuple[str, ...]], ...] = ()
    completed: tuple[str, ...] = ()


# Renders the C++ API of a module, its bridge and its C API. The files of a module are the same whichever language asks for them.
class NativeBundle:
    def __init__(self, module: NativeModule, modules: NativeModules, environments: dict[str, Environment]) -> None:
        self.module = module
        self.modules = modules
        self.plan = module.plan
        self.spelling = CppSpelling(module.plan, module.namespace, {name: item.namespace for name, item in modules.modules.items()})
        self.literal = CppLiteral(self.spelling, {(definition.type.identity, member.value): member.cpp_name for item in modules.modules.values() for definition in item.plan.enums for member in definition.members})
        self.converted = frozenset(module.plan.cpp_adapters)
        self.environments = environments

        for language, environment in environments.items():
            environment.globals.update(
                bundle=self,
                plan=self.plan,
                namespace=module.namespace,
                notes=NoteRenderer(self.plan.notes, language),
                cpp=self.spelling,
                c=CSpelling,
                literal=self.literal,
                c_scalar=c_scalar,
                c_string=c_string,
                c_members={(definition.type.c_name, member.value): member.c_name for definition in self.plan.named_enums for member in definition.members},
            )

    # Whether C code or Swift code, which uses the C API, can implement the interface.
    @staticmethod
    def implementable(interface: NativeInterface) -> bool:
        return interface.implementable_in("c") or interface.implementable_in("swift")

    # Every operation an object of the interface has, with the inherited ones first.
    @staticmethod
    def operations(interface: NativeInterface) -> tuple[NativeOperation, ...]:
        return (*(operation for ancestor in reversed(interface.ancestors) for operation in ancestor.operations), *interface.operations)

    # The name a method description has in the bridge of the interface that declares it. An overload is told apart like in C.
    @staticmethod
    def method_name(interface: NativeInterface, operation: NativeOperation) -> str:
        owner = next(item for item in (interface, *interface.ancestors) if operation in (*item.operations, *item.statics))
        name = operation.function.removeprefix(f"{owner.c_name}_") if NativeBundle.overloaded(owner, operation) else operation.cpp_name
        return NAME_WORDS.resolve(name, "PascalCase")

    # The positions of the callbacks an implementation may keep after the call.
    @staticmethod
    def kept(operation: NativeOperation) -> tuple[int, ...]:
        return tuple(index for index, argument in enumerate(operation.arguments) if argument.type.lifetime == "retained")

    @staticmethod
    def overloaded(interface: NativeInterface, operation: NativeOperation) -> bool:
        return sum(item.cpp_name == operation.cpp_name for item in (*NativeBundle.operations(interface), *interface.statics)) > 1

    # The arguments of the call that a generated method passes on. A value that owns memory moves.
    def passed(self, operation: NativeOperation) -> str:
        return ", ".join(name if self.copied(argument.type) else f"std::move({name})" for name, argument in zip(self.cpp_parameters(operation), operation.arguments, strict=True))

    def copied(self, native_type: NativeType) -> bool:
        return native_type.external not in self.converted and (bool(native_type.nominal) or native_type.scoped_view or bool(native_type.temporal) or native_type.uuid or (len(native_type.identity) == 1 and native_type.identity[0] not in {"string", "bytes", "DataRef"} and not native_type.parameter))

    def parameters(self, operation: NativeOperation) -> str:
        return ", ".join(f"{self.spelling.local(argument.type)} {name}" for name, argument in zip(self.cpp_parameters(operation), operation.arguments, strict=True))

    def signature(self, operation: NativeOperation, local: bool = True) -> str:
        return f"{self.spelling.spell(operation.result, local)}({', '.join(self.spelling.spell(argument.type, local) for argument in operation.arguments)})"

    @staticmethod
    def c_parameters(operation: NativeOperation) -> tuple[str, ...]:
        return NativeBundle.free_names((argument.c_name for argument in operation.arguments), C_PARAMETERS)

    @staticmethod
    def cpp_parameters(operation: NativeOperation) -> tuple[str, ...]:
        return NativeBundle.free_names((argument.cpp_name for argument in operation.arguments), frozenset({"completion"} if operation.asynchronous else ()))

    # The parameters of a function under the names of the IDL. A name the function already uses takes a Value suffix.
    @staticmethod
    def free_names(parameters: Iterable[str], taken: frozenset[str]) -> tuple[str, ...]:
        names: list[str] = []

        for name in parameters:
            while name in taken or name in names:
                name += "Value"

            names.append(name)

        return tuple(names)

    # What the containers of a C function hold and what an async call gives, as its comment.
    @staticmethod
    def c_comment(operation: NativeOperation) -> str:
        parts = [f"{name}: {comment}" for name, argument in zip(NativeBundle.c_parameters(operation), operation.arguments, strict=True) if (comment := CSpelling.comment(argument.type))]
        result = CSpelling.words(operation.result) if operation.async_prefix and operation.result.c_name != "void" else CSpelling.comment(operation.result)
        return ", ".join((*parts, *((f"result: {result}",) if result else ())))

    # Whether the result of a C function borrows from memory that its caller owns.
    def borrows(self, native_type: NativeType) -> bool:
        return native_type.c_name != "void" and not CSpelling.ticket(native_type) and not CSpelling.plain(native_type, self.modules.plain)

    def compares(self, record: NativeRecord) -> str:
        if record.type.holds_capability:
            return ""

        return "content" if any(self.measured(record, field.type) for field in record.fields) else "members"

    # Floating-point numbers compare by the rule of the support, and a record that holds them inside another record compares through that one. A record that reaches itself needs a comparison with a body, because the compiler checks a defaulted one before the record is complete.
    def measured(self, record: NativeRecord, native_type: NativeType) -> bool:
        return record.type.c_name in self.module.reachable.get(record.type.c_name, ()) or any(item.float_width for item in NativePlan.nested(native_type))

    def render(self, languages: Iterable[str]) -> dict[str, bytes]:
        files = self.cpp_files() | self.bridge_files()

        if "c" in languages:
            files |= self.c_files() | self.c_bridge_files()

        if "wire" in languages:
            files |= self.wire_files()

        return {name: text.encode("utf-8") for name, text in files.items()}

    # A folder of C++ files follows the settings of C++, and the C API those of C.
    def text(self, template: str, **context: object) -> str:
        return self.environments["c" if template.startswith("c/") else "cpp"].get_template(template).render(**context)

    def cpp_files(self) -> dict[str, str]:
        module = self.module
        files = {}

        for definition in self.plan.enums:
            template = "cpp/flags.hpp.jinja" if definition.flags else "cpp/enum.hpp.jinja"
            files[module.cpp_path(definition.type.cpp_name)] = self.text(template, definition=definition, scope=self.cpp_scope(definition.type.c_name, (), ("polyglue/flags.hpp" if definition.flags else "cstdint",)))

        for record in (record for record in self.plan.records if not record.type.generic):
            support = ("polyglue/equality.hpp",) if self.compares(record) == "content" or any(self.measured(record, field.type) for field in record.fields if record.type.variant and not record.type.holds_capability) else ()
            template = "cpp/variant.hpp.jinja" if record.type.variant else "cpp/record.hpp.jinja"
            scope = self.cpp_scope(record.type.c_name, tuple(field.type for field in record.fields), (*support, *(("variant",) if record.type.variant else ())))
            files[module.cpp_path(record.type.cpp_name)] = self.text(template, record=record, scope=scope)

        for generic in self.plan.generics:
            files[module.cpp_path(generic.cpp_name)] = self.text("cpp/generic.hpp.jinja", generic=generic, scope=self.cpp_scope(generic.c_name, tuple(field.type for field in generic.fields), ("polyglue/equality.hpp",)))

        for alias in self.plan.aliases:
            files[module.cpp_path(alias.cpp_name)] = self.text("cpp/alias.hpp.jinja", alias=alias, scope=self.cpp_scope(alias.c_name, (alias.type,)))

        for interface in self.plan.interfaces:
            template = "cpp/callback.hpp.jinja" if interface.callback else "cpp/interface.hpp.jinja"
            files[module.cpp_path(interface.cpp_name)] = self.text(template, interface=interface, scope=self.interface_scope(interface))

        if self.plan.constants:
            types, text = NativeBundle.constant_types(self.plan.constants)
            files[module.cpp_path(CONSTANTS)] = self.text("cpp/constants.hpp.jinja", scope=self.cpp_scope(CONSTANTS, types, text))

        return {f"cpp/{path}.hpp": text for path, text in files.items()}

    def interface_scope(self, interface: NativeInterface) -> FileScope:
        operations = (*interface.operations, *interface.statics)
        constants, text = NativeBundle.constant_types(interface.constants)
        types = (*(item for operation in operations for item in (operation.result, *(argument.type for argument in operation.arguments))), *constants)
        support = [*text]

        if any(operation.async_prefix for operation in operations):
            support.append("polyglue/async-callback.hpp" if interface.callback else "polyglue/async.hpp")
        elif interface.callback:
            support.append("functional")

        return self.cpp_scope(interface.c_name, types, tuple(support), interface.ancestors[:1])

    # The types of constants and the header of their text, which is a view of the literal and needs no string.
    @staticmethod
    def constant_types(constants: tuple[NativeField, ...]) -> tuple[tuple[NativeType, ...], tuple[str, ...]]:
        types = tuple(constant.type for constant in constants if constant.type.optional_payload or constant.type.value_kind != "POLYGLUE_VALUE_UTF8")
        return types, ("string_view",) if len(types) < len(constants) else ()

    # The headers a declaration needs. An interface is known by a forward declaration, and so is a declaration that needs this one back.
    def cpp_scope(self, name: str, types: tuple[NativeType, ...], support: tuple[str, ...] = (), bases: tuple[NativeInterface, ...] = ()) -> FileScope:
        includes = {*self.spelling.headers(types), *support, *(self.cpp_header(base.c_name) for base in bases)}
        forwards: dict[str, set[str]] = {}
        completed = set()
        uses = [use for native_type in types for use in NativeUse.of(native_type, self.converted)]

        for use in uses:
            owner = self.modules.owner(use.type.generic_module if use.template else use.type.identity[:-1])
            target = owner.target(use)

            if target is None or target == name:
                continue

            if use.type.interface and not use.type.callback:
                forwards.setdefault(owner.namespace, set()).add(f"class {use.type.cpp_name}")
                continue

            header = f"{owner.cpp_path(owner.names[target])}.hpp"

            # A callback is an alias, which has no forward declaration, so only a record can be known before it is complete.
            if owner is self.module and use.type.record and self.module.mutual(name, target) and not self.needs(name, target):
                forwards.setdefault(owner.namespace, set()).add(self.forward(use))
                completed.add(header)
            else:
                includes.add(header)

        return FileScope(tuple(sorted(includes)), tuple((namespace, tuple(sorted(names))) for namespace, names in sorted(forwards.items())), tuple(sorted(completed - includes)))

    def forward(self, use: NativeUse) -> str:
        if not use.template:
            return f"struct {use.type.cpp_name}"

        generic = next(generic for generic in self.plan.generics if generic.cpp_name == use.type.generic)
        return f"template <{', '.join(f'typename {parameter}' for parameter in generic.parameters)}>\nstruct {generic.cpp_name}"

    # Whether a declaration needs the complete definition of another one at any place.
    def needs(self, name: str, target: str) -> bool:
        return any(use.complete and self.module.target(use) == target for use in self.module.uses.get(name, ()))

    @staticmethod
    def module_of(interface: NativeInterface) -> tuple[str, ...]:
        return tuple(interface.identity.split(".")[:-1])

    # The struct that describes the methods of an interface, whose base another module can declare.
    def methods_of(self, interface: NativeInterface) -> str:
        owner = self.modules.owner(NativeBundle.module_of(interface))
        return f"{'' if owner is self.module else f'{self.spelling.scope(owner.namespace)}bridge::'}{interface.cpp_name}Methods"

    # The C++ header of a record. An instance of a generic record has the one of its template.
    def record_header(self, record: NativeRecord) -> str:
        if not record.type.generic:
            return self.cpp_header(record.type.c_name)

        return f"{self.modules.owner(record.type.generic_module).cpp_path(record.type.generic)}.hpp"

    # The header that describes the members of a record. The module of a generic record describes all its instances.
    def described(self, folder: str, record: NativeRecord) -> str:
        return f"{folder}/{(self.modules.owner(record.type.generic_module) if record.type.generic else self.modules.owners[record.type.c_name]).types_header}"

    # The header of a bridge that describes the values of the module of a declaration.
    def types_header(self, folder: str, c_name: str) -> str:
        return f"{folder}/{self.modules.owners[c_name].types_header}"

    def external_header(self, folder: str, external: tuple[str, ...]) -> str:
        return f"{folder}/{self.modules.owner(external[:-1]).types_header}"

    def cpp_header(self, c_name: str) -> str:
        owner = self.modules.owners[c_name]
        return f"{owner.cpp_path(owner.names[c_name])}.hpp"

    # The bridge describes the module to the support: the members of its records, the values of its enums, the adapters of its external types and the methods of its interfaces.
    def bridge_files(self) -> dict[str, str]:
        module = self.module
        header = f"bridge/common/{module.types_header}"
        includes: set[str] = set()
        parts = []

        for definition in (definition for definition in self.plan.enums if not definition.flags):
            includes |= {"polyglue/bridge/enum.hpp", self.cpp_header(definition.type.c_name)}
            parts.append(self.text("bridge/enum.hpp.jinja", definition=definition))

        for generic in self.plan.generics:
            includes |= {"polyglue/bridge/record.hpp", self.cpp_header(generic.c_name)}
            parts.append(self.text("bridge/generic.hpp.jinja", generic=generic))

        for record in (record for record in self.plan.records if not record.type.variant and not record.type.generic):
            includes |= {"polyglue/bridge/record.hpp", self.cpp_header(record.type.c_name)}
            parts.append(self.text("bridge/record.hpp.jinja", record=record))

        for external, mapping in ((external, self.plan.cpp_adapters[external]) for external in self.plan.cpp_representations if external in self.plan.cpp_adapters):
            representation = self.plan.cpp_representations[external]
            declared = {self.cpp_header(representation.interface or representation.c_name)} if len(representation.identity) > 1 else set()
            includes |= {"polyglue/bridge/external.hpp", *mapping.references, *mapping.adapter.references, *self.spelling.headers((representation,)), *declared}
            parts.append(self.text("bridge/external.hpp.jinja", mapping=mapping, representation=representation))

        files = {header: self.text("bridge/types.hpp.jinja", includes=sorted(includes), forwards=(), parts=parts)} if parts else {}

        for interface in (interface for interface in self.plan.interfaces if not interface.callback and not interface.constant_group):
            path = f"bridge/common/{module.cpp_path(interface.cpp_name)}"
            files[f"{path}.hpp"] = self.text("bridge/interface.hpp.jinja", interface=interface)

            if not interface.pure_static or any(operation.async_prefix for operation in interface.statics):
                files[f"{path}.cpp"] = self.text("bridge/interface.cpp.jinja", interface=interface, header=f"{path}.hpp")

        return files

    @staticmethod
    def signature_types(interface: NativeInterface) -> tuple[NativeType, ...]:
        operations = (*NativeBundle.operations(interface), *interface.statics)
        return tuple(item for operation in operations for item in (operation.result, *(argument.type for argument in operation.arguments)))

    def c_files(self) -> dict[str, str]:
        module = self.module
        files = {}

        for definition in self.plan.enums:
            files[definition.type.c_name] = self.text("c/enum.h.jinja", definition=definition, **self.c_scope(definition.type.c_name, (), ("stdint.h",)))

        for record in self.plan.records:
            template = "c/variant.h.jinja" if record.type.variant else "c/record.h.jinja"
            files[record.type.c_name] = self.text(template, record=record, **self.c_scope(record.type.c_name, tuple(field.type for field in record.fields)))

        for alias in self.plan.aliases:
            files[alias.c_name] = self.text("c/alias.h.jinja", alias=alias, **self.c_scope(alias.c_name, (alias.type,)))

        for interface in self.plan.interfaces:
            template = "c/callback.h.jinja" if interface.callback else "c/interface.h.jinja"
            types = (*NativeBundle.signature_types(interface), *(constant.type for constant in interface.constants))
            # The table of an interface also has the functions of its bases.
            support = ("polyglue/value.h", *(("polyglue/async.h",) if any(operation.asynchronous for operation in (*NativeBundle.operations(interface), *interface.statics)) else ()), *(("polyglue/service.h",) if interface.ancestors else ()))
            files[interface.c_name] = self.text(template, interface=interface, **self.c_scope(interface.c_name, types, support))

        if self.plan.constants:
            files["constants"] = self.text("c/constants.h.jinja", constants=self.plan.constants, **self.c_scope("constants", tuple(constant.type for constant in self.plan.constants)))

        return {f"c/{module.c_path(name)}.h": text for name, text in files.items()}

    def c_scope(self, name: str, types: tuple[NativeType, ...], support: tuple[str, ...] = ()) -> dict[str, object]:
        includes = {*support}
        completed = set()

        for native_type in NativePlan.reached(types):
            includes.add(CSpelling.header(native_type) or "polyglue/value.h")

        interfaces = [interface for interface in CSpelling.references(types) if interface != name]
        # Two headers that need each other cannot include each other, so this one declares the reference.
        declared = {interface for interface in interfaces if name in self.c_reached(interface)}
        includes.update(f"{self.modules.owners[interface].c_path(interface)}.h" for interface in interfaces if interface not in declared)

        for native_type in types:
            for held, complete in CSpelling.structs(native_type):
                if held.c_name != name:
                    header = f"{self.modules.owners[held.c_name].c_path(held.c_name)}.h"
                    (completed if not complete and self.holds(held.c_name, name) else includes).add(header)

        return {
            "guard": "_".join(part for part in f"{self.module.c_path(name)}.h".upper().replace("/", "_").replace("-", "_").replace(".", "_").split("_") if part),
            "includes": sorted(includes),
            "references": tuple(f"{interface}_ref" for interface in interfaces if interface in declared),
            "completed": sorted(completed - includes),
        }

    # The declarations of this module whose C header the header of a declaration needs, at any distance.
    def c_reached(self, name: str) -> frozenset[str]:
        found: set[str] = set()
        pending = [name]

        while pending:
            following = self.c_needs.get(pending.pop(), frozenset()) - found
            found |= following
            pending.extend(following)

        return frozenset(found)

    @cached_property
    def c_needs(self) -> dict[str, frozenset[str]]:
        uses = {record.type.c_name: tuple(field.type for field in record.fields) for record in self.plan.records}
        uses |= {interface.c_name: NativeBundle.signature_types(interface) for interface in self.plan.interfaces}
        return {name: frozenset((*(held.c_name for native_type in types for held, _ in CSpelling.structs(native_type)), *CSpelling.references(types))) for name, types in uses.items()}

    # Whether the struct of a record reaches another one, whose header then comes first.
    def holds(self, holder: str, name: str) -> bool:
        records = {record.type.c_name: record for record in self.plan.records}
        pending = [holder]
        seen = set()

        while pending:
            record = records.get(pending.pop())

            for native_type in () if record is None else (held for field in record.fields for held, _ in CSpelling.structs(field.type)):
                if native_type.c_name == name:
                    return True

                if native_type.c_name not in seen:
                    seen.add(native_type.c_name)
                    pending.append(native_type.c_name)

        return False

    # The C++ files that implement the C API of the module.
    def c_bridge_files(self) -> dict[str, str]:
        module = self.module
        header = f"c/internal/{module.types_header}"
        files = {}

        if self.plan.records:
            types = tuple(native_type for record in self.plan.records for native_type in (record.type, *record.type.generic_arguments, *(field.type for field in record.fields)))
            declared = {include for record in self.plan.records for include in (f"{module.c_path(record.type.c_name)}.h", self.record_header(record))}
            includes = {"polyglue/c/convert.hpp", *declared, *(self.described("bridge/common", record) for record in self.plan.records if not record.type.variant), *self.convert_headers(types)} - {header}
            # The plan lists a record after the ones it holds, so each conversion comes after the ones it needs.
            parts = [self.text("c-bridge/variant.hpp.jinja" if record.type.variant else "c-bridge/record.hpp.jinja", record=record) for record in self.plan.records]
            files[header] = self.text("bridge/types.hpp.jinja", includes=sorted(includes), forwards=(), parts=parts)

        for interface in (interface for interface in self.plan.interfaces if not interface.constant_group):
            path = module.c_path(interface.c_name)
            template = "c-bridge/callback.cpp.jinja" if interface.callback else "c-bridge/interface.cpp.jinja"
            files[f"c/internal/{path}.cpp"] = self.text(template, interface=interface, path=path, includes=self.convert_headers(NativeBundle.signature_types(interface)))

        return files

    # Names every declaration with its members and their order, which is what the bytes of a value depend on.
    @property
    def wire_contract(self) -> str:
        return canonical_digest("wire.module", (self.plan.module, tuple((item.identity, item.semantic, item.abi) for item in self.plan.fingerprints))).hex()

    # The functions that Dart, C# and WebAssembly share, which pass values as bytes.
    def wire_files(self) -> dict[str, str]:
        files = {f"bridge/wire/{self.module.folder}.cpp": self.text("wire/module.cpp.jinja")}

        for interface in (interface for interface in self.plan.interfaces if not interface.constant_group):
            template = "wire/callback.cpp.jinja" if interface.callback else "wire/interface.cpp.jinja"
            host = any(interface.implementable_in(language) for language in ("dart", "csharp", "js"))
            files[f"bridge/wire/{self.module.cpp_path(interface.cpp_name)}.cpp"] = self.text(template, interface=interface, host=host, includes=self.described_headers(NativeBundle.signature_types(interface)))

        return files

    # The C++ headers of every type that a description names.
    def named_headers(self, types: tuple[NativeType, ...]) -> set[str]:
        reached = tuple(NativePlan.reached(types))
        records = {record.type.c_name: record for module in self.modules.modules.values() for record in module.plan.records}
        externals = {self.external_header("bridge/common", item.external) for item in reached if item.external in self.converted}
        declared = {self.record_header(records[item.c_name]) if item.record else self.cpp_header(item.interface or item.c_name) for item in reached if item.record or item.interface or item.nominal}
        return {*self.spelling.headers(types), *externals, *declared}

    # The headers that describe the values of the given types to the support.
    def described_headers(self, types: tuple[NativeType, ...]) -> tuple[str, ...]:
        records = {record.type.c_name: record for module in self.modules.modules.values() for record in module.plan.records}
        found = set()
        seen = set()
        pending = list(NativePlan.reached(types))

        while pending:
            native_type = pending.pop()

            if native_type.external in self.converted:
                found.add(self.external_header("bridge/common", native_type.external))

            if native_type.nominal == "enum":
                found.add(self.types_header("bridge/common", native_type.c_name))

            if native_type.interface and not native_type.callback:
                found.add(self.cpp_header(native_type.interface))

            record = records.get(native_type.c_name)

            if record is not None and native_type.c_name not in seen:
                seen.add(native_type.c_name)
                pending.extend(NativePlan.reached(tuple(field.type for field in record.fields)))

                if not record.type.variant:
                    found.add(self.described("bridge/common", record))

        return tuple(sorted(found))

    # The bridge headers that convert the values of the given types between C and C++.
    def convert_headers(self, types: tuple[NativeType, ...]) -> tuple[str, ...]:
        found = set()

        for native_type in NativePlan.reached(types):
            if native_type.external in self.converted:
                found.add(self.external_header("bridge/common", native_type.external))

            if native_type.nominal == "enum":
                found.add(self.types_header("bridge/common", native_type.c_name))

            if native_type.interface and not native_type.callback:
                found.add(self.cpp_header(native_type.interface))

            if native_type.record:
                found.add(self.types_header("c/internal", native_type.c_name))

        return tuple(sorted(found))
