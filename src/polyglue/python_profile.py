import keyword
from collections.abc import Mapping
from dataclasses import replace
from functools import cached_property

from jinja2 import Environment

from polyglue.native_bundle import NativeBundle
from polyglue.native_interface import NativeInterface
from polyglue.native_module import CONSTANTS
from polyglue.native_operation import NativeOperation
from polyglue.native_plan import NativePlan
from polyglue.native_record import NativeRecord
from polyglue.native_type import NativeType
from polyglue.python_cpp_spelling import PythonCppSpelling
from polyglue.python_names import PythonNames, PythonScope
from polyglue.semantic_error import SemanticError
from polyglue.source_span import SourceSpan

# The members every object of another language has, so an operation cannot take one of these names.
RESERVED_MEMBERS = frozenset({"polyglue_handle", "release"})
TEMPLATES = {"enum": "python/enum.py.jinja", "record": "python/record.py.jinja", "variant": "python/variant.py.jinja", "alias": "python/alias.py.jinja", "callback": "python/callback.py.jinja", "interface": "python/interface.py.jinja"}


# The Python target: a package with one module per type, whose frozen dataclasses, enums and interface classes the app binary reads and makes, and the C++ files that name them to the support.
class PythonProfile:
    def __init__(self, plan: NativePlan, span: SourceSpan, *, package: str | None = None, imports: "Mapping[tuple[str, ...], PythonProfile] | None" = None) -> None:
        self.plan = plan
        self.span = span
        self.package = package or plan.namespace.replace("::", "_")
        self.imports = dict(imports or {})
        self.members = plan.enum_member_names
        self.hosts = {identity: self.host(identity) for identity in plan.adapters}
        self.check_plan()

    # What each file of the package declares, by the name of the declaration in the C names of the module. A generic record is named by its identity.
    @cached_property
    def declarations(self) -> dict[str, tuple[str, str, object]]:
        plan = self.plan
        found: dict[str, tuple[str, str, object]] = {definition.type.c_name: ("enum", definition.type.cpp_name, definition) for definition in plan.enums}
        found.update((record.type.c_name, ("variant" if record.type.variant else "record", record.type.cpp_name, record)) for record in plan.records if not record.type.generic)
        found.update((self.generic_key(generic.cpp_name), ("record", generic.cpp_name, generic)) for generic in plan.generics)
        found.update((alias.c_name, ("alias", alias.cpp_name, alias)) for alias in plan.aliases)
        found.update((interface.c_name, ("callback" if interface.callback else "interface", interface.cpp_name, interface)) for interface in plan.interfaces)
        return found

    def generic_key(self, name: str) -> str:
        return ".".join((*self.plan.module, name))

    # The Python module of every declaration this package can name, by C name.
    @cached_property
    def modules(self) -> dict[str, str]:
        known = {name: module for profile in self.imports.values() for name, module in profile.modules.items()}
        return known | {name: f"{self.package}.{self.file(python_name)}" for name, (_, python_name, _) in self.declarations.items()}

    # Python imports a module by the name of its file, so the file settings of the module never reach it.
    def file(self, name: str) -> str:
        return PythonNames.file(self.plan.words.resolve(name, "snake_case"))

    # The app module and the class of the host type of an adapted external type.
    def host(self, identity: tuple[str, ...]) -> tuple[str, str]:
        mapping = self.plan.adapters[identity]
        adapter = mapping.adapter
        assert adapter is not None and mapping.type is not None

        for name, references in ((mapping.type, mapping.references), (adapter.type, adapter.references or mapping.references)):
            if len(references) != 1 or not PythonProfile.dotted(references[0]) or not PythonProfile.dotted(name):
                raise SemanticError("PYTHON_EXTERNAL_IMPORT", f"The python mapping of external type {'.'.join(identity)} must name {name} as a member of exactly one Python module in imports", self.span)

        return mapping.references[0], mapping.type

    @staticmethod
    def dotted(name: str) -> bool:
        return all(part.isidentifier() and not keyword.iskeyword(part) for part in name.split("."))

    # The types that the file of a declaration names.
    @staticmethod
    def named_types(kind: str, item: object) -> tuple[NativeType, ...]:
        if kind == "enum":
            return ()

        if kind == "alias":
            return (item.type,)

        if kind in {"record", "variant"}:
            return tuple(field.type for field in item.fields)

        operations = (*item.operations, *item.statics)
        return tuple(native_type for operation in operations for native_type in (operation.result, *(argument.type for argument in operation.arguments))) + tuple(constant.type for constant in item.constants)

    # The other declarations of this package that each one names.
    @cached_property
    def links(self) -> dict[str, frozenset[str]]:
        links = {}

        for name, (kind, _, item) in self.declarations.items():
            named = {self.key(native_type) for native_type in NativePlan.reached(self.named_types(kind, item)) if native_type.external not in self.hosts}
            bases = {ancestor.c_name for ancestor in item.ancestors[:1]} if kind == "interface" else set()
            links[name] = frozenset((named | bases) & self.declarations.keys())

        return links

    @staticmethod
    def key(native_type: NativeType) -> str:
        return ".".join((*native_type.generic_module, native_type.generic)) if native_type.generic else native_type.interface or native_type.c_name

    @cached_property
    def reachable(self) -> dict[str, frozenset[str]]:
        reached = {}

        for start in self.links:
            seen: set[str] = set()
            pending = [start]

            while pending:
                following = self.links[pending.pop()] - seen
                seen |= following
                pending.extend(following)

            reached[start] = frozenset(seen)

        return reached

    # The declarations that need the given one back. Its base comes first, because Python needs a complete base class.
    def cyclic(self, name: str) -> frozenset[str]:
        kind, _, item = self.declarations[name]
        bases = {ancestor.c_name for ancestor in item.ancestors} if kind == "interface" else set()
        return frozenset(other for other in self.reachable[name] if name in self.reachable[other] and other != name) - bases

    def names(self, name: str, declared: frozenset[str], hidden: frozenset[str]) -> PythonNames:
        cyclic = self.cyclic(name) if name in self.declarations else frozenset()
        return PythonNames(PythonScope(self.modules, cyclic, self.hosts, self.members, self.package), name, declared, hidden)

    # The names a class of the file takes, which hide the same names of the modules.
    @staticmethod
    def hidden(kind: str, item: object) -> frozenset[str]:
        if kind == "record":
            return frozenset(field.cpp_name for field in item.fields)

        if kind == "interface":
            return frozenset(member.cpp_name for member in (*item.operations, *item.statics, *item.constants))

        return frozenset({"value"}) if kind == "variant" else frozenset()

    def render(self, environment: Environment) -> dict[str, bytes]:
        plan = self.plan
        environment.globals.update(profile=self)
        bundle: NativeBundle = environment.globals["bundle"]
        root = f"python/{self.package}"
        files = {f"{root}/__init__.py": ""}

        for name, (kind, python_name, item) in self.declarations.items():
            cases = (self.case_name(python_name, case.cpp_name) for case in item.fields) if kind == "variant" else ()
            names = self.names(name, frozenset({python_name, *cases}), self.hidden(kind, item))
            files[f"{root}/{self.file(python_name)}.py"] = self.python_text(environment, TEMPLATES[kind], names, key=name, name=python_name, item=item)

        if plan.constants:
            names = self.names(CONSTANTS, frozenset(constant.cpp_name for constant in plan.constants), frozenset())
            files[f"{root}/{self.file(CONSTANTS)}.py"] = self.python_text(environment, "python/constants.py.jinja", names, constants=plan.constants)

        linked = any(self.linked(interface) for interface in plan.interfaces)

        # What the public files need from the support, under names of the module.
        if linked or environment.globals["notes"].deprecates:
            files[f"{root}/internal/__init__.py"] = ""
            files[f"{root}/internal/native.py"] = environment.get_template("python/native.py.jinja").render(contract=bundle.wire_contract, linked=linked)

        return {path: text.encode("utf-8") for path, text in (files | self.bridge_files(environment, bundle)).items()}

    # The class of a file comes before its imports, because it decides which ones it needs.
    @staticmethod
    def python_text(environment: Environment, template: str, names: PythonNames, **context: object) -> str:
        body = environment.get_template(template).render(names=names, **context).strip("\n")
        # A base class must be complete before the modules that need it load, so what needs this file back loads after it.
        return "\n\n".join(part for part in (names.imports, f"\n{body}", names.late_imports) if part.strip()).lstrip("\n") + "\n"

    @staticmethod
    def linked(interface: NativeInterface) -> bool:
        return not interface.callback and not interface.constant_group

    # The C++ files that name the Python classes to the support, one per declaration that crosses.
    def bridge_files(self, environment: Environment, bundle: NativeBundle) -> dict[str, str]:
        spelling = PythonCppSpelling(bundle, self.adapted)
        environment.globals.update(typed=spelling)
        files = {}
        includes = {"polyglue/python/class.hpp"}
        named_types: list[NativeType] = []
        parts = []

        def text(template: str, **context: object) -> str:
            return environment.get_template(f"python/internal/{template}.jinja").render(**context)

        for native, definition in zip(bundle.plan.enums, self.plan.enums, strict=True):
            includes.add(bundle.cpp_header(native.type.c_name))
            parts.append(text("enum.hpp", native=native, definition=definition))

        if any(not definition.flags for definition in bundle.plan.enums) or any(not record.type.variant and not record.type.generic for record in bundle.plan.records) or bundle.plan.generics:
            includes.add(f"bridge/common/{bundle.module.types_header}")

        for native, generic in zip(bundle.plan.generics, self.plan.generics, strict=True):
            parts.append(text("generic.hpp", native=native, generic=generic))

        for native, record in zip(bundle.plan.records, self.plan.records, strict=True):
            if record.type.generic:
                continue

            types = tuple(field.type for field in native.fields)
            typed = spelling.typed(types)
            includes |= {bundle.cpp_header(native.type.c_name), *(("polyglue/python/type-list.hpp",) if typed else ())}
            named_types.extend(types if typed else ())
            parts.append(text("variant.hpp" if record.type.variant else "record.hpp", native=native, record=record, types=typed))

        for identity, mapping in self.plan.adapters.items():
            if identity[:-1] == self.plan.module:
                scope = self.external_scope(bundle, spelling, identity)
                includes |= {"polyglue/python/external.hpp", *scope.pop("includes")}
                named_types.append(spelling.native(self.plan.cpp_representations[identity]))
                parts.append(text("external.hpp", mapping=mapping, **scope))

        for native, interface in zip(bundle.plan.interfaces, self.plan.interfaces, strict=True):
            types = NativeBundle.signature_types(native)

            if interface.callback:
                includes |= {"polyglue/python/callback.hpp", bundle.cpp_header(native.c_name)}
                named_types.extend(types)
                parts.append(text("callback.hpp", native=native, interface=interface))
            elif not interface.constant_group:
                files[f"python/internal/{bundle.module.cpp_path(native.cpp_name)}.cpp"] = text("interface.cpp", native=native, interface=interface, includes=self.described_headers(bundle, types))

        if parts:
            includes |= bundle.named_headers(tuple(named_types))
            files[f"python/internal/{bundle.module.types_header}"] = environment.get_template("bridge/types.hpp.jinja").render(includes=sorted(includes), forwards=spelling.tags(tuple(named_types)).items(), parts=parts)

        files[f"python/internal/{bundle.module.folder}.cpp"] = text("module.cpp", bundle=bundle)
        return files

    # An external type is the type of its C++ adapter, or its representation when C++ has none.
    def external_scope(self, bundle: NativeBundle, spelling: PythonCppSpelling, identity: tuple[str, ...]) -> dict[str, object]:
        representation = spelling.native(self.plan.cpp_representations[identity])
        mapping = bundle.plan.cpp_adapters.get(identity)
        written = bundle.spelling.qualified(representation) if mapping is None else bundle.spelling.host(mapping.type or "")
        headers = bundle.spelling.headers((representation,)) if mapping is None else {bundle.external_header("bridge/common", identity)}
        return {"identity": identity, "native": written, "representation": spelling.spell(representation, False), "includes": headers}

    # The headers that name the classes of every value a signature reaches.
    def described_headers(self, bundle: NativeBundle, types: tuple[NativeType, ...]) -> tuple[str, ...]:
        plans = [module.plan for module in bundle.modules.modules.values()]
        records = {record.type.c_name: record for plan in plans for record in plan.records}
        callbacks = {interface.c_name: interface for plan in plans for interface in plan.interfaces if interface.callback}
        found: set[str] = set()
        seen: set[str] = set()
        pending = list(NativePlan.reached(types))

        while pending:
            native_type = pending.pop()
            name = native_type.interface or native_type.c_name

            if native_type.external in self.adapted or native_type.external in bundle.plan.cpp_adapters:
                folder = "python/internal" if native_type.external in self.adapted else "bridge/common"
                found.add(bundle.external_header(folder, native_type.external))
                native_type = replace(native_type, external=())
                name = native_type.interface or native_type.c_name

            if native_type.interface and not native_type.callback:
                found.add(bundle.cpp_header(native_type.interface))
                continue

            if not (native_type.nominal or native_type.record or native_type.callback) or name in seen:
                continue

            seen.add(name)

            if native_type.record:
                found.add(bundle.described("python/internal", records[name]))
                pending.extend(NativePlan.reached((*native_type.generic_arguments, *(field.type for field in records[name].fields))))
                continue

            found.add(bundle.types_header("python/internal", name))

            if native_type.callback:
                pending.extend(NativePlan.reached(NativeBundle.signature_types(callbacks[name])))

        return tuple(sorted(found))

    # Every external type with a Python adapter that this module can reach.
    @cached_property
    def adapted(self) -> frozenset[tuple[str, ...]]:
        return frozenset(self.plan.adapters)

    def case_name(self, variant: str, case: str) -> str:
        return variant + self.plan.words.resolve(case, "PascalCase")

    # A dataclass cannot put a field without a default after one with a default, so a record with defaults takes its fields by keyword.
    @staticmethod
    def keyword_only(record: NativeRecord) -> bool:
        return any(field.default is not None for field in record.fields)

    # An implementation runs its coroutines and the streams it returns on the event loop that was running when Python handed it over.
    @staticmethod
    def loops(interface: NativeInterface) -> bool:
        return any(operation.async_prefix or operation.result.stream_element is not None for operation in NativeBundle.operations(interface))

    # A name Python or the generated code already uses fails here with the way to rename it.
    def check_plan(self) -> None:
        plan = self.plan
        names = {name for _, name, _ in self.declarations.values()}

        for name in (*names, *(constant.cpp_name for constant in plan.constants)):
            self.check_name(name)

        for record in plan.records:
            for field in record.fields:
                if record.type.variant:
                    self.check_generated(self.case_name(record.type.cpp_name, field.cpp_name), names, f"{record.type.cpp_name}.{field.cpp_name}")
                else:
                    self.check_name(f"{record.type.cpp_name}.{field.cpp_name}")

        for definition in plan.enums:
            for member in definition.members:
                name = f"{definition.type.cpp_name}.{member.cpp_name}"
                self.check_name(name)

                if member.cpp_name == "mro":
                    raise self.collision(f"{name} is a name no Python enum member can have", name)

        for interface in plan.interfaces:
            self.check_interface(interface)

        self.check_files()

    # Two declarations never share a file, also where the file system ignores case, and the constants of the module have one of their own.
    def check_files(self) -> None:
        taken = {self.file(CONSTANTS).casefold(): "The constants of the module"} if self.plan.constants else {}

        for _, name, _ in self.declarations.values():
            file = self.file(name)

            if file.casefold() in taken:
                raise self.collision(f"{taken[file.casefold()]} and {name} need the same Python module {file}", name)

            taken[file.casefold()] = name

    def check_interface(self, interface: NativeInterface) -> None:
        # A Python class that implements a derived interface also implements its bases, so every base must be one Python may implement.
        if interface.implementable_in("python") and any(not ancestor.implementable_in("python") for ancestor in interface.ancestors):
            raise SemanticError("NATIVE_UNSUPPORTED", f"Python can implement {interface.cpp_name} only when it can also implement every interface it inherits", self.plan.place(interface.cpp_name, self.span))

        for member in (*interface.constants, *interface.operations, *interface.statics):
            name = f"{interface.cpp_name}.{member.cpp_name}"
            self.check_name(name)

            if member.cpp_name in RESERVED_MEMBERS:
                raise self.collision(f"{name} collides with a member of every object of another language", name)

        for operation in (*interface.operations, *interface.statics):
            owner = f"{interface.cpp_name}.{operation.cpp_name}"

            for argument in operation.arguments:
                self.check_name(f"{owner}.{argument.cpp_name}")

                if argument.cpp_name == "self" and operation in interface.operations:
                    raise self.collision(f"The parameter self of {owner} collides with the receiver of a Python method", owner)

    def check_generated(self, name: str, names: set[str], case: str) -> None:
        if name in names:
            raise self.collision(f"The generated Python name {name} collides with a declaration of the module", case)

    # The name has its owner before it, such as Cart.add.item for a parameter.
    def check_name(self, name: str) -> None:
        word = name.split(".")[-1]

        if keyword.iskeyword(word):
            raise self.collision(f"{word} is a Python keyword, so it cannot name {name}" if word != name else f"{name} is a Python keyword", name)

    def collision(self, message: str, name: str) -> SemanticError:
        return SemanticError("PYTHON_NAME_COLLISION", f"{message}. Rename it with @python.name", self.plan.place(name, self.span))

    # The name of a static operation among the native functions of the module, which tells overloads apart like in C.
    def native_name(self, operation: NativeOperation) -> str:
        return operation.function.removeprefix(f"{self.plan.prefix}_")
