import json
import math
import struct
from collections.abc import Mapping
from ctypes import c_float
from datetime import date

from jinja2 import Environment

from polyglue.collection_value import CollectionValue, SourceValue
from polyglue.csharp_file import SUPPORT, SUPPORT_INTERNAL, CsharpFile
from polyglue.csharp_names import CsharpNames
from polyglue.instance_naming import InstanceNaming
from polyglue.native_field import NativeField
from polyglue.native_interface import NativeInterface
from polyglue.native_operation import NativeOperation
from polyglue.native_plan import NativePlan
from polyglue.native_record import NativeRecord
from polyglue.native_type import NativeType
from polyglue.output_files import add_output_file
from polyglue.semantic_error import SemanticError
from polyglue.source_span import SourceSpan
from polyglue.temporal_literal import EPOCH

# The names of .NET for the dates and times of the IDL.
TEMPORAL_TYPES = {"date": "DateOnly", "time": "TimeOnly", "timestamp": "DateTimeOffset", "duration": "TimeSpan"}
# The ticks of 100 nanoseconds from the year 1 to 1970-01-01T00:00:00Z.
EPOCH_TICKS = 621_355_968_000_000_000
INTEGER_BITS = {"sbyte": 8, "short": 16, "int": 32, "long": 64}
INTEGERS = {"int8_t": "sbyte", "uint8_t": "byte", "int16_t": "short", "uint16_t": "ushort", "int32_t": "int", "uint32_t": "uint", "int64_t": "long", "uint64_t": "ulong"}
SUFFIXES = {"uint": "U", "long": "L", "ulong": "UL"}
# The functions of the reader for the numbers, which have the names of BinaryReader.
NUMBER_READS = {"sbyte": "SByte", "byte": "Byte", "short": "Int16", "ushort": "UInt16", "int": "Int32", "uint": "UInt32", "long": "Int64", "ulong": "UInt64", "float": "Single", "double": "Double", "bool": "Boolean"}
# What the reader and the writer of the support already name a function after.
WIRE_NAMES = {*NUMBER_READS.values(), *TEMPORAL_TYPES.values(), "Array", "Bytes", "Data", "Enum", "Guid", "List", "Map", "Nothing", "Nullable", "Object", "Optional", "Result", "Set", "Stream", "String", "Token", "View", "WeakRef"}
# The members every class already has.
CLASS_MEMBERS = {"Dispose", "Equals", "Finalize", "GetHashCode", "GetType", "MemberwiseClone", "ToString"}
# The members the compiler adds to every record or does not allow in one.
RECORD_MEMBERS = {"Clone", "Deconstruct", "EqualityContract", "PrintMembers"}
COLLECTIONS = "System.Collections.Generic"
# The most arguments HashCode.Combine takes.
HASH_ARGUMENTS = 8


