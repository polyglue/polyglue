import keyword
from collections.abc import Mapping
from dataclasses import replace

from jinja2 import Environment

from polyglue.external_adapter import ExternalAdapter
from polyglue.imported_layouts import ImportedLayouts
from polyglue.instance_naming import InstanceNaming
from polyglue.name_words import NAME_WORDS
from polyglue.native_contract import contract_words
from polyglue.native_defaults import python_default
from polyglue.native_field import NativeField
from polyglue.native_interface import NativeInterface
from polyglue.native_names import module_file_stem
from polyglue.native_operation import NativeOperation
from polyglue.native_plan import NativePlan
from polyglue.native_record import NativeRecord
from polyglue.native_type import NativeType
from polyglue.packed_list_layout import PackedListLayout
from polyglue.semantic_error import SemanticError
from polyglue.source_span import SourceSpan

# A date and a uuid are Python's own types, and the exact wrappers of the support runtime hold an instant and a duration, whose range and precision datetime and timedelta do not cover.
TEMPORAL_HINTS = {"date": "polyglue_datetime.date", "timestamp": "polyglue_timestamp.PolyGlueTimestamp", "duration": "polyglue_duration.PolyGlueDuration"}
INTEGERS = {f"{prefix}int{width}_t": (width, signed) for prefix, signed in (("", True), ("u", False)) for width in (8, 16, 32, 64)}
FLOATS = {"float": 32, "double": 64}
# The struct format of each scalar array element in native byte order. A bool is one byte and an enum or flags value a 32-bit word.
ARRAY_CODES = {"int8_t": "b", "uint8_t": "B", "int16_t": "h", "uint16_t": "H", "int32_t": "i", "uint32_t": "I", "int64_t": "q", "uint64_t": "Q", "float": "f", "double": "d", "bool": "B"}
# The members every generated proxy has, so an operation cannot take one of these names.
RESERVED_MEMBERS = frozenset({"polyglue_owned", "polyglue_release", "polyglue_service", "polyglue_stored_token", "polyglue_token", "release", "weaken"})
# The expression that tells inside a value of several parts whether its reader owns the references.
ADOPTED = "adoption.owned"
CALL_LOCALS = frozenset({"exchange", "values", "words"})
# The built-in names the generated code uses. A declaration of the module cannot take one, and a member that takes one hides it from the rest of its class.
BUILTIN_NAMES = frozenset({"bool", "bytes", "callable", "float", "int", "isinstance", "list", "object", "staticmethod", "str", "tuple"})


