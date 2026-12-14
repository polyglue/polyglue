import keyword
from collections.abc import Mapping

from jinja2 import Environment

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
TEMPORAL_HINTS = {"date": "datetime.date", "timestamp": "polyglue_timestamp.PolyGlueTimestamp", "duration": "polyglue_duration.PolyGlueDuration"}
INTEGERS = {f"{prefix}int{width}_t": (width, signed) for prefix, signed in (("", True), ("u", False)) for width in (8, 16, 32, 64)}
FLOATS = {"float": 32, "double": 64}
# The struct format of each scalar array element in native byte order. A bool is one byte and an enum or flags value a 32-bit word.
ARRAY_CODES = {"int8_t": "b", "uint8_t": "B", "int16_t": "h", "uint16_t": "H", "int32_t": "i", "uint32_t": "I", "int64_t": "q", "uint64_t": "Q", "float": "f", "double": "d", "bool": "B"}
# The members every generated proxy has, so an operation cannot take one of these names.
RESERVED_MEMBERS = frozenset({"polyglue_owned", "polyglue_release", "polyglue_service", "polyglue_stored_token", "polyglue_token", "release"})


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
        self.members = plan.enum_member_names
        self.layout = PackedListLayout(self.glue, span, "PYTHON")
        self.contract = contract_words(plan)
        self.check_plan(plan)

    # The declarations this package and its dependencies define, by C name, each with the package that defines it.
    def declarations(self) -> dict[str, str]:
        plan = self.plan
        own = [record.type.c_name for record in plan.records] + [definition.type.c_name for definition in plan.enums] + [interface.c_name for interface in plan.interfaces]
        return self.owners | dict.fromkeys(own, self.package)

    # The packages of the dependencies, each with the name this package imports it as.
    def imported_packages(self) -> list[tuple[str, str]]:
        return [(package, PythonProfile.alias(package)) for package in sorted(set(self.owners.values()))]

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
            self.check_name(alias.cpp_name)

        for constant in plan.constants:
            self.check_name(constant.cpp_name)
            self.check_value(constant.type)

        for record in plan.records:
            self.check_name(record.type.cpp_name)

            for field in record.fields:
                if field.type.c_name != "void":
                    self.check_value(field.type)

                if not record.type.variant:
                    self.check_name(field.cpp_name)

            for case in record.fields if record.type.variant else ():
                self.check_generated(PythonProfile.case_name(record.type, case.cpp_name), names)

        for definition in plan.enums:
            self.check_name(definition.type.cpp_name)

            for member in definition.members:
                self.check_name(member.cpp_name)

        for interface in plan.interfaces:
            self.check_interface(interface, names)

    def check_interface(self, interface: NativeInterface, names: set[str]) -> None:
        self.check_name(interface.cpp_name)

        if interface.implementable_in("python"):
            self.check_generated(f"{interface.cpp_name}Proxy", names)

        # A Python class that implements a derived interface also implements its bases, so every base must be one Python may implement.
        if interface.implementable_in("python") and any(not ancestor.implementable_in("python") for ancestor in interface.ancestors):
            raise self.unsupported(f"Python can implement {interface.cpp_name} only when it can also implement every interface it inherits")

        for operation in (*interface.operations, *interface.statics):
            self.check_name(operation.cpp_name)

            if operation.cpp_name in RESERVED_MEMBERS:
                raise SemanticError("PYTHON_NAME_COLLISION", f"{interface.cpp_name}.{operation.cpp_name} collides with a member of the generated Python proxy. Rename it with @python.name", self.span)

            element = operation.result.stream_element

            # A stream item is copied out of its event before the event is cleared, and a Python implementation would need a stream producer.
            if element is not None and (element.captures_providers or element.buffer):
                raise self.unsupported(f"Python streams of interface references or buffers, as {interface.cpp_name}.{operation.cpp_name} returns, are not implemented yet")

            if element is not None and interface.callback:
                raise self.unsupported(f"Python callbacks that return a stream are not implemented yet: {interface.cpp_name}")

            self.check_buffers(interface, operation)

            for argument in operation.arguments:
                self.check_name(argument.cpp_name)
                self.check_value(argument.type, direct=True)

            if operation.result.c_name != "void":
                self.check_value(operation.result, direct=True)

    # Python lends buffers to native implementations in synchronous calls and receives a DataRef they return. A Python implementation would receive a view that must be revoked when its call returns, which is not implemented.
    def check_buffers(self, interface: NativeInterface, operation: NativeOperation) -> None:
        types = (operation.result, *(argument.type for argument in operation.arguments))

        if not any(item.buffer or item.captures_buffers for item in types):
            return

        name = f"{interface.cpp_name}.{operation.cpp_name}"

        if interface.implementable_in("python") and operation in interface.operations:
            raise self.unsupported(f"Python cannot implement {name}, because receiving a buffer in Python is not implemented. Mark the interface with the language that implements it")

        if operation.async_contract:
            raise self.unsupported(f"Python passes buffers only in synchronous operations, and {name} is async")

        if any(item.captures_buffers and not item.buffer for item in types):
            raise self.unsupported(f"Python passes a buffer only directly, and {name} nests one in another value")

    def check_generated(self, name: str, names: set[str]) -> None:
        if name in names:
            raise SemanticError("PYTHON_NAME_COLLISION", f"The generated Python name {name} collides with a declaration of the module", self.span)

    def check_name(self, name: str) -> None:
        if keyword.iskeyword(name):
            raise SemanticError("PYTHON_NAME_COLLISION", f"{name} is a Python keyword. Rename it with @python.name", self.span)

    # A packed list, set or map crosses as one byte value. A list of interface references crosses as a whole synchronous argument or result, whose glue retains or releases each element, and any other packed value that holds references is not implemented yet.
    def check_value(self, native_type: NativeType, direct: bool = False) -> None:
        for item in PythonProfile.nested_types(native_type):
            parts = [part for part in (item.record_element, item.set_key, item.map_value) if part is not None]
            whole = direct and item is native_type and item.record_element is not None and item.record_element.interface is not None

            if not whole and any(part.captures_providers for part in parts):
                raise self.unsupported("Python passes a list of interface references only as a whole synchronous argument or result, and other lists, sets and maps of values that hold references are not implemented yet")

    def unsupported(self, message: str) -> SemanticError:
        return SemanticError("NATIVE_UNSUPPORTED", message, self.span)

    # Python implements an async operation, so the package runs its coroutines through the async job support.
    @staticmethod
    def provides_async(plan: NativePlan) -> bool:
        return any(interface.implementable_in("python") and interface.has_async for interface in plan.interfaces)

    # The stream types a Python implementation returns, which each get an offer function that hands one item to the native stream.
    @staticmethod
    def produced_streams(plan: NativePlan) -> set[str]:
        return {operation.result.stream for interface in plan.interfaces if interface.implementable_in("python") and not interface.callback for operation in interface.operations if operation.result.stream_element is not None}

    # An implementation runs its coroutines and the pumps of the streams it returns on the event loop that was running when it was set.
    @staticmethod
    def uses_loop(interface: NativeInterface) -> bool:
        return interface.has_async or any(operation.result.stream_element is not None for operation in interface.operations)

    # The declared CancellationToken argument of an async operation, which the call links to its own source, so either one cancels it.
    @staticmethod
    def declared_token(operation: NativeOperation) -> str | None:
        return next((argument.cpp_name for argument in operation.arguments if argument.type.cancellation), None)

    # The modules the type hints of the package name: collections.abc, datetime, uuid and the support wrappers of an instant and a duration.
    @staticmethod
    def hint_modules(plan: NativePlan) -> set[str]:
        types = [field.type for record in plan.records for field in record.fields]
        types.extend(item for interface in plan.interfaces for operation in (*interface.operations, *interface.statics) for item in (operation.result, *(argument.type for argument in operation.arguments)))
        nested = [item for native_type in types for item in PythonProfile.nested_types(native_type)]
        modules = {native_type.temporal for native_type in nested if native_type.temporal}
        modules |= {"uuid"} if any(native_type.uuid for native_type in nested) else set()
        modules |= {"result"} if any(native_type.result_arguments for native_type in nested) else set()
        modules |= {"cancellation"} if any(native_type.cancellation for native_type in nested) else set()
        modules |= {"stream"} if plan.streams else set()
        modules |= {"data"} if any(native_type.buffer for native_type in nested) else set()
        modules |= {"collections"} if any(interface.callback for interface in plan.interfaces) or PythonProfile.produced_streams(plan) else set()
        return modules | ({"collections"} if any(PythonProfile.collection(native_type) for native_type in nested) else set())

    # A type and every type it holds as an optional payload, a collection element, a key or a value.
    @staticmethod
    def nested_types(native_type: NativeType) -> list[NativeType]:
        inner = [item for item in (native_type.optional_payload, native_type.stream_element, *native_type.result_arguments, native_type.record_element, native_type.array_element, native_type.list_element, native_type.set_key, native_type.map_value) if item is not None]
        return [native_type, *(nested for item in inner for nested in PythonProfile.nested_types(item))]

    @staticmethod
    def collection(native_type: NativeType) -> bool:
        return any(item is not None for item in (native_type.record_element, native_type.array_element, native_type.list_element, native_type.set_key))

    # The Python literal of a declared default or constant.
    def default(self, field: NativeField) -> str:
        return python_default(field, self.members)

    # A dataclass cannot put a field without a default after one with a default, so a record with defaults takes its fields by keyword.
    @staticmethod
    def keyword_only(record: NativeRecord) -> bool:
        return any(field.default is not None for field in record.fields)

    @staticmethod
    def case_name(variant: NativeType, case: str) -> str:
        return variant.cpp_name + NAME_WORDS.resolve(case, "PascalCase")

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
        if native_type.stream_element is None:
            return self.type_hint(native_type)

        return self.quoted(native_type, f"collections.abc.AsyncIterable[{self.bare_hint(native_type.stream_element)}]")

    # A hint that names a generated type is quoted, so a type declared later in the module resolves.
    @staticmethod
    def quoted(native_type: NativeType, hint: str) -> str:
        named = any(item.interface or item.record or item.nominal for item in PythonProfile.nested_types(native_type))
        return f'"{hint}"' if named else hint

    def bare_hint(self, native_type: NativeType) -> str:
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
            return f"collections.abc.Sequence[{self.bare_hint(element)}]"

        if native_type.map_value is not None:
            return f"collections.abc.Mapping[{self.bare_hint(native_type.set_key)}, {self.bare_hint(native_type.map_value)}]"

        if native_type.set_key is not None:
            return f"collections.abc.Set[{self.bare_hint(native_type.set_key)}]"

        if native_type.boolean:
            return "bool"

        if native_type.float_width:
            return "float"

        if native_type.value_kind == "POLYGLUE_VALUE_UTF8":
            return "str"

        if native_type.value_kind == "POLYGLUE_VALUE_BYTES":
            return "bytes"

        # A view borrows the storage of a PolyGlueData the caller owns for the call, and a DataRef owns shared native bytes.
        if native_type.buffer:
            return "polyglue_data.PolyGlueData"

        if native_type.interface or native_type.record or native_type.nominal:
            return self.named(native_type.interface or native_type.c_name, native_type.cpp_name)

        if native_type.temporal:
            return TEMPORAL_HINTS[native_type.temporal]

        if native_type.cancellation:
            return "polyglue_cancellation_token.CancellationToken"

        if native_type.uuid:
            return "uuid.UUID"

        return "int"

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

    def record_fields(self, record: object) -> list[tuple[object, int]]:
        return self.layout.fields(record.fields)

    # The Python statement that writes one value at a word offset. Text and bytes go to the byte slot of the same index. A caller lends the references it writes, an implementation transfers them, and a record codec decides at run time through its transfer argument.
    def encode(self, native_type: NativeType, value: str, offset: str, mode: str = "lend") -> str:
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

        if (native_type.record_element is not None or native_type.set_key is not None) and native_type.captures_providers:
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
            return f"words[{offset} : {offset} + 4] = polyglue_stream_producer.StreamProducer.produce(loop, {value}, polyglue_offer_{native_type.stream})"

        if native_type.cancellation:
            return f"words[{offset} : {offset} + 4] = polyglue_cancellation_token.CancellationToken.lend({value})"

        if native_type.buffer:
            return f"words[{offset} : {offset} + 4] = polyglue_data.PolyGlueData.lend({value})"

        if native_type.record and native_type.captures_providers:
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

    # The Python expression that reads one value at a word offset. A received reference is owned by a caller and borrowed by an implementation, and a record codec decides at run time through its owned argument.
    def decode(self, native_type: NativeType, offset: str, owned: bool | str = True) -> str:
        if native_type.stream_element is not None:
            return f"polyglue_stream.PolyGlueStream(polyglue_token(words, {offset}), polyglue_take_{native_type.stream})"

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

        if (native_type.record_element is not None or native_type.set_key is not None) and native_type.captures_providers:
            return f"polyglue_read_{native_type.c_name}(values[{offset}], {owned})"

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

        # Python only calls operations with buffers, so a DataRef it receives is an owner token native code transferred to it.
        if native_type.data_ref:
            return f"polyglue_data.PolyGlueData(polyglue_token(words, {offset}), True)"

        # A Python implementation borrows the token native code lends for the call, and retain() keeps it.
        if native_type.cancellation:
            return f"polyglue_cancellation_token.CancellationToken(polyglue_token(words, {offset}), False)"

        if native_type.record and native_type.captures_providers:
            return f"{self.named(native_type.c_name, f'polyglue_read_{native_type.c_name}')}(words, values, {offset}, {owned})"

        if native_type.record:
            return f"{self.named(native_type.c_name, f'polyglue_read_{native_type.c_name}')}(words, values, {offset})"

        # An implementation keeps a retained callback, so it retains its own reference. Any other callback is a lease that ends with the call.
        if native_type.callback and native_type.lifetime == "retained" and owned is False:
            return f"{self.named(native_type.interface, f'polyglue_receive_{native_type.interface}')}(polyglue_retained(polyglue_token(words, {offset})), True)"

        if native_type.interface:
            return f"{self.named(native_type.interface, f'polyglue_receive_{native_type.interface}')}(polyglue_token(words, {offset}), {owned})"

        width, signed = INTEGERS[native_type.c_name]
        return f"polyglue_words.Words.decode_integer(words[{offset}], {width}, {signed})"

    # An implementation that receives a retained callback retains its reference through one helper of the package.
    @staticmethod
    def retains_callbacks(plan: NativePlan) -> bool:
        provided = [operation for interface in plan.interfaces if interface.implementable_in("python") for operation in interface.operations]
        return any(argument.type.callback and argument.type.lifetime == "retained" for operation in provided for argument in operation.arguments)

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

    # The interfaces of the module that derive from an interface, deepest first, so a received reference becomes the most derived proxy its provider advertises.
    @staticmethod
    def derived(plan: NativePlan, interface: NativeInterface) -> list[NativeInterface]:
        derived = [other for other in plan.interfaces if any(ancestor.c_name == interface.c_name for ancestor in other.ancestors)]
        return sorted(derived, key=lambda other: (-len(other.ancestors), other.cpp_name))

    # The derived interfaces Python implements, so a Python object passed as a base binds as the most derived interface it implements and every operation reaches the other language.
    @staticmethod
    def bound(plan: NativePlan, interface: NativeInterface) -> list[NativeInterface]:
        return [other for other in PythonProfile.derived(plan, interface) if other.implementable_in("python")]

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
        items = f'polyglue_words.Words.decode_array({data}, "{PythonProfile.array_code(element)}")'

        if element.nominal:
            return f"tuple({self.named(element.c_name, f'polyglue_read_{element.c_name}')}(item) for item in {items})"

        if element.boolean:
            return f"tuple(polyglue_words.Words.decode_bool(item) for item in {items})"

        return items

    # The statements that write one packed element at word offset 0 of its own words, and the expression that reads it back.
    def element_codec(self, native_type: NativeType) -> tuple[str, str, int, tuple[int, ...]]:
        key = native_type.record_element or native_type.set_key
        assert key is not None

        if native_type.map_value is None:
            slots = tuple(self.layout.element_slots(key)) if native_type.record_element is not None else tuple(self.layout.entry_slots(native_type))
            width = self.layout.width(key) if native_type.record_element is not None else self.layout.entry_width(native_type)
            mode, owned = ("dynamic", "owned") if native_type.captures_providers else ("transfer", True)
            return self.encode(key, "item", "0", mode), self.decode(key, "0", owned), width, slots

        offset = self.layout.width(key)
        write = "\n".join((self.encode(key, "item[0]", "0"), self.encode(native_type.map_value, "item[1]", str(offset))))
        read = f"({self.decode(key, '0')}, {self.decode(native_type.map_value, str(offset))})"
        return write, read, self.layout.entry_width(native_type), tuple(self.layout.entry_slots(native_type))