# C# reaches a module through the wire bridge, which passes the values of a call as one block of bytes. Each file holds one type, in the namespace of the module, and what converts or calls it, in the internal namespace.
class CsharpProfile:
    def __init__(self, plan: NativePlan, span: SourceSpan, *, namespace: str | None = None, imports: "Mapping[tuple[str, ...], CsharpProfile] | None" = None) -> None:
        self.span = span
        self.name = CsharpNames.pascal(plan.words, plan.module)
        self.namespace = namespace or ".".join(plan.words.resolve(part, "PascalCase") for part in plan.module)
        self.internal = f"{self.namespace}.Internal"
        self.source = plan
        self.aliases = InstanceNaming.alias_names(plan, "C#", span)
        self.plan = InstanceNaming.plan(plan, self.aliases)
        self.modules = {plan.module: self} | {module: owner for profile in (imports or {}).values() for module, owner in profile.modules.items()}
        # The external types whose C# mapping names a type of the app and its adapter, which the public API uses in place of the representation.
        self.adapters = {identity: mapping for profile in self.modules.values() for identity, mapping in profile.source.adapters.items()}
        # The module that declares each type and the name it has there.
        self.owners = {c_name: (profile, name) for profile in reversed(self.modules.values()) for c_name, name in profile.names().items()}
        self.own = frozenset(self.names().values())
        self.imported = frozenset(name for profile, name in self.owners.values() if profile is not self)
        self.outdated = frozenset(name for c_name, (profile, name) in self.owners.items() if (note := profile.source.notes.get(c_name)) is not None and note.deprecated is not None)
        self.enum_members = self.plan.enum_member_names
        self.check_adapters()
        self.check_namespace()
        self.check_names()

    # The C# name of every type the module declares, by its C name.
    def names(self) -> dict[str, str]:
        types = [record.type for record in self.plan.records] + [definition.type for definition in self.plan.enums]
        return {native_type.c_name: native_type.cpp_name for native_type in types} | {interface.c_name: interface.cpp_name for interface in self.plan.interfaces}

    @property
    def constants(self) -> str:
        return f"{self.name}Constants"

    # A mapping has nothing to import, because generated code names the types of the app in full.
    def check_adapters(self) -> None:
        for identity, mapping in self.source.adapters.items():
            assert mapping.adapter is not None and mapping.type is not None

            if mapping.references or mapping.adapter.references or "::" in mapping.type or "::" in mapping.adapter.type:
                raise SemanticError("CSHARP_EXTERNAL_TYPE", f"The csharp mapping of external type {'.'.join(identity)} must give its type and adapter as full dotted C# names, without imports", self.span)

    # A name of the module that C# cannot use, with the way to rename it.
    def collision(self, message: str, name: str) -> SemanticError:
        return SemanticError("CSHARP_NAME_COLLISION", f"{message}. Rename it with @csharp.name", self.plan.place(name, self.span))

    def check_namespace(self) -> None:
        if any(profile.namespace == self.namespace for profile in self.modules.values() if profile is not self):
            raise SemanticError("CSHARP_NAME_COLLISION", f"Module {'.'.join(self.plan.module)} uses the C# namespace {self.namespace} of a module it imports. Set targets.csharp.namespace to another namespace", self.span)

    def check_names(self) -> None:
        # A type named like its namespace hides one of them from code that imports the namespace.
        segments = {*self.namespace.split("."), "Internal"}
        declared = list(self.names().values()) + ([self.constants] if self.plan.constants else [])

        for name in declared:
            if name in segments:
                raise self.collision(f"C# type name {name} matches a segment of the namespace {self.internal}, which targets.csharp.namespace can change", name)

            if declared.count(name) > 1:
                raise self.collision(f"C# type name {name} collides with another generated type", name)

        for record in self.plan.records:
            self.check_record(record)

        for interface in self.plan.interfaces:
            self.check_interface(interface)

    def check_record(self, record: NativeRecord) -> None:
        # A case cannot have the name of the property that holds its value.
        reserved = {"Value"} if any(self.carries(case) for case in record.fields if record.type.variant) else set()

        for field in record.fields:
            name = self.case_name(field) if record.type.variant else field.cpp_name

            if name in {record.type.cpp_name, *CLASS_MEMBERS, *RECORD_MEMBERS, *reserved}:
                raise self.collision(f"C# member {record.type.cpp_name}.{name} collides with its record or an object member", f"{record.type.cpp_name}.{field.cpp_name}")

    def check_interface(self, interface: NativeInterface) -> None:
        # The reference to an interface that C# only calls can be disposed, and an implementation written in C# has nothing to dispose.
        if self.provided(interface) and any(not self.provided(ancestor) for ancestor in interface.ancestors):
            raise SemanticError("NATIVE_UNSUPPORTED", f"C# can implement {interface.cpp_name} only when it can also implement every interface it inherits", self.plan.place(interface.cpp_name, self.span))

        # Only a static class cannot have a member with its own name.
        reserved = CLASS_MEMBERS | ({interface.cpp_name} if interface.pure_static else set())

        for constant in interface.constants:
            if constant.cpp_name in reserved:
                raise self.collision(f"C# constant {interface.cpp_name}.{constant.cpp_name} collides with its type or a member of it", f"{interface.cpp_name}.{constant.cpp_name}")

        for operation in (*interface.operations, *interface.statics):
            if operation.cpp_name in reserved and not interface.callback:
                raise self.collision(f"C# method {interface.cpp_name}.{operation.cpp_name} collides with its type or an object member", f"{interface.cpp_name}.{operation.cpp_name}")

        self.check_overloads(interface, (*interface.operations, *(operation for ancestor in interface.ancestors for operation in ancestor.operations)))
        self.check_overloads(interface, interface.statics)

    def check_overloads(self, interface: NativeInterface, operations: tuple[NativeOperation, ...]) -> None:
        signatures = [self.erased(operation) for operation in operations]

        for signature in signatures:
            if signatures.count(signature) > 1:
                raise self.collision(f"C# overloads of {interface.cpp_name}.{signature[0]} have the same parameter types", f"{interface.cpp_name}.{signature[0]}")

    # What .NET tells methods apart by. It ignores the nullable annotation of a class, so string and optional<string> are one type.
    def erased(self, operation: NativeOperation) -> tuple[object, ...]:
        file = CsharpFile("", frozenset(), frozenset(), frozenset(), frozenset(), frozenset())
        return (operation.cpp_name, *(self.type(argument.type, file, erased=True) for argument in operation.arguments), operation.asynchronous)

    # Whether C# code can implement the interface.
    @staticmethod
    def provided(interface: NativeInterface) -> bool:
        return interface.implementable_in("csharp")

    # The helpers a template calls on the profile.
    type_name = staticmethod(CsharpNames.type_name)
    escape = staticmethod(CsharpNames.escape)
    full = staticmethod(CsharpNames.full)

    @staticmethod
    def carries(case: NativeField) -> bool:
        return case.type.c_name != "void"

    def case_name(self, case: NativeField) -> str:
        return self.plan.words.resolve(case.cpp_name, "PascalCase")

    def parameter(self, field: NativeField) -> str:
        return CsharpNames.escape(self.plan.words.resolve(field.cpp_name, "camelCase"))

    # Every operation an object of the interface has, in the order of the wire bridge.
    @staticmethod
    def operations(interface: NativeInterface) -> tuple[NativeOperation, ...]:
        return (*(operation for ancestor in reversed(interface.ancestors) for operation in ancestor.operations), *interface.operations)

    def render(self, environment: Environment) -> dict[str, bytes]:
        files: dict[str, bytes] = {}

        # Writes one file. The type is in the namespace of the module, and what converts it is in the internal one, which an app never imports.
        def add(name: str, template: str, bridges: tuple[str, ...] = (), *, nearer: frozenset[str] = frozenset(), members: frozenset[str] = frozenset(), **context: object) -> None:
            file = CsharpFile(self.namespace, self.own, self.imported, nearer, members, self.outdated)
            code = [environment.get_template(f"csharp/{bridge}.cs.jinja").render(profile=self, file=file.section(self.internal, self.helpers, members), **context) for bridge in bridges]
            public = environment.get_template(f"csharp/{template}.cs.jinja").render(profile=self, file=file, **context) if template else ""
            sections = [(space, body) for space, body in ((self.namespace, public), (self.internal, "\n".join(code))) if body]
            text = environment.get_template("csharp/file.cs.jinja").render(file=file, sections=sections, inside=bool(bridges))
            add_output_file(files, f"csharp/{'' if template else 'Internal/'}{self.plan.files.stem(name)}.cs", text, self.span)

        for definition in self.plan.enums:
            add(definition.type.cpp_name, "enum", definition=definition)

        for record in self.plan.records:
            cases = frozenset(self.case_name(field) for field in record.fields if record.type.variant)
            members = frozenset(field.cpp_name for field in record.fields) - cases
            template = "variant" if record.type.variant else "record"
            add(record.type.cpp_name, template, (f"internal/{template}",), record=record, nearer=cases, members=members)

        for interface in self.plan.interfaces:
            if interface.callback:
                add(interface.cpp_name, "callback", ("internal/callback",), interface=interface)
                continue

            members = frozenset(item.cpp_name for item in (*self.operations(interface), *interface.statics, *interface.constants))
            # A group of constants has nothing to call.
            bridges = (*(() if interface.constant_group else ("internal/proxy",)), *(("internal/host",) if self.provided(interface) else ()))
            add(interface.cpp_name, "interface", bridges, interface=interface, members=members)

        if self.plan.constants:
            add(self.constants, "constants", members=frozenset(constant.cpp_name for constant in self.plan.constants))

        # The module that describes an external type converts it for every module that uses it. The type is a class of the app, so it has no file here.
        externals = [(identity, item) for identity, item in self.source.cpp_representations.items() if identity in self.source.adapters]
        add(f"{self.name}Module", "", ("internal/module",), externals=externals)

        return files

    # The classes of the internal namespace, which come before the types of the module there.
    @property
    def helpers(self) -> frozenset[str]:
        names = {f"{name}{suffix}" for name in (*self.own, *(self.adapted_name(identity) for identity in self.source.adapters)) for suffix in ("Bridge", "Proxy", "Host")}
        return frozenset({*names, f"{self.name}Module"})

    def helper(self, file: CsharpFile, item: NativeType | NativeInterface, suffix: str) -> str:
        profile, name = self.owners[item.interface if isinstance(item, NativeType) and item.interface else item.c_name]
        return f"{name}{suffix}" if file.namespace == profile.internal else file.known(profile.internal, f"{name}{suffix}") if profile is self else file.declared(profile.internal, f"{name}{suffix}")

    def named(self, item: NativeType | NativeInterface, file: CsharpFile, *, expression: bool = False) -> str:
        profile, name = self.owners[item.interface if isinstance(item, NativeType) and item.interface else item.c_name]
        return file.declared(profile.namespace, name, expression=expression)

    # The erased form has no nullable annotation on a class.
    def type(self, native_type: NativeType, file: CsharpFile, *, erased: bool = False) -> str:
        def inner(item: NativeType) -> str:
            return self.type(item, file, erased=erased)

        if native_type.external in self.adapters:
            host = self.adapters[native_type.external].type
            assert host is not None
            return CsharpNames.full(host)

        if native_type.optional_payload is not None:
            payload = native_type.optional_payload
            return inner(payload) if erased and not self.value_type(payload) else f"{inner(payload)}?"

        if native_type.array_element is not None:
            return f"{inner(native_type.array_element)}[]"

        if native_type.result_arguments:
            success, failure = native_type.result_arguments
            return f"{file.known(SUPPORT, 'PolyGlueResult')}<{file.known('System', 'ValueTuple') if success.c_name == 'void' else inner(success)}, {inner(failure)}>"

        if element := native_type.list_element or native_type.record_element:
            return f"{file.known(COLLECTIONS, 'IReadOnlyList')}<{inner(element)}>"

        if native_type.set_key is not None:
            key = inner(native_type.set_key)
            return f"{file.known(COLLECTIONS, 'IReadOnlySet')}<{key}>" if native_type.map_value is None else f"{file.known(COLLECTIONS, 'IReadOnlyDictionary')}<{key}, {inner(native_type.map_value)}>"

        if native_type.stream_element is not None:
            return f"{file.known(COLLECTIONS, 'IAsyncEnumerable')}<{inner(native_type.stream_element)}>"

        if native_type.buffer:
            return file.known(SUPPORT, "PolyGlueData")

        if native_type.weak_target is not None:
            return f"{file.known(SUPPORT, 'PolyGlueWeakRef')}<{inner(native_type.weak_target)}>"

        if native_type.value_kind:
            return "string" if native_type.value_kind == "POLYGLUE_VALUE_UTF8" else "byte[]"

        if native_type.temporal or native_type.uuid:
            return file.known("System", TEMPORAL_TYPES[native_type.temporal] if native_type.temporal else "Guid")

        return self.number(native_type) or self.named(native_type, file)

    @staticmethod
    def number(native_type: NativeType) -> str:
        if native_type.boolean:
            return "bool"

        if native_type.float_width:
            return "float" if native_type.float_width == 32 else "double"

        return "void" if native_type.c_name == "void" else INTEGERS.get(native_type.c_name, "")

    # A struct or an enum of .NET, whose optional form is a type of its own. The descriptor of an external type does not say what the type of the app is, so overloads that only its class form would make equal are rejected.
    def value_type(self, native_type: NativeType) -> bool:
        return native_type.external not in self.adapters and bool(self.number(native_type) or native_type.nominal or native_type.temporal or native_type.uuid)

    def result_type(self, operation: NativeOperation, file: CsharpFile) -> str:
        if not operation.asynchronous:
            return self.type(operation.result, file)

        task = file.known("System.Threading.Tasks", "Task")
        return task if operation.result.c_name == "void" else f"{task}<{self.type(operation.result, file)}>"

    # The parameter of an async operation that cancels it. A parameter of the operation that already has the usual name keeps it.
    @staticmethod
    def token(operation: NativeOperation) -> str:
        return CsharpProfile.free("cancellationToken", operation)

    @staticmethod
    def free(name: str, operation: NativeOperation) -> str:
        while any(argument.cpp_name == name for argument in operation.arguments):
            name += "Value"

        return name

    def parameters(self, operation: NativeOperation, file: CsharpFile) -> str:
        parameters = [f"{self.type(argument.type, file)} {CsharpNames.escape(argument.cpp_name)}" for argument in operation.arguments]

        if operation.asynchronous:
            parameters.append(f"{file.known('System.Threading', 'CancellationToken')} {self.token(operation)} = default")

        return ", ".join(parameters)

    # The names of the parameters, which a call or a lambda passes on.
    def arguments(self, operation: NativeOperation) -> str:
        return ", ".join((*(CsharpNames.escape(argument.cpp_name) for argument in operation.arguments), *((self.token(operation),) if operation.asynchronous else ())))

    def lambda_parameters(self, operation: NativeOperation) -> str:
        arguments = self.arguments(operation)
        return arguments if arguments and "," not in arguments else f"({arguments})"

    # The arguments of a call into the wire bridge: the name of the function, what writes the arguments, what reads the result and the token of an async call.
    def call(self, operation: NativeOperation, function: str, file: CsharpFile) -> str:
        writer, reader = self.free("writer", operation), self.free("reader", operation)
        writes = [self.write(argument.type, CsharpNames.escape(argument.cpp_name), file, writer) for argument in operation.arguments]
        write = "null" if not writes else f"{writer} => {writes[0]}" if len(writes) == 1 else f"{writer} => {{ {' '.join(f'{item};' for item in writes)} }}"
        read = () if operation.result.c_name == "void" else (f"{reader} => {self.read(operation.result, file, reader)}",)
        return ", ".join((f'"{function}"', write, *read, *((self.token(operation),) if operation.asynchronous else ())))

    # Runs a method of a C# object and answers with its result.
    def answer(self, operation: NativeOperation, target: str, file: CsharpFile) -> str:
        arguments = [self.read(argument.type, file) for argument in operation.arguments]
        called = f"{target}({', '.join((*arguments, *(('request.Cancellation()',) if operation.asynchronous else ())))})"
        write = f", (writer, value) => {self.write(operation.result, 'value', file)}"

        if operation.asynchronous:
            return f"request.Follow({called}{'' if operation.result.c_name == 'void' else write})"

        return called if operation.result.c_name == "void" else f"request.Return({called}{write})"

    # The name of an external type that the app converts, and nothing for any other type.
    def adapted(self, native_type: NativeType) -> str:
        return self.adapted_name(native_type.external) if native_type.external in self.adapters else ""

    def adapted_name(self, identity: tuple[str, ...]) -> str:
        return CsharpNames.pascal(self.plan.words, identity[-1:])

    # The expression that reads a value of a type.
    def read(self, native_type: NativeType, file: CsharpFile, reader: str = "reader") -> str:
        def item(inner: NativeType) -> str:
            return self.read_item(inner, file, reader)

        if external := self.adapted(native_type):
            return self.extended("Read", self.modules[native_type.external[:-1]], external, file, reader)

        if native_type.optional_payload is not None:
            payload = native_type.optional_payload

            # Only the compiler knows whether the type of the app is a class or a struct.
            if self.adapted(payload):
                return f"{reader}.ReadBoolean() ? ({self.type(payload, file)}?){self.read(payload, file, reader)} : null"

            return f"{reader}.{'ReadNullable' if self.value_type(payload) else 'ReadOptional'}({item(payload)})"

        if native_type.array_element is not None:
            return f"{reader}.ReadArray<{self.type(native_type.array_element, file)}>()"

        if native_type.result_arguments:
            success, failure = native_type.result_arguments
            return f"{reader}.ReadResult({item(success)}, {item(failure)})"

        if element := native_type.list_element or native_type.record_element:
            return f"{reader}.ReadList({item(element)})"

        if native_type.set_key is not None:
            return f"{reader}.ReadSet({item(native_type.set_key)})" if native_type.map_value is None else f"{reader}.ReadMap({item(native_type.set_key)}, {item(native_type.map_value)})"

        if native_type.stream_element is not None:
            return f"{reader}.ReadStream(reader => {self.read(native_type.stream_element, file)})"

        if native_type.buffer:
            return f"{reader}.ReadData()" if native_type.data_ref else f"{reader}.ReadView({'true' if native_type.buffer == 'mutable' else 'false'})"

        if native_type.weak_target is not None:
            return f"{reader}.ReadWeakRef<{self.type(native_type.weak_target, file)}>()"

        if native_type.interface and not native_type.callback:
            return f"{reader}.ReadObject<{self.type(native_type, file)}>()"

        if native_type.nominal:
            return f"{reader}.ReadEnum<{self.type(native_type, file)}>()"

        if native_type.value_kind or native_type.temporal or native_type.uuid:
            name = ("String" if native_type.value_kind == "POLYGLUE_VALUE_UTF8" else "Bytes") if native_type.value_kind else TEMPORAL_TYPES.get(native_type.temporal, "Guid")
            return f"{reader}.Read{name}()"

        if number := self.number(native_type):
            return f"{reader}.Read{'Nothing' if number == 'void' else NUMBER_READS[number]}()"

        profile, name = self.owners[native_type.interface or native_type.c_name]
        return self.extended("Read", profile, name, file, reader)

    # A function that a module adds to the reader or the writer for one of its types. Its full name tells it apart from one of the support, or from the one of another module that has a type with the same name.
    def extended(self, verb: str, profile: "CsharpProfile", name: str, file: CsharpFile, subject: str, *values: str) -> str:
        if name in WIRE_NAMES or (profile is not self and sum(other == name for _, other in self.owners.values()) > 1):
            return f"global::{profile.internal}.{name}Bridge.{verb}{name}({', '.join((subject, *values))})"

        file.extends(profile.internal)
        return f"{subject}.{verb}{name}({', '.join(values)})"

    # The function that reads each item of a collection.
    def read_item(self, native_type: NativeType, file: CsharpFile, reader: str) -> str:
        read = self.read(native_type, file, reader)
        return read.removesuffix("()") if read.startswith(f"{reader}.") and read.count("(") == 1 and read.endswith("()") else f"() => {read}"

    # The expression that writes a value of a type.
    def write(self, native_type: NativeType, value: str, file: CsharpFile, writer: str = "writer") -> str:
        def item(inner: NativeType) -> str:
            return self.write_item(inner, file, writer)

        if external := self.adapted(native_type):
            return self.extended("Write", self.modules[native_type.external[:-1]], external, file, writer, value)

        if native_type.optional_payload is not None:
            return f"{writer}.WriteOptional({value}, {item(native_type.optional_payload)})"

        if native_type.array_element is not None:
            return f"{writer}.WriteArray({value})"

        if native_type.result_arguments:
            success, failure = native_type.result_arguments
            return f"{writer}.WriteResult({value}, {item(success)}, {item(failure)})"

        if element := native_type.list_element or native_type.record_element:
            return f"{writer}.WriteList({value}, {item(element)})"

        if native_type.set_key is not None:
            return f"{writer}.WriteSet({value}, {item(native_type.set_key)})" if native_type.map_value is None else f"{writer}.WriteMap({value}, {item(native_type.set_key)}, {item(native_type.map_value)})"

        if native_type.stream_element is not None:
            return f"{writer}.WriteStream({value}, (writer, item) => {self.write(native_type.stream_element, 'item', file)})"

        if native_type.scoped_view:
            return f"{writer}.WriteView({value}, {'true' if native_type.buffer == 'mutable' else 'false'})"

        if native_type.interface and not native_type.callback:
            return f"{writer}.WriteObject({value})"

        if native_type.c_name == "void":
            return f"{writer}.WriteNothing({value})"

        if native_type.c_name in self.owners or native_type.callback:
            file.extends(self.owners[native_type.interface or native_type.c_name][0].internal)

        return f"{writer}.Write({value})"

    # The function that writes each item of a collection.
    def write_item(self, native_type: NativeType, file: CsharpFile, writer: str) -> str:
        write = self.write(native_type, "item", file, writer)
        return write.removesuffix("(item)") if write.count("(") == 1 and write.endswith("(item)") else f"item => {write}"

    # A declaration that repeats a name of a base hides it, which C# asks to say.
    def hides(self, interface: NativeInterface, item: NativeField | NativeOperation) -> str:
        inherited = [other for ancestor in interface.ancestors for other in (*ancestor.constants, *ancestor.statics, *ancestor.operations) if other.cpp_name == item.cpp_name]
        hidden = any(not isinstance(item, NativeOperation) or not isinstance(other, NativeOperation) or self.erased(other) == self.erased(item) for other in inherited)
        return "new " if hidden else ""

    # Whether a default can be the default of a parameter, which C# takes only from a constant.
    def constant_value(self, native_type: NativeType) -> bool:
        payload = native_type.optional_payload or native_type
        return payload.external not in self.adapters and bool(self.number(payload) or payload.nominal or payload.value_kind == "POLYGLUE_VALUE_UTF8")

    # Every default of a record can stay with its parameter when they are constants after the last required one. Otherwise a shorter constructor passes them on.
    def inline_defaults(self, record: NativeRecord) -> bool:
        first = next((index for index, field in enumerate(record.fields) if field.default is not None), len(record.fields))
        return all(field.default is not None and (field.default.payload is None or self.constant_value(field.type)) for field in record.fields[first:])

    def record_parameters(self, record: NativeRecord, file: CsharpFile) -> str:
        inline = self.inline_defaults(record)
        parameters = []

        for field in record.fields:
            default = f" = {self.value(field.type, field.default, file, field.cpp_name)}" if inline and field.default is not None else ""
            parameters.append(f"{self.type(field.type, file)} {CsharpNames.escape(field.cpp_name)}{default}")

        return ", ".join(parameters)

    # What the shorter constructor of a record passes on.
    def defaulted(self, record: NativeRecord, file: CsharpFile) -> str:
        return ", ".join(self.parameter(field) if field.default is None else self.value(field.type, field.default, file, field.cpp_name) for field in record.fields)

    # A constant is a C# constant where C# allows one, a read-only field for optional values and lists, and a read-only span for arrays and bytes, so no caller can change it.
    def constant(self, constant: NativeField, file: CsharpFile) -> str:
        assert constant.default is not None
        native_type = constant.type
        name = CsharpNames.escape(constant.cpp_name)
        value = self.value(native_type, constant.default, file)

        if native_type.array_element is not None or native_type.value_kind == "POLYGLUE_VALUE_BYTES":
            element = "byte" if native_type.array_element is None else self.type(native_type.array_element, file)
            return f"static {file.known('System', 'ReadOnlySpan')}<{element}> {name} => {value};"

        modifier = "const" if self.constant_value(native_type) and native_type.optional_payload is None else "static readonly"
        return f"{modifier} {self.type(native_type, file)} {name} = {value};"

    # The C# expression of a constant or of the default of a property.
    def value(self, native_type: NativeType, source: SourceValue, file: CsharpFile, name: str = "") -> str:
        payload = source.payload
        optional = native_type.optional_payload is not None
        native_type = native_type.optional_payload or native_type

        if payload is None:
            return "null"

        if isinstance(source, CollectionValue):
            element = native_type.array_element or native_type.list_element
            assert element is not None
            return "[" + ", ".join(self.value(element, item, file) for item in payload) + "]"

        if native_type.temporal:
            assert isinstance(payload, int)
            return self.temporal_value(native_type.temporal, payload, file)

        if isinstance(payload, bytes):
            return json.dumps(payload.decode("utf-8")) if native_type.value_kind == "POLYGLUE_VALUE_UTF8" else "[" + ", ".join(str(byte) for byte in payload) + "]"

        if native_type.boolean:
            return "true" if payload else "false"

        if native_type.float_width:
            return CsharpProfile.float_value(int(payload), native_type.float_width)

        if native_type.nominal:
            # A property with the name of its own type does not hide the type.
            same = name == self.owners[native_type.c_name][1] and not optional
            return f"{self.named(native_type, file, expression=not same)}.{CsharpNames.escape(self.enum_members[native_type.c_name, payload])}"

        return CsharpProfile.integer_value(INTEGERS[native_type.c_name], int(payload))

    @staticmethod
    def temporal_value(kind: str, payload: int, file: CsharpFile) -> str:
        made = f"new {file.known('System', TEMPORAL_TYPES[kind])}"

        if kind == "date":
            day = date.fromordinal(payload + EPOCH)
            return f"{made}({day.year}, {day.month}, {day.day})"

        if kind == "timestamp":
            return f"{made}({payload * 10 + EPOCH_TICKS}L, {file.known('System', 'TimeSpan', expression=True)}.Zero)"

        # A TimeSpan counts ticks of 100 nanoseconds, so a part below one is floored as in the reader.
        return f"{made}({payload * 10 if kind == 'time' else payload // 100}L)"

    @staticmethod
    def integer_value(name: str, number: int) -> str:
        if number == -(1 << (INTEGER_BITS.get(name, 0) - 1)) if name in INTEGER_BITS else False:
            return f"{name}.MinValue"

        return f"{number}{SUFFIXES.get(name, '')}"

    # The shortest decimal that reads back as the same number. The payload is the bits of the number.
    @staticmethod
    def float_value(bits: int, width: int) -> str:
        name, code, integer, suffix = ("float", "<f", "<I", "f") if width == 32 else ("double", "<d", "<Q", "")
        value = struct.unpack(code, struct.pack(integer, bits))[0]

        if math.isnan(value):
            return f"{name}.NaN"

        if math.isinf(value):
            return f"{name}.{'PositiveInfinity' if value > 0 else 'NegativeInfinity'}"

        text = repr(value) if width == 64 else next(text for digits in range(1, 10) if c_float(float(text := f"{value:.{digits}g}")).value == value)
        return f"{text}{suffix or ('' if any(mark in text for mark in '.e') else '.0')}"

    # The fields whose content the equality of the compiler would not compare. A record that holds a live object or a type of the app keeps the equality of that one.
    def structural(self, record: NativeRecord) -> list[NativeField]:
        return [] if record.type.holds_capability else [field for field in record.fields if self.carries(field) and self.compared(field.type)]

    def members(self, record: NativeRecord) -> list[tuple[str, NativeType]]:
        return [(CsharpNames.escape(field.cpp_name), field.type) for field in record.fields]

    def compared(self, native_type: NativeType) -> bool:
        collection = native_type.array_element or native_type.list_element or native_type.record_element or native_type.set_key
        return collection is not None or bool(native_type.float_width) or native_type.value_kind == "POLYGLUE_VALUE_BYTES" or any(self.compared(inner) for inner in (native_type.optional_payload, *native_type.result_arguments) if inner is not None)

    # The comparison of two values of a type.
    def same(self, native_type: NativeType, left: str, right: str, file: CsharpFile) -> str:
        if not self.compared(native_type):
            return f"{left} == {right}"

        inner = "".join(f", {self.same_item(item, file)}" for item in self.compared_items(native_type))
        return f"{file.known(SUPPORT_INTERNAL, 'Structural', expression=True)}.Same({left}, {right}{inner})"

    def hash(self, native_type: NativeType, value: str, file: CsharpFile) -> str:
        if not self.compared(native_type):
            return value

        inner = "".join(f", {self.hash_item(item, file)}" for item in self.compared_items(native_type))
        return f"{file.known(SUPPORT_INTERNAL, 'Structural', expression=True)}.Hash({value}{inner})"

    # The types whose values a collection or a result compares with a function of their own.
    def compared_items(self, native_type: NativeType) -> tuple[NativeType, ...]:
        payload = native_type.optional_payload or native_type

        if payload.result_arguments:
            return payload.result_arguments

        element = payload.array_element or payload.list_element or payload.record_element or payload.map_value
        return (element,) if element is not None and self.compared(element) else ()

    def same_item(self, native_type: NativeType, file: CsharpFile) -> str:
        same = self.same(native_type, "left", "right", file)
        return same.removesuffix("(left, right)") if same.endswith(".Same(left, right)") else f"(left, right) => {'true' if native_type.c_name == 'void' else same}"

    def hash_item(self, native_type: NativeType, file: CsharpFile) -> str:
        hashed = self.hash(native_type, "item", file)

        if hashed.endswith(".Hash(item)"):
            return hashed.removesuffix("(item)")

        return f"item => {'0' if native_type.c_name == 'void' else hashed if self.compared(native_type) else f'{hashed}.GetHashCode()'}"

    def equality(self, fields: list[tuple[str, NativeType]], file: CsharpFile) -> str:
        return " && ".join(self.same(native_type, "this.other" if name == "other" else name, f"other.{name}", file) for name, native_type in fields)

    # HashCode.Combine takes eight values, so a longer record combines the rest first.
    def combined(self, fields: list[tuple[str, NativeType]], file: CsharpFile) -> str:
        values = [self.hash(native_type, name, file) for name, native_type in fields]
        combine = f"{file.known('System', 'HashCode', expression=True)}.Combine"

        while len(values) > HASH_ARGUMENTS:
            values = [*values[:-HASH_ARGUMENTS], f"{combine}({', '.join(values[-HASH_ARGUMENTS:])})"]

        return f"{combine}({', '.join(values)})"

    # The function of the app's adapter that converts an external type.
    def adapter(self, identity: tuple[str, ...], *, to_representation: bool) -> str:
        adapter = self.adapters[identity].adapter
        assert adapter is not None
        return f"{CsharpNames.full(adapter.type)}.{CsharpNames.escape(adapter.to_representation if to_representation else adapter.from_representation)}"