# The Python target: a package of frozen dataclasses, enums, interface classes and service slots over one generated CPython extension. Values cross as the 64-bit words and byte slots of the shared word glue.
class PythonProfile:
    def __init__(self, plan: NativePlan, span: SourceSpan, *, binary: str, package: str | None = None, header: str | None = None, imports: "Mapping[tuple[str, ...], PythonProfile] | None" = None) -> None:
        plan = InstanceNaming.plan(plan)
        imported = list((imports or {}).values())
        # A declaration of a dependency lives in the package of its own module, so this package refers to it, and to its codecs, through that package.
        self.owners: dict[str, str] = {name: owner for profile in imported for name, owner in profile.declarations().items()}
        self.span = span
        self.package = package or "_".join(plan.module)
        self.header = header or f'"{module_file_stem(plan.module)}.h"'
        # The glue of this module is a submodule of the app binary, which is a top-level extension module next to the package.
        self.glue_module = "_".join(plan.module)
        self.plan = plan

        if self.package == binary:
            raise SemanticError("PYTHON_NAME_COLLISION", f"The Python package {self.package} has the name of the app binary, so Python cannot import both. Set targets.python.package or name the app binary in project.binary or module.binary", span)

        # The glue also reads and writes the values of every module this one imports, so it holds their word layouts once each.
        self.glue = ImportedLayouts.merge(plan, [profile.glue for profile in imported])
        # The external types whose Python mapping names a host type and adapter, which the public API uses in place of the representation.
        self.adapters = plan.adapters
        self.hosts = self.host_modules()
        self.members = plan.enum_member_names
        # The built-in names a member of a generated class hides.
        self.hidden = BUILTIN_NAMES & ({field.cpp_name for record in plan.records for field in record.fields} | {operation.cpp_name for interface in plan.interfaces for operation in (*interface.operations, *interface.statics)})
        self.layout = PackedListLayout(self.glue, span, "PYTHON")
        self.contract = contract_words(plan)
        self.check_plan(plan)

    # The declarations this package and its dependencies define, by C name, each with the package that defines it.
    def declarations(self) -> dict[str, str]:
        plan = self.plan
        own = [record.type.c_name for record in plan.records] + [definition.type.c_name for definition in plan.enums] + [interface.c_name for interface in plan.interfaces] + [stream.stream for stream in plan.streams]
        return self.owners | dict.fromkeys(own, self.package)

    # The packages of the dependencies, each with the name this package imports it as.
    def imported_packages(self) -> list[tuple[str, str]]:
        return [(package, PythonProfile.alias(package)) for package in sorted(set(self.owners.values()))]

    # The app modules that define the host types of adapted external types, each with the name this package imports it as. An adapter's module may import this package, so it loads with the first conversion instead.
    def host_modules(self) -> dict[str, str]:
        modules: set[str] = set()

        for identity, mapping in self.adapters.items():
            adapter = mapping.adapter
            assert adapter is not None and mapping.type is not None

            for name, references in ((mapping.type, mapping.references), (adapter.type, adapter.references or mapping.references)):
                if len(references) != 1 or not PythonProfile.dotted(references[0]) or not PythonProfile.dotted(name):
                    raise SemanticError("PYTHON_EXTERNAL_IMPORT", f"The python mapping of external type {'.'.join(identity)} must name {name} as a member of exactly one Python module in imports", self.span)

            modules.add(mapping.references[0])

        return {module: f"polyglue_host_{index}" for index, module in enumerate(sorted(modules))}

    @staticmethod
    def dotted(name: str) -> bool:
        return all(part.isidentifier() and not keyword.iskeyword(part) for part in name.split("."))

    # The functions that convert each adapted external type: the suffix of their names, the hint of the host type, and the module, class and functions of the adapter.
    def converters(self) -> list[tuple[str, str, str, ExternalAdapter]]:
        rows = []

        for identity, mapping in sorted(self.adapters.items()):
            adapter = mapping.adapter
            assert adapter is not None
            module = (adapter.references or mapping.references)[0]
            rows.append(("_".join(identity), self.host_hint(identity), module, adapter))

        return rows

    def host_hint(self, identity: tuple[str, ...]) -> str:
        mapping = self.adapters[identity]
        return f"{self.hosts[mapping.references[0]]}.{mapping.type}"

    @staticmethod
    def alias(package: str) -> str:
        return "polyglue_import_" + package.replace(".", "_")

    # A name of the declaration with this C name, qualified with its package when a dependency defines it.
    def named(self, c_name: str, name: str) -> str:
        package = self.owners.get(c_name)
        return name if package is None else f"{PythonProfile.alias(package)}.{name}"

    def render(self, environment: Environment, plan: NativePlan) -> dict[str, bytes]:
        plan = InstanceNaming.plan(plan)
        context = {"plan": plan, "profile": self}
        root = f"python/{self.package}"
        return {
            f"{module_file_stem(plan.module)}-python.cpp": environment.get_template("python/bindings.cpp.jinja").render(context).encode("utf-8"),
            f"{root}/__init__.py": b"",
            f"{root}/bindings.py": environment.get_template("python/bindings.py.jinja").render(context).encode("utf-8"),
            f"{root}/api.py": environment.get_template("python/api.py.jinja").render(context).encode("utf-8"),
        }

    # The target implements a coherent subset today. Every declaration outside it fails here with its reason, never with a partial binding.
    def check_plan(self, plan: NativePlan) -> None:
        names = {record.type.cpp_name for record in plan.records} | {definition.type.cpp_name for definition in plan.enums} | {interface.cpp_name for interface in plan.interfaces}

        for alias in plan.aliases:
            self.check_declaration(alias.cpp_name)

        for constant in plan.constants:
            self.check_declaration(constant.cpp_name)

        for record in plan.records:
            self.check_declaration(record.type.cpp_name)

            for field in record.fields:
                if not record.type.variant:
                    self.check_name(field.cpp_name)

            for case in record.fields if record.type.variant else ():
                self.check_generated(PythonProfile.case_name(record.type, case.cpp_name), names)

        for definition in plan.enums:
            self.check_declaration(definition.type.cpp_name)

            for member in definition.members:
                self.check_name(member.cpp_name)

                if member.cpp_name == "mro":
                    raise SemanticError("PYTHON_NAME_COLLISION", f"{definition.type.cpp_name}.{member.cpp_name} is a name no Python enum member can have. Rename it with @python.name", self.span)

        for interface in plan.interfaces:
            self.check_interface(interface, names)

    def check_interface(self, interface: NativeInterface, names: set[str]) -> None:
        self.check_declaration(interface.cpp_name)

        if interface.implementable_in("python"):
            self.check_generated(f"{interface.cpp_name}Proxy", names)

        # A Python class that implements a derived interface also implements its bases, so every base must be one Python may implement.
        if interface.implementable_in("python") and any(not ancestor.implementable_in("python") for ancestor in interface.ancestors):
            raise self.unsupported(f"Python can implement {interface.cpp_name} only when it can also implement every interface it inherits")

        for operation in (*interface.operations, *interface.statics):
            self.check_name(operation.cpp_name)

            if operation.cpp_name in RESERVED_MEMBERS:
                raise SemanticError("PYTHON_NAME_COLLISION", f"{interface.cpp_name}.{operation.cpp_name} collides with a member of the generated Python proxy. Rename it with @python.name", self.span)

            for argument in operation.arguments:
                self.check_name(argument.cpp_name)

                if argument.cpp_name == "self" and operation in interface.operations and not interface.statics_of:
                    raise SemanticError("PYTHON_NAME_COLLISION", f"The parameter self of {interface.cpp_name}.{operation.cpp_name} collides with the receiver of a Python method. Rename it with @python.name", self.span)

    # A value that holds interface references or shared bytes lends or transfers them, and adopts or retains them, as the call that carries it decides.
    @staticmethod
    def exchanges(native_type: NativeType) -> bool:
        return native_type.captures_owners

    def check_generated(self, name: str, names: set[str]) -> None:
        if name in names:
            raise SemanticError("PYTHON_NAME_COLLISION", f"The generated Python name {name} collides with a declaration of the module", self.span)

    def check_declaration(self, name: str) -> None:
        self.check_name(name)

        if name in BUILTIN_NAMES:
            raise SemanticError("PYTHON_NAME_COLLISION", f"{name} is a Python built-in the generated code uses. Rename it with @python.name", self.span)

    def check_name(self, name: str) -> None:
        if keyword.iskeyword(name):
            raise SemanticError("PYTHON_NAME_COLLISION", f"{name} is a Python keyword. Rename it with @python.name", self.span)

    # The built-in name, or its name through the builtins module when a member of a generated class hides it.
    def builtin(self, name: str) -> str:
        return f"polyglue_builtins.{name}" if name in self.hidden else name

    def unsupported(self, message: str) -> SemanticError:
        return SemanticError("NATIVE_UNSUPPORTED", message, self.span)

    # Python implements an async operation, so the package runs its coroutines through the async job support.
    @staticmethod
    def provides_async(plan: NativePlan) -> bool:
        return any(interface.implementable_in("python") and interface.has_async for interface in plan.interfaces)

    # The stream types a Python implementation or function returns, which each get an offer function that hands one item to the native stream.
    @staticmethod
    def produced_streams(plan: NativePlan) -> set[str]:
        return {operation.result.stream for interface in plan.interfaces if interface.implementable_in("python") for operation in interface.operations if operation.result.stream_element is not None}

    # An implementation that returns a stream, also through an inherited operation, pumps its items into native code.
    @staticmethod
    def pumps(plan: NativePlan) -> bool:
        return any(interface.implementable_in("python") and operation.result.stream for interface in plan.interfaces for operation in PythonProfile.operations(interface))

    # An implementation runs its coroutines and the pumps of the streams it returns on the event loop that was running when it was set.
    @staticmethod
    def uses_loop(interface: NativeInterface) -> bool:
        return interface.has_async or any(operation.result.stream_element is not None for operation in PythonProfile.operations(interface))

    # The declared CancellationToken argument of an async operation, which the native operation observes by itself.
    @staticmethod
    def declared_token(operation: NativeOperation) -> str | None:
        return next((PythonProfile.received(argument) for argument in operation.arguments if argument.type.cancellation), None)

    # The modules the type hints of the package name: collections.abc, datetime, uuid and the support wrappers of an instant and a duration.
    @staticmethod
    def hint_modules(plan: NativePlan) -> set[str]:
        types = [field.type for record in plan.records for field in record.fields] + [constant.type for constant in plan.constants]
        types.extend(item for interface in plan.interfaces for operation in (*interface.operations, *interface.statics) for item in (operation.result, *(argument.type for argument in operation.arguments)))
        types.extend(plan.packed_values)
        nested = [item for native_type in types for item in PythonProfile.nested_types(native_type)]
        modules = {native_type.temporal for native_type in nested if native_type.temporal}
        modules |= {"uuid"} if any(native_type.uuid for native_type in nested) else set()
        modules |= {"result"} if any(native_type.result_arguments for native_type in nested) else set()
        modules |= {"cancellation"} if any(native_type.cancellation for native_type in nested) else set()
        modules |= {"stream"} if plan.streams else set()
        modules |= {"data"} if any(native_type.buffer for native_type in nested) else set()
        modules |= {"weak"} if any(native_type.weak_target is not None for native_type in nested) or any(not interface.callback and not interface.pure_static for interface in plan.interfaces) else set()
        modules |= {"collections"} if any(interface.callback for interface in plan.interfaces) or PythonProfile.provides(plan) else set()
        return modules | ({"collections"} if any(PythonProfile.collection(native_type) for native_type in nested) else set())

    # A type and every type it holds as an optional payload, a collection element, a key or a value.
    @staticmethod
    def nested_types(native_type: NativeType) -> list[NativeType]:
        inner = [item for item in (native_type.optional_payload, native_type.stream_element, native_type.weak_target, *native_type.result_arguments, native_type.record_element, native_type.array_element, native_type.list_element, native_type.set_key, native_type.map_value) if item is not None]
        return [native_type, *(nested for item in inner for nested in PythonProfile.nested_types(item))]

    @staticmethod
    def collection(native_type: NativeType) -> bool:
        return any(item is not None for item in (native_type.record_element, native_type.array_element, native_type.list_element, native_type.set_key))

    # The Python literal of a declared default or constant.
    def default(self, field: NativeField) -> str:
        return python_default(field, self.members, lambda native_type: self.named(native_type.c_name, native_type.cpp_name))

    # A dataclass cannot put a field without a default after one with a default, so a record with defaults takes its fields by keyword.
    @staticmethod
    def keyword_only(record: NativeRecord) -> bool:
        return any(field.default is not None for field in record.fields)

    @staticmethod
    def case_name(variant: NativeType, case: str) -> str:
        return variant.cpp_name + NAME_WORDS.resolve(case, "PascalCase")

    # The names the package exports, which api.py imports in order.
    @staticmethod
    def public_names(plan: NativePlan) -> list[str]:
        cases = [PythonProfile.case_name(record.type, case.cpp_name) for record in plan.records if record.type.variant for case in record.fields]
        types = [definition.type.cpp_name for definition in plan.enums] + [record.type.cpp_name for record in plan.records]
        return sorted([*types, *cases, *(item.cpp_name for item in (*plan.interfaces, *plan.constants, *plan.aliases))], key=str.lower)

    @staticmethod
    def provides(plan: NativePlan) -> bool:
        return any(interface.implementable_in("python") and not interface.callback for interface in plan.interfaces)

    @staticmethod
    def proxy(interface: NativeInterface) -> str:
        return f"{interface.cpp_name}Proxy" if interface.implementable_in("python") else interface.cpp_name

    # A hint that names a declaration of the module is quoted, because a dataclass evaluates its annotations before later declarations exist.
    def type_hint(self, native_type: NativeType) -> str:
        return self.quoted(native_type, self.bare_hint(native_type))

    # An implementation returns any async iterable for a stream, and a caller receives a PolyGlueStream, which is one.
    def implementation_hint(self, native_type: NativeType) -> str:
        return self.quoted(native_type, self.produced_hint(native_type))

    # A callback type names the same iterable, because its writer passes an async generator and its reader iterates what it returns.
    def produced_hint(self, native_type: NativeType) -> str:
        if native_type.stream_element is None:
            return self.bare_hint(native_type)

        return f"polyglue_collections.AsyncIterable[{self.bare_hint(native_type.stream_element)}]"

    # A hint that names a generated type is quoted, so a type declared later in the module resolves.
    def quoted(self, native_type: NativeType, hint: str) -> str:
        named = any(item.interface or item.record or item.nominal or item.external in self.adapters for item in PythonProfile.nested_types(native_type))
        return f'"{hint}"' if named else hint

    def bare_hint(self, native_type: NativeType) -> str:
        if native_type.external in self.adapters:
            return self.host_hint(native_type.external)

        if native_type.optional_payload is not None:
            return f"{self.bare_hint(native_type.optional_payload)} | None"

        if native_type.stream_element is not None:
            return f"polyglue_stream.PolyGlueStream[{self.bare_hint(native_type.stream_element)}]"

        if native_type.c_name == "void":
            return "None"

        if native_type.result_arguments:
            success, failure = native_type.result_arguments
            return f"polyglue_success.Success[{self.bare_hint(success)}] | polyglue_failure.Failure[{self.bare_hint(failure)}]"

        element = native_type.record_element or native_type.array_element or native_type.list_element

        if element is not None:
            return f"polyglue_collections.Sequence[{self.bare_hint(element)}]"

        if native_type.map_value is not None:
            return f"polyglue_collections.Mapping[{self.bare_hint(native_type.set_key)}, {self.bare_hint(native_type.map_value)}]"

        if native_type.set_key is not None:
            return f"polyglue_collections.Set[{self.bare_hint(native_type.set_key)}]"

        if native_type.boolean:
            return self.builtin("bool")

        if native_type.float_width:
            return self.builtin("float")

        if native_type.value_kind == "POLYGLUE_VALUE_UTF8":
            return self.builtin("str")

        if native_type.value_kind == "POLYGLUE_VALUE_BYTES":
            return self.builtin("bytes")

        # A view borrows the storage of a PolyGlueData the caller owns for the call, and a DataRef owns shared native bytes.
        if native_type.buffer:
            return "polyglue_data.PolyGlueData"

        # A weak reference names an implementation without keeping it alive, and lock() opens it as its interface while it lives.
        if native_type.weak_target is not None:
            return f"polyglue_weak_ref.PolyGlueWeakRef[{self.bare_hint(native_type.weak_target)}]"

        if native_type.interface or native_type.record or native_type.nominal:
            return self.named(native_type.interface or native_type.c_name, native_type.cpp_name)

        if native_type.temporal:
            return TEMPORAL_HINTS[native_type.temporal]

        if native_type.cancellation:
            return "polyglue_cancellation_token.CancellationToken"

        if native_type.uuid:
            return "polyglue_uuid.UUID"

        return self.builtin("int")

    def width(self, native_type: NativeType) -> int:
        return self.layout.width(native_type)

    def slots(self, native_type: NativeType) -> bool:
        return bool(self.layout.byte_slots(native_type))

    def argument_width(self, operation: NativeOperation) -> int:
        return self.layout.field_width(operation.arguments)

    def argument_slots(self, operation: NativeOperation) -> bool:
        return bool(self.layout.field_byte_slots(operation.arguments))

    def fields(self, operation: NativeOperation) -> list[tuple[object, int]]:
        return self.layout.fields(operation.arguments)

    # A call builds its words and byte values in locals, so an argument with the name of one gets another name first.
    @staticmethod
    def received(argument: NativeField) -> str:
        return f"polyglue_argument_{argument.cpp_name}" if argument.cpp_name in CALL_LOCALS else argument.cpp_name

    @staticmethod
    def hidden_arguments(operation: NativeOperation) -> list[tuple[str, str]]:
        return [(argument.cpp_name, PythonProfile.received(argument)) for argument in operation.arguments if argument.cpp_name in CALL_LOCALS]

    def record_fields(self, record: object) -> list[tuple[object, int]]:
        return self.layout.fields(record.fields)

    # The Python statement that writes one value at a word offset. Text and bytes go to the byte slot of the same index. A caller lends the references it writes, an implementation transfers them, and a record codec decides at run time through its transfer argument.
    def encode(self, native_type: NativeType, value: str, offset: str, mode: str = "lend") -> str:
        if native_type.external in self.adapters:
            converted = f"polyglue_to_representation_{'_'.join(native_type.external)}({value})"
            representation = replace(native_type, external=())
            # Native code borrows the references of the new representation, so the exchange keeps it until the call ends.
            return self.encode(representation, f"exchange.hold({converted})" if PythonProfile.exchanges(representation) else converted, offset, mode)

        if native_type.optional_payload is not None:
            payload = self.encode(native_type.optional_payload, "polyglue_present", f"{offset} + 1", mode)
            lines = [f"polyglue_present = {value}", "if polyglue_present is None:", f"    words[{offset}] = 0", "else:", f"    words[{offset}] = 1", *(f"    {line}" for line in payload.splitlines())]
            return "\n".join(lines)

        if native_type.result_arguments:
            branches = [self.encode(branch, "polyglue_branch", f"{offset} + 1", mode) if branch.c_name != "void" else "pass" for branch in native_type.result_arguments]
            lines = [f"polyglue_tag, polyglue_branch = polyglue_words.Words.result_branch({value})", f"words[{offset}] = polyglue_tag", "if polyglue_tag == 0:", *(f"    {line}" for line in branches[0].splitlines()), "else:", *(f"    {line}" for line in branches[1].splitlines())]
            return "\n".join(lines)

        if native_type.array_element is not None:
            return f'values[{offset}] = polyglue_words.Words.encode_array({value}, {self.array_check(native_type.array_element)}, "{PythonProfile.array_code(native_type.array_element)}")'

        if native_type.list_element is not None:
            kind = "text" if native_type.list_element.value_kind == "POLYGLUE_VALUE_UTF8" else "byte"
            return f"values[{offset}] = polyglue_words.Words.encode_{kind}_list({value})"

        if (native_type.record_element is not None or native_type.set_key is not None) and PythonProfile.exchanges(native_type):
            transfer = {"lend": "False", "transfer": "True"}.get(mode, "transfer")
            return f"values[{offset}] = polyglue_write_{native_type.c_name}({value}, exchange, {transfer})"

        if native_type.record_element is not None or native_type.set_key is not None:
            return f"values[{offset}] = polyglue_write_{native_type.c_name}({value})"

        if native_type.boolean:
            return f"words[{offset}] = polyglue_words.Words.encode_bool({value})"

        if native_type.float_width:
            return f"words[{offset}] = polyglue_words.Words.encode_float({value}, {native_type.float_width})"

        if native_type.value_kind == "POLYGLUE_VALUE_UTF8":
            return f"values[{offset}] = polyglue_words.Words.encode_text({value})"

        if native_type.value_kind == "POLYGLUE_VALUE_BYTES":
            return f"values[{offset}] = polyglue_words.Words.encode_bytes({value})"

        if native_type.nominal:
            return f"words[{offset}] = {self.named(native_type.c_name, f'polyglue_write_{native_type.c_name}')}({value})"

        if native_type.temporal:
            return f"words[{offset}] = polyglue_words.Words.encode_{native_type.temporal}({value})"

        if native_type.uuid:
            return f"words[{offset} : {offset} + 2] = polyglue_words.Words.encode_uuid({value})"

        # A Python implementation's async iterable is pumped into a new native stream, whose source ticket native code takes over.
        if native_type.stream_element is not None:
            return f"words[{offset} : {offset} + 4] = polyglue_stream_producer.StreamProducer.produce(loop, {value}, {self.named(native_type.stream, f'polyglue_offer_{native_type.stream}')})"

        if native_type.cancellation:
            return f"words[{offset} : {offset} + 4] = polyglue_cancellation_token.CancellationToken.lend({value})"

        # A DataRef inside a value a codec writes is lent or transferred as the call that carries it decides at run time.
        if native_type.data_ref and mode == "dynamic":
            return f"words[{offset} : {offset} + 4] = polyglue_data.PolyGlueData.transfer({value}, exchange) if transfer else polyglue_data.PolyGlueData.lend({value})"

        if native_type.buffer:
            return f"words[{offset} : {offset} + 4] = polyglue_data.PolyGlueData.{f'transfer({value}, exchange)' if mode == 'transfer' else f'lend({value})'}"

        # A WeakRef inside a value a codec writes follows the call at run time like a DataRef.
        if native_type.weak_target is not None and mode == "dynamic":
            return f"words[{offset} : {offset} + 4] = polyglue_weak_ref.PolyGlueWeakRef.transfer({value}, exchange) if transfer else polyglue_weak_ref.PolyGlueWeakRef.lend({value})"

        if native_type.weak_target is not None:
            return f"words[{offset} : {offset} + 4] = polyglue_weak_ref.PolyGlueWeakRef.{f'transfer({value}, exchange)' if mode == 'transfer' else f'lend({value})'}"

        if native_type.record and PythonProfile.exchanges(native_type):
            transfer = {"lend": "False", "transfer": "True"}.get(mode, "transfer")
            return f"{self.named(native_type.c_name, f'polyglue_write_{native_type.c_name}')}({value}, words, values, {offset}, exchange, {transfer})"

        if native_type.record:
            return f"{self.named(native_type.c_name, f'polyglue_write_{native_type.c_name}')}({value}, words, values, {offset})"

        if native_type.interface and mode == "dynamic":
            transfer_name = self.named(native_type.interface, f"polyglue_transfer_{native_type.interface}")
            lend_name = self.named(native_type.interface, f"polyglue_lend_{native_type.interface}")
            return f"words[{offset} : {offset} + 4] = ({transfer_name} if transfer else {lend_name})({value}, exchange)"

        if native_type.interface:
            return f"words[{offset} : {offset} + 4] = {self.named(native_type.interface, f'polyglue_{mode}_{native_type.interface}')}({value}, exchange)"

        width, signed = INTEGERS[native_type.c_name]
        return f"words[{offset}] = polyglue_words.Words.encode_integer({value}, {width}, {signed})"

    # Who owns the references inside a value its codec reads.
    @staticmethod
    def adopted(native_type: NativeType) -> bool | str:
        return ADOPTED if PythonProfile.exchanges(native_type) else True

    # The Python expression that reads one value at a word offset. A received reference is owned by a caller and borrowed by an implementation, and a value of several parts decides at run time through its adoption.
    def decode(self, native_type: NativeType, offset: str, owned: bool | str = True) -> str:
        if native_type.external in self.adapters:
            representation = self.decode(replace(native_type, external=()), offset, owned)
            convert = f"polyglue_from_representation_{'_'.join(native_type.external)}"
            return f"{convert}({representation})" if isinstance(owned, bool) else f"adoption.convert({convert}, {representation})"

        # A value of several parts adopts every reference it holds before the failure of one part is raised.
        if isinstance(owned, bool) and PythonProfile.exchanges(native_type) and not native_type.owner_token:
            return f"polyglue_adoption.Adoption.read({owned}, lambda adoption: {self.decode(native_type, offset, ADOPTED)})"

        if native_type.stream_element is not None:
            return f"polyglue_stream.PolyGlueStream(polyglue_token(words, {offset}), {self.named(native_type.stream, f'polyglue_take_{native_type.stream}')})"

        if native_type.optional_payload is not None:
            payload = self.decode(native_type.optional_payload, f"{offset} + 1", owned)
            return f"(None if polyglue_words.Words.decode_tag(words[{offset}], 2) == 0 else {payload})"

        if native_type.result_arguments:
            success, failure = (self.decode(branch, f"{offset} + 1", owned) if branch.c_name != "void" else "None" for branch in native_type.result_arguments)
            return f"(polyglue_success.Success({success}) if polyglue_words.Words.decode_tag(words[{offset}], 2) == 0 else polyglue_failure.Failure({failure}))"

        if native_type.array_element is not None:
            return self.array_read(native_type.array_element, f"values[{offset}]")

        if native_type.list_element is not None:
            kind = "text" if native_type.list_element.value_kind == "POLYGLUE_VALUE_UTF8" else "byte"
            return f"polyglue_words.Words.decode_{kind}_list(values[{offset}])"

        if (native_type.record_element is not None or native_type.set_key is not None) and PythonProfile.exchanges(native_type):
            return f"polyglue_read_{native_type.c_name}(values[{offset}], adoption)"

        if native_type.record_element is not None or native_type.set_key is not None:
            return f"polyglue_read_{native_type.c_name}(values[{offset}])"

        if native_type.boolean:
            return f"polyglue_words.Words.decode_bool(words[{offset}])"

        if native_type.float_width:
            return f"polyglue_words.Words.decode_float(words[{offset}], {native_type.float_width})"

        if native_type.value_kind == "POLYGLUE_VALUE_UTF8":
            return f"polyglue_words.Words.decode_text(values[{offset}])"

        if native_type.value_kind == "POLYGLUE_VALUE_BYTES":
            return f"polyglue_words.Words.decode_bytes(values[{offset}])"

        if native_type.nominal:
            return f"{self.named(native_type.c_name, f'polyglue_read_{native_type.c_name}')}(words[{offset}])"

        if native_type.temporal:
            return f"polyglue_words.Words.decode_{native_type.temporal}(words[{offset}])"

        if native_type.uuid:
            return f"polyglue_words.Words.decode_uuid(words[{offset}], words[{offset} + 1])"

        # A DataRef a native result transfers is adopted, and one a native caller lends a Python implementation is retained so the implementation may keep it.
        if native_type.data_ref and owned is True:
            return f"polyglue_data.PolyGlueData(polyglue_token(words, {offset}), True)"

        if native_type.data_ref and owned is False:
            return f"polyglue_data.PolyGlueData.retained(polyglue_token(words, {offset}))"

        # A value of several parts decides at run time through its adoption.
        if native_type.data_ref:
            return f"(polyglue_data.PolyGlueData(polyglue_token(words, {offset}), True) if {owned} else polyglue_data.PolyGlueData.retained(polyglue_token(words, {offset})))"

        # A weak ticket a native result transfers is adopted, and one a native caller lends a Python implementation is retained so the implementation may keep it.
        if native_type.weak_target is not None:
            opener = f"lambda owner: {self.named(native_type.weak_target.interface, f'polyglue_receive_{native_type.weak_target.interface}')}(owner, True)"
            adopted = f"polyglue_weak_ref.PolyGlueWeakRef(polyglue_token(words, {offset}), True, {opener})"
            retained = f"polyglue_weak_ref.PolyGlueWeakRef.retained(polyglue_token(words, {offset}), {opener})"
            return adopted if owned is True else retained if owned is False else f"({adopted} if {owned} else {retained})"

        # A view names a loan the runtime revokes when the call returns, so a Python implementation borrows it and any later use fails as a stale handle.
        if native_type.buffer:
            return f"polyglue_data.PolyGlueData(polyglue_token(words, {offset}), False)"

        # A Python implementation borrows the token native code lends for the call, and retain() keeps it.
        if native_type.cancellation:
            return f"polyglue_cancellation_token.CancellationToken(polyglue_token(words, {offset}), False)"

        if native_type.record and PythonProfile.exchanges(native_type):
            return f"{self.named(native_type.c_name, f'polyglue_read_{native_type.c_name}')}(words, values, {offset}, adoption)"

        if native_type.record:
            return f"{self.named(native_type.c_name, f'polyglue_read_{native_type.c_name}')}(words, values, {offset})"

        # A callback inside a value belongs to its reader: a caller adopts the owner token of a result, and an implementation retains a reference lent for the call.
        if native_type.callback and native_type.lifetime == "stored":
            token = f"polyglue_token(words, {offset})"
            held = token if owned is True else f"polyglue_retained({token})" if owned is False else f"({token} if {owned} else polyglue_retained({token}))"
            return f"{self.named(native_type.interface, f'polyglue_receive_{native_type.interface}')}({held}, True)"

        # An implementation keeps a retained callback, so it retains its own reference. Any other callback is a lease that ends with the call.
        if native_type.callback and native_type.lifetime == "retained" and owned is False:
            return f"{self.named(native_type.interface, f'polyglue_receive_{native_type.interface}')}(polyglue_retained(polyglue_token(words, {offset})), True)"

        if native_type.interface:
            return f"{self.named(native_type.interface, f'polyglue_receive_{native_type.interface}')}(polyglue_token(words, {offset}), {owned})"

        width, signed = INTEGERS[native_type.c_name]
        return f"polyglue_words.Words.decode_integer(words[{offset}], {width}, {signed})"

    # The package awaits the async operations its classes declare, and an inherited one runs through the class of its own package.
    @staticmethod
    def calls_async(plan: NativePlan) -> bool:
        return any(operation.async_contract for interface in plan.interfaces for operation in (*PythonProfile.class_operations(interface), *interface.statics))

    # The callbacks that values hold, which their reader retains and an implementation transfers.
    @staticmethod
    def stored_callbacks(plan: NativePlan) -> set[str]:
        return {native_type.interface for native_type in plan.named_types if native_type.callback and native_type.lifetime == "stored"}

    # An implementation that receives a retained callback, or reads one inside a value, retains its reference through one helper of the package.
    @staticmethod
    def retains_callbacks(plan: NativePlan) -> bool:
        provided = [operation for interface in plan.interfaces if interface.implementable_in("python") for operation in PythonProfile.operations(interface)]
        return any(argument.type.callback and argument.type.lifetime == "retained" for operation in provided for argument in operation.arguments) or bool(PythonProfile.stored_callbacks(plan))

    # The operations a provider of an interface answers: its own, then those it inherits, nearest base first.
    @staticmethod
    def operations(interface: NativeInterface) -> tuple[NativeOperation, ...]:
        return interface.operations + tuple(operation for ancestor in interface.ancestors for operation in ancestor.operations)

    # The operations a class declares itself. A call-only class over a base Python implements has no inherited calls, so it declares them too.
    @staticmethod
    def class_operations(interface: NativeInterface) -> tuple[NativeOperation, ...]:
        if interface.ancestors and not interface.implementable_in("python") and interface.ancestors[0].implementable_in("python"):
            return PythonProfile.operations(interface)

        return interface.operations

    # An inherited operation keeps the identity of the interface that declares it in its error details.
    @staticmethod
    def operation_label(interface: NativeInterface, operation: NativeOperation) -> str:
        declaring = next(owner for owner in (interface, *interface.ancestors) if operation in owner.operations)
        return f"{declaring.identity}.{operation.logical_name}"

    @staticmethod
    def array_code(element: NativeType) -> str:
        return "I" if element.nominal else ARRAY_CODES[element.c_name]

    # The function that checks one element of a scalar array and returns the number its struct format packs.
    def array_check(self, element: NativeType) -> str:
        if element.nominal:
            return self.named(element.c_name, f"polyglue_write_{element.c_name}")

        if element.boolean:
            return "polyglue_words.Words.encode_bool"

        if element.float_width:
            return f"lambda item: polyglue_words.Words.checked_float(item, {element.float_width})"

        width, signed = INTEGERS[element.c_name]
        return f"lambda item: polyglue_words.Words.checked_integer(item, {width}, {signed})"

    # A scalar array reads back as a tuple. A bool, enum or flags element is checked, because not every native word is one of its values.
    def array_read(self, element: NativeType, data: str) -> str:
        code = PythonProfile.array_code(element)

        if element.nominal:
            return f'polyglue_words.Words.decode_array({data}, "{code}", {self.named(element.c_name, f"polyglue_read_{element.c_name}")})'

        if element.boolean:
            return f'polyglue_words.Words.decode_array({data}, "{code}", polyglue_words.Words.decode_bool)'

        return f'polyglue_words.Words.decode_array({data}, "{code}")'

    # The statements that write one packed element at word offset 0 of its own words, and the expression that reads it back.
    def element_codec(self, native_type: NativeType) -> tuple[str, str, int, tuple[int, ...]]:
        key = native_type.record_element or native_type.set_key
        assert key is not None

        # A packed value that holds references lends or transfers them, and borrows or adopts them, as the call that carries it does.
        mode, owned = "dynamic" if PythonProfile.exchanges(native_type) else "transfer", PythonProfile.adopted(native_type)

        if native_type.map_value is None:
            slots = tuple(self.layout.element_slots(key)) if native_type.record_element is not None else tuple(self.layout.entry_slots(native_type))
            width = self.layout.width(key) if native_type.record_element is not None else self.layout.entry_width(native_type)
            return self.encode(key, "item", "0", mode), self.decode(key, "0", owned), width, slots

        offset = self.layout.width(key)
        write = "\n".join((self.encode(key, "item[0]", "0"), self.encode(native_type.map_value, "item[1]", str(offset), mode)))
        read = f"({self.decode(key, '0')}, {self.decode(native_type.map_value, str(offset), owned)})"
        return write, read, self.layout.entry_width(native_type), tuple(self.layout.entry_slots(native_type))
