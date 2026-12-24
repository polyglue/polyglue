import json
from collections.abc import Mapping
from dataclasses import replace
from datetime import date
from itertools import count

from jinja2 import Environment

from polyglue.collection_value import CollectionValue, SourceValue
from polyglue.csharp_member import CsharpMember
from polyglue.csharp_packed_codec import CsharpPackedCodec
from polyglue.imported_layouts import ImportedLayouts
from polyglue.instance_naming import InstanceNaming
from polyglue.native_contract import contract_words
from polyglue.native_enum import NativeEnum
from polyglue.native_field import NativeField
from polyglue.native_interface import NativeInterface
from polyglue.native_names import camel_from_snake, module_file_stem
from polyglue.native_operation import NativeOperation
from polyglue.native_plan import NativePlan
from polyglue.native_record import NativeRecord
from polyglue.native_type import NativeType
from polyglue.output_files import add_output_file
from polyglue.packed_list_layout import PackedListLayout
from polyglue.semantic_error import SemanticError
from polyglue.source_span import SourceSpan
from polyglue.temporal_literal import EPOCH

TEMPORAL_TYPES = {"date": "global::System.DateOnly", "timestamp": "global::PolyGlue.PolyGlueTimestamp", "duration": "global::PolyGlue.PolyGlueDuration"}
INTEGER_BITS = {"sbyte": 8, "short": 16, "int": 32, "long": 64}
INTEGERS = {"int8_t": ("sbyte", True), "uint8_t": ("byte", False), "int16_t": ("short", True), "uint16_t": ("ushort", False), "int32_t": ("int", True), "uint32_t": ("uint", False), "int64_t": ("long", True), "uint64_t": ("ulong", False)}
# The names every generated file uses for the support, besides the ones that start with PolyGlue.
SUPPORT_TYPES = {"ServiceChanges", "ServiceRegistry", "System"}
# The members every generated class already has.
CLASS_MEMBERS = {"Dispose", "Equals", "Finalize", "GetHashCode", "GetType", "MemberwiseClone", "ToString"}
# The members the compiler adds to every record or does not allow in one.
RECORD_MEMBERS = {"Clone", "Deconstruct", "EqualityContract", "PrintMembers"}
KEYWORDS = {
    "abstract",
    "as",
    "base",
    "bool",
    "break",
    "byte",
    "case",
    "catch",
    "char",
    "checked",
    "class",
    "const",
    "continue",
    "decimal",
    "default",
    "delegate",
    "do",
    "double",
    "else",
    "enum",
    "event",
    "explicit",
    "extern",
    "false",
    "finally",
    "fixed",
    "float",
    "for",
    "foreach",
    "goto",
    "if",
    "implicit",
    "in",
    "int",
    "interface",
    "internal",
    "is",
    "lock",
    "long",
    "namespace",
    "new",
    "null",
    "object",
    "operator",
    "out",
    "override",
    "params",
    "private",
    "protected",
    "public",
    "readonly",
    "ref",
    "return",
    "sbyte",
    "sealed",
    "short",
    "sizeof",
    "stackalloc",
    "static",
    "string",
    "struct",
    "switch",
    "this",
    "throw",
    "true",
    "try",
    "typeof",
    "uint",
    "ulong",
    "unchecked",
    "unsafe",
    "ushort",
    "using",
    "virtual",
    "void",
    "volatile",
    "while",
}


# C# reaches the C ABI through P/Invoke and one generated native glue library. Values cross as 64-bit words with byte slots for text and bytes, the protocol the Dart and WASM glue share.
class CsharpProfile:
    def __init__(self, plan: NativePlan, span: SourceSpan, *, namespace: str | None = None, header: str | None = None, imports: "Mapping[tuple[str, ...], CsharpProfile] | None" = None) -> None:
        imported = list((imports or {}).values())
        self.span = span
        self.header = header or f'"{module_file_stem(plan.module)}.h"'
        self.namespace = namespace or ".".join(plan.words.resolve(part, "PascalCase") for part in plan.module)
        self.plan = plan
        # A declaration of a dependency lives in the namespace of its own module. Generated code names every declaration by its full name, so neither a member nor a namespace the app imports can hide it.
        self.owners: dict[str, tuple[str, str]] = {c_name: owner for profile in imported for c_name, owner in profile.declarations().items()}
        # The glue also reads and writes the values of every module this one imports, so it holds their word layouts once each.
        self.imported_glue = [profile.glue for profile in imported]
        self.glue = ImportedLayouts.merge(plan, self.imported_glue)
        self.contract = contract_words(plan)
        self.constants = "".join(plan.words.resolve(part, "PascalCase") for part in plan.module) + "Constants"
        self.contract_entry = f"polyglue_csharp_check_contract_{'_'.join(plan.module)}"
        self.aliases = InstanceNaming.alias_names(plan, "C#", span)
        # The external types whose C# mapping names a host type and adapter, which the public API uses in place of the representation.
        self.adapters = plan.adapters
        self.check_adapters()
        self.validate(InstanceNaming.plan(plan, self.aliases))
        self.layout = PackedListLayout(self.glue, span, "CSHARP")
        self.names = count()
        self.members = plan.enum_member_names
        self.weakened = plan.weak_targets

    # The declarations this module and its dependencies define, by C name, each with the namespace that defines it and its C# name.
    def declarations(self) -> dict[str, tuple[str, str]]:
        plan = InstanceNaming.plan(self.plan, self.aliases)
        own = [record.type for record in plan.records] + [definition.type for definition in plan.enums]
        names = {native_type.c_name: native_type.cpp_name for native_type in own} | {stream.stream: "PolyGlueNative" for stream in plan.streams} | {interface.c_name: interface.cpp_name for interface in plan.interfaces}
        return self.owners | {c_name: (self.namespace, name) for c_name, name in names.items()}

    # Generated code names the app's types by their full names, so a mapping has nothing to import.
    def check_adapters(self) -> None:
        for identity, mapping in self.adapters.items():
            adapter = mapping.adapter
            assert adapter is not None and mapping.type is not None

            if mapping.references or adapter.references or "::" in mapping.type or "::" in adapter.type:
                raise SemanticError("CSHARP_EXTERNAL_TYPE", f"The csharp mapping of external type {'.'.join(identity)} must give its type and adapter as full dotted C# names, without imports", self.span)

    @staticmethod
    def global_name(name: str) -> str:
        return "global::" + ".".join(CsharpProfile.escape(part) for part in name.split("."))

    # The adapter converts a value of an adapted external type, and a failure it throws becomes a PolyGlueException with the ConversionFailed status.
    def adapt(self, native_type: NativeType, value: str, *, to_representation: bool) -> str:
        mapping = self.adapters[native_type.external]
        adapter = mapping.adapter
        assert adapter is not None and mapping.type is not None
        host, representation = CsharpProfile.global_name(mapping.type), self.type(replace(native_type, external=()))
        source, target, function = (host, representation, adapter.to_representation) if to_representation else (representation, host, adapter.from_representation)
        return f"global::PolyGlue.PolyGlueConversion.Convert<{source}, {target}>({CsharpProfile.global_name(adapter.type)}.{CsharpProfile.escape(function)}, {value})"

    # The codecs of a record or an enum live in the module that declares it.
    def codecs(self, native_type: NativeType) -> str:
        owner = self.owners.get(native_type.c_name)
        return "PolyGlueCodecs" if owner is None else f"global::{owner[0]}.PolyGlueCodecs"

    # The native entries of a stream belong to the module that declares it.
    def stream_entries(self, native_type: NativeType) -> str:
        owner = self.owners.get(native_type.stream)
        return "PolyGlueNative" if owner is None else f"global::{owner[0]}.PolyGlueNative"

    @staticmethod
    def pascal(text: str) -> str:
        camel = camel_from_snake(text)
        return camel[:1].upper() + camel[1:]

    @staticmethod
    def escape(name: str) -> str:
        return f"@{name}" if name in KEYWORDS else name

    # C# reserves lowercase type names for its own future keywords.
    @staticmethod
    def type_name(name: str) -> str:
        return f"@{name}" if name.islower() else name

    # The full name of a declaration of this module or a dependency.
    def named(self, item: NativeType | NativeInterface) -> str:
        return f"global::{self.owner(item)}.{CsharpProfile.type_name(item.cpp_name)}"

    # The full name of a class generated for an interface, such as its binding.
    def helper(self, item: NativeType | NativeInterface, suffix: str) -> str:
        return f"global::{self.owner(item)}.{item.cpp_name}{suffix}"

    def owner(self, item: NativeType | NativeInterface) -> str:
        c_name = item.interface if isinstance(item, NativeType) and item.interface else item.c_name
        return self.owners[c_name][0] if c_name in self.owners else self.namespace

    def parameter(self, field: NativeField) -> str:
        return CsharpProfile.escape(self.plan.words.resolve(field.cpp_name, "camelCase"))

    def validate(self, plan: NativePlan) -> None:
        for interface in plan.interfaces:
            self.check_inheritance(interface)
            self.check_overloads(interface, (*interface.operations, *(operation for ancestor in interface.ancestors for operation in ancestor.operations)))
            self.check_overloads(interface, interface.statics)

        self.check_names(plan)

    # The CLR ignores nullable annotations on reference types, so overloads whose parameters differ only by them are one C# method, such as string and optional<string>.
    def check_overloads(self, interface: NativeInterface, operations: tuple[NativeOperation, ...]) -> None:
        signatures: set[tuple[str, tuple[str, ...]]] = set()

        for operation in operations:
            trailing = ("global::System.Threading.CancellationToken",) if CsharpProfile.trailing_token(operation) else ()
            signature = (operation.cpp_name, (*(self.type(argument.type, erased=True) for argument in operation.arguments), *trailing))

            if signature in signatures:
                raise SemanticError("CSHARP_NAME_COLLISION", f"C# overloads of {interface.cpp_name}.{operation.cpp_name} have the same parameter types", self.span)

            signatures.add(signature)

    # A C# interface can only extend C# interfaces, so C# implements a derived interface only when it can implement every interface it inherits.
    def check_inheritance(self, interface: NativeInterface) -> None:
        if self.provided(interface) and any(not self.provided(ancestor) for ancestor in interface.ancestors):
            raise SemanticError("NATIVE_UNSUPPORTED", f"C# can implement {interface.cpp_name} only when it can also implement every interface it inherits", self.span)

    # A variant case is a nested record named in PascalCase, such as Shape.Circle.
    def case_name(self, case: NativeField) -> str:
        return self.plan.words.resolve(case.cpp_name, "PascalCase")

    def check_names(self, plan: NativePlan) -> None:
        types = [record.type.cpp_name for record in plan.records] + [definition.type.cpp_name for definition in plan.enums] + [interface.cpp_name for interface in plan.interfaces]
        helpers = [f"{interface.cpp_name}{suffix}" for interface in plan.interfaces for suffix in ("Binding", "Dispatcher", "Proxy", "Service")] + ([self.constants] if plan.constants else [])

        segments = set(self.namespace.split("."))

        # The generated helpers of a module, such as PolyGlueCodecs, live in its namespace, so two modules never share one.
        if self.namespace in {owner for owner, _ in self.owners.values()}:
            raise SemanticError("CSHARP_NAME_COLLISION", f"Module {'.'.join(plan.module)} uses the C# namespace {self.namespace} of a module it imports. Set targets.csharp.namespace to another namespace", self.span)

        for name in types:
            # A type named like its namespace hides one of them from code that imports the namespace.
            if name in segments:
                raise SemanticError("CSHARP_NAME_COLLISION", f"C# type name {name} matches a segment of the namespace {self.namespace}. Set targets.csharp.namespace to another namespace", self.span)

            if name.startswith("PolyGlue") or name in SUPPORT_TYPES or types.count(name) > 1 or name in helpers:
                raise SemanticError("CSHARP_NAME_COLLISION", f"C# type name {name} collides with another generated or support type", self.span)

        for record in plan.records:
            # A case is a nested type, and a type cannot declare or inherit the Value property of a payload under its own name.
            reserved = {"Value"} if record.type.variant and any(case.type.c_name != "void" for case in record.fields) else set()

            for field in record.fields:
                name = self.case_name(field) if record.type.variant else field.cpp_name

                if name in {record.type.cpp_name, *CLASS_MEMBERS, *RECORD_MEMBERS, *reserved}:
                    raise SemanticError("CSHARP_NAME_COLLISION", f"C# member {record.type.cpp_name}.{name} collides with its record or an object member", self.span)

        for interface in plan.interfaces:
            for operation in (*interface.operations, *interface.statics):
                if operation.cpp_name in {interface.cpp_name, *CLASS_MEMBERS}:
                    raise SemanticError("CSHARP_NAME_COLLISION", f"C# method {interface.cpp_name}.{operation.cpp_name} collides with its type or an object member", self.span)

                # Generated bindings keep this prefix for their own members, parameters and locals.
                for name in (operation.cpp_name, *(argument.cpp_name for argument in operation.arguments)):
                    if name.lower().startswith("polyglue"):
                        raise SemanticError("CSHARP_NAME_COLLISION", f"C# name {name} of {interface.cpp_name}.{operation.cpp_name} starts with polyglue, which generated code reserves", self.span)

    # The native glue keeps the C++ name of every generic instance, and C# names it after its specialize name or its C name, such as PageInt32.
    def render(self, environment: Environment, glue: NativePlan) -> dict[str, bytes]:
        plan = InstanceNaming.plan(glue, self.aliases)

        def render(template: str, **context: object) -> str:
            return environment.get_template(f"csharp/{template}").render(profile=self, plan=plan, **context)

        native = ImportedLayouts.merge(glue, self.imported_glue)
        files = {f"{plan.files.stem(f'{module_file_stem(plan.module)}-csharp')}.cpp": environment.get_template("csharp/bindings.cpp.jinja").render(profile=self, plan=native).encode("utf-8")}

        def add(name: str, contents: str) -> None:
            add_output_file(files, f"csharp/{plan.files.stem(name)}.cs", contents, self.span)

        for record in plan.records:
            add(record.type.cpp_name, render("record.cs.jinja", record=record))

        for definition in plan.enums:
            add(definition.type.cpp_name, render("enum.cs.jinja", definition=definition))

        for interface in plan.interfaces:
            add(interface.cpp_name, render("interface.cs.jinja", interface=interface))
            add(f"{interface.cpp_name}Binding", render("binding.cs.jinja", interface=interface))

            if interface.implementable_in("csharp"):
                add(f"{interface.cpp_name}Proxy", render("proxy.cs.jinja", interface=interface))
                add(f"{interface.cpp_name}Dispatcher", render("dispatcher.cs.jinja", interface=interface))

            if not interface.pure_static and not interface.callback:
                add(f"{interface.cpp_name}Service", render("service.cs.jinja", interface=interface))

        if plan.constants:
            add(self.constants, render("constants.cs.jinja"))

        add("PolyGlueCodecs", render("codecs.cs.jinja"))
        add("PolyGlueNative", render("native.cs.jinja"))
        add("PolyGlueServices", render("services.cs.jinja"))
        return files

    # The erased form drops the nullable annotation of a reference type, as the CLR signature of a method does.
    def type(self, native_type: NativeType, erased: bool = False) -> str:
        if native_type.external in self.adapters:
            host = self.adapters[native_type.external].type
            assert host is not None
            return CsharpProfile.global_name(host)

        if native_type.optional_payload is not None:
            payload = self.type(native_type.optional_payload, erased)
            return payload if erased and not self.value_type(native_type.optional_payload) else f"{payload}?"

        if native_type.array_element is not None:
            return f"{self.type(native_type.array_element, erased)}[]"

        if native_type.result_arguments:
            success, failure = (self.type(branch, erased) if branch.c_name != "void" else "global::PolyGlue.PolyGlueUnit" for branch in native_type.result_arguments)
            return f"global::PolyGlue.PolyGlueResult<{success}, {failure}>"

        if native_type.list_element is not None or native_type.record_element is not None:
            return f"global::System.Collections.Generic.IReadOnlyList<{self.type(native_type.list_element or native_type.record_element, erased)}>"

        if native_type.map_value is not None:
            assert native_type.set_key is not None
            return f"global::System.Collections.Generic.IReadOnlyDictionary<{self.type(native_type.set_key, erased)}, {self.type(native_type.map_value, erased)}>"

        if native_type.set_key is not None:
            return f"global::System.Collections.Generic.IReadOnlySet<{self.type(native_type.set_key, erased)}>"

        if native_type.stream_element is not None:
            return f"global::PolyGlue.PolyGlueStream<{self.type(native_type.stream_element, erased)}>"

        # A view borrows the bytes of a PolyGlueData the caller owns for the call, and a DataRef owns shared native bytes.
        if native_type.buffer:
            return "global::PolyGlue.PolyGlueData"

        # A weak reference names an implementation without keeping it alive, and Lock() opens it as its interface while it lives.
        if native_type.weak_target is not None:
            return f"global::PolyGlue.PolyGlueWeakRef<{self.type(native_type.weak_target, erased)}>"

        if native_type.boolean:
            return "bool"

        if native_type.float_width:
            return "float" if native_type.float_width == 32 else "double"

        if native_type.value_kind:
            return "string" if native_type.value_kind == "POLYGLUE_VALUE_UTF8" else "byte[]"

        if native_type.c_name in INTEGERS:
            return INTEGERS[native_type.c_name][0]

        if native_type.temporal:
            return TEMPORAL_TYPES[native_type.temporal]

        if native_type.cancellation:
            return "global::System.Threading.CancellationToken"

        if native_type.uuid:
            return "global::System.Guid"

        if native_type.c_name == "void":
            return "void"

        return self.named(native_type)

    # A C# struct or enum, whose optional form is a distinct Nullable type. Every other type is a class, an interface or a delegate.
    def value_type(self, native_type: NativeType) -> bool:
        # The descriptor does not say whether a host type is a class or a struct, so overloads that only its class form would make equal are rejected.
        if native_type.external in self.adapters:
            return False

        return native_type.boolean or bool(native_type.float_width) or native_type.c_name in INTEGERS or bool(native_type.nominal) or bool(native_type.temporal) or native_type.uuid or native_type.cancellation

    # The declared CancellationToken parameter of an operation. On an async operation it also cancels the operation, so the operation takes no second token.
    @staticmethod
    def declared_token(operation: NativeOperation) -> str | None:
        return next((CsharpProfile.escape(argument.cpp_name) for argument in operation.arguments if argument.type.cancellation), None)

    # The token parameter of an async operation. A parameter of the operation that already has the usual name keeps it.
    @staticmethod
    def token(operation: NativeOperation) -> str:
        taken = any(argument.cpp_name == "cancellationToken" for argument in operation.arguments)
        return CsharpProfile.declared_token(operation) or ("polyglueCancellationToken" if taken else "cancellationToken")

    # The arguments a dispatcher passes the async operation of a C# implementation: the decoded arguments, then the job's token when the IDL declares none.
    @staticmethod
    def started_arguments(operation: NativeOperation) -> str:
        names = [f"argument{index}" for index in range(1, len(operation.arguments) + 1)]
        return ", ".join(names + (["job.Token"] if CsharpProfile.trailing_token(operation) else []))

    # An async operation without a declared token takes a trailing cancellationToken. A C# implementation receives one that is cancelled when its caller cancels.
    @staticmethod
    def trailing_token(operation: NativeOperation) -> bool:
        return operation.async_contract is not None and CsharpProfile.declared_token(operation) is None

    # An interface that C# implements returns a stream as an IAsyncEnumerable, which a C# implementation produces and a native stream already is.
    def result_type(self, operation: NativeOperation, interface: NativeInterface | None = None) -> str:
        result = f"global::System.Collections.Generic.IAsyncEnumerable<{self.type(operation.result.stream_element)}>" if self.produced(interface, operation) else self.type(operation.result)

        if operation.async_contract is not None:
            return "global::System.Threading.Tasks.Task" if operation.result.c_name == "void" else f"global::System.Threading.Tasks.Task<{result}>"

        return result

    def produced(self, interface: NativeInterface | None, operation: NativeOperation) -> bool:
        return interface is not None and operation.result.stream_element is not None and self.provided(CsharpProfile.declaring(interface, operation))

    # The streams that a C# implementation returns, which each get a native entry point that offers one item.
    def produced_streams(self, plan: NativePlan) -> set[str]:
        return {operation.result.stream for interface in plan.interfaces if self.provided(interface) for operation in interface.operations if operation.result.stream_element is not None}

    # A native async stream becomes the IAsyncEnumerable of an interface that C# implements once its task completes, because a task of one type is not a task of another.
    def awaits(self, interface: NativeInterface, operation: NativeOperation) -> bool:
        return operation.async_contract is not None and self.produced(interface, operation)

    def native_name(self, operation: NativeOperation, kind: str = "Invoke") -> str:
        return kind + CsharpProfile.pascal(operation.function)

    # The references or shared bytes a value holds go where the codec that writes it is told, and a read keeps its own.
    @staticmethod
    def holds(native_type: NativeType) -> bool:
        return native_type.captures_owners and not native_type.stream

    # A value that holds references inside, instead of being one itself.
    @staticmethod
    def nested(native_type: NativeType) -> bool:
        return CsharpProfile.holds(native_type) and not native_type.owner_token

    # A local name for a value that a statement converts or unwraps, unique within one generated file and never the name of a parameter.
    def local(self) -> str:
        return f"polyglueItem{next(self.names)}"

    # The references of a value are lent by the call that takes it as an argument, or handed over by the transfer of a C# implementation's result. The last argument names the one that decides.
    def encode(self, native_type: NativeType, value: str, words: str, offset: str, values: str, references: str = "references") -> str:
        if native_type.external in self.adapters:
            converted = self.local()
            write = self.encode(replace(native_type, external=()), converted, words, offset, values, references)
            return f"var {converted} = {self.adapt(native_type, value, to_representation=True)}; {write}"

        if native_type.optional_payload is not None:
            present = self.local()
            payload = self.encode(native_type.optional_payload, present, words, f"{offset} + 1", values, references)
            return f"if ({value} is {{ }} {present}) {{ {words}[{offset}] = 1UL; {payload} }} else {{ {words}[{offset}] = 0UL; }}"

        if native_type.array_element is not None:
            return f"{self.array_codec(native_type.array_element, values, offset, value)};"

        # A Result crosses as its branch tag, 0 for a success and 1 for a failure, followed by the payload of that branch.
        if native_type.result_arguments:
            success, failure = native_type.result_arguments
            branches = []

            for tag, branch, member in ((0, success, "Value"), (1, failure, "Error")):
                payload = "" if branch.c_name == "void" else " " + self.encode(branch, f"{value}.{member}", words, f"{offset} + 1", values, references)
                branches.append(f"{{ {words}[{offset}] = {tag}UL;{payload} }}")

            return f"global::System.ArgumentNullException.ThrowIfNull({value}); if ({value}.IsSuccess) {branches[0]} else {branches[1]}"

        if native_type.list_element is not None:
            writer = "WriteTexts" if native_type.list_element.value_kind == "POLYGLUE_VALUE_UTF8" else "WriteBytes"
            return f"PolyGlueLists.{writer}({values}, {offset}, {value});"

        if native_type.record_element is not None or native_type.set_key is not None:
            held = f", {references}" if CsharpProfile.holds(native_type) else ""
            return f"PolyGlueCodecs.Write{CsharpProfile.pascal(native_type.c_name)}({value}, {values}, {offset}{held});"

        if native_type.boolean:
            return f"{words}[{offset}] = PolyGlueWords.EncodeBool({value});"

        if native_type.float_width:
            return f"{words}[{offset}] = PolyGlueWords.EncodeFloat{native_type.float_width}({value});"

        if native_type.value_kind:
            writer = "WriteText" if native_type.value_kind == "POLYGLUE_VALUE_UTF8" else "WriteBytes"
            return f"PolyGlueValues.{writer}({values}, {offset}, {value});"

        if native_type.temporal:
            return f"{words}[{offset}] = PolyGlueWords.Encode{native_type.temporal.capitalize()}({value});"

        # A C# implementation's stream is pumped into a new native stream, whose source native code takes over. Each item is offered through a call of its own, which lends the item's references while the stream copies or retains them.
        if native_type.stream_element is not None:
            element = native_type.stream_element
            item = self.encode(element, "item", "call.Input", "0", "call.InputValues", "call")
            slots = "true" if self.layout.byte_slots(element) else "false"
            offer = f"static (producer, item) => {{ using var call = new global::PolyGlue.PolyGlueCall({self.layout.width(element)}, {slots}, 0, false); {item} return {self.stream_entries(native_type)}.StreamOffer{CsharpProfile.pascal(native_type.stream)}(producer, call.Input, call.InputValues); }}"
            return f"global::PolyGlue.PolyGlueProducer<{self.type(element)}>.Produce({value}, {offer}, {words}, {offset});"

        if native_type.buffer:
            return f"global::PolyGlue.PolyGlueData.Encode({value}, {references}, {words}, {offset});"

        if native_type.weak_target is not None:
            return f"{self.type(native_type)}.Encode({value}, {references}, {words}, {offset});"

        # A caller's .NET token is linked to a native source that the call lends.
        if native_type.cancellation:
            return f"{references}.Link({value}, {words}, {offset});"

        if native_type.uuid:
            return f"PolyGlueWords.EncodeUuid({value}, {words}, {offset});"

        if native_type.interface:
            return f"{self.helper(native_type, 'Binding')}.PolyGlueEncode({value}, {references}, {words}, {offset});"

        if native_type.record and CsharpProfile.holds(native_type):
            return f"{self.codecs(native_type)}.Write{native_type.cpp_name}({value}, {words}, {offset}, {values}, {references});"

        if native_type.record or native_type.nominal:
            return f"{self.codecs(native_type)}.Write{native_type.cpp_name}({value}, {words}, {offset}, {values});"

        signed = INTEGERS[native_type.c_name][1]
        return f"{words}[{offset}] = PolyGlueWords.EncodeSigned({value});" if signed else f"{words}[{offset}] = (ulong){value};"

    # Reading a value keeps references of its own, because native code only lends the ones it holds. A synchronous call adopts a result that is itself a reference, and a C# implementation borrows a callback for the call it is lent for.
    def decode(self, native_type: NativeType, words: str, offset: str, values: str, ownership: str = "retain") -> str:
        if native_type.external in self.adapters:
            return self.adapt(native_type, self.decode(replace(native_type, external=()), words, offset, values, ownership), to_representation=False)

        if native_type.optional_payload is not None:
            optional = self.type(native_type)
            payload = self.decode(native_type.optional_payload, words, f"{offset} + 1", values, ownership)
            return f"({words}[{offset}] switch {{ 0UL => ({optional})null, 1UL => ({optional}){payload}, _ => throw new PolyGlueException(PolyGlueStatus.InvalidDescriptor) }})"

        if native_type.array_element is not None:
            return self.array_codec(native_type.array_element, values, offset)

        if native_type.result_arguments:
            result = self.type(native_type)
            success, failure = (("global::PolyGlue.PolyGlueUnit.Value" if branch.c_name == "void" else self.decode(branch, words, f"{offset} + 1", values, ownership)) for branch in native_type.result_arguments)
            return f"({words}[{offset}] switch {{ 0UL => {result}.Success({success}), 1UL => {result}.Failure({failure}), _ => throw new PolyGlueException(PolyGlueStatus.InvalidDescriptor) }})"

        if native_type.list_element is not None:
            reader = "ReadTexts" if native_type.list_element.value_kind == "POLYGLUE_VALUE_UTF8" else "ReadBytes"
            return f"PolyGlueLists.{reader}({values}, {offset})"

        if native_type.record_element is not None or native_type.set_key is not None:
            return f"PolyGlueCodecs.Read{CsharpProfile.pascal(native_type.c_name)}({values}, {offset})"

        if native_type.boolean:
            return f"PolyGlueWords.DecodeBool({words}[{offset}])"

        if native_type.float_width:
            return f"PolyGlueWords.DecodeFloat{native_type.float_width}({words}[{offset}])"

        if native_type.value_kind:
            reader = "ReadText" if native_type.value_kind == "POLYGLUE_VALUE_UTF8" else "ReadBytes"
            return f"PolyGlueValues.{reader}({values}, {offset})"

        if native_type.temporal:
            return f"PolyGlueWords.Decode{native_type.temporal.capitalize()}({words}[{offset}])"

        if native_type.uuid:
            return f"PolyGlueWords.DecodeUuid({words}, {offset})"

        # A stream adopts the source a native call returned and decodes each item while its event lives, retaining the references and shared bytes the event owns.
        if native_type.stream_element is not None:
            item = self.decode(native_type.stream_element, "items", "0", "itemValues")
            take = f"static (subscription, state, kind, terminal, details) => {self.stream_entries(native_type)}.StreamTake{CsharpProfile.pascal(native_type.stream)}(subscription, &global::PolyGlue.PolyGlueHost.Deliver, state, kind, terminal, details)"
            return f"global::PolyGlue.PolyGlueStream<{self.type(native_type.stream_element)}>.Adopt({words}, {offset}, static (items, itemValues) => {item}, {take})"

        # A C# implementation borrows a view only for its call.
        if native_type.scoped_view:
            return f"global::PolyGlue.PolyGlueData.Borrow({words}, {offset})"

        kept = "Adopt" if ownership == "adopt" else "Retain"

        if native_type.data_ref:
            return f"global::PolyGlue.PolyGlueData.{kept}({words}, {offset})"

        # Locking a weak reference opens the owner as its interface.
        if native_type.weak_target is not None:
            return f"{self.type(native_type)}.{kept}({words}, {offset}, static (owner, at) => {self.helper(native_type.weak_target, 'Binding')}.PolyGlueAdopt(owner, at))"

        if native_type.interface:
            # A callback lent for one call is used for that call only. A retained callback, or one inside a value, keeps its own reference.
            scoped = ownership == "borrow" and native_type.callback and native_type.lifetime not in ("retained", "stored")
            return f"{self.helper(native_type, 'Binding')}.PolyGlue{'Borrow' if scoped else kept}({words}, {offset})"

        if native_type.record:
            return f"{self.codecs(native_type)}.Read{native_type.cpp_name}({words}, {offset}, {values})"

        if native_type.nominal:
            return f"{self.codecs(native_type)}.Read{native_type.cpp_name}({words}[{offset}])"

        return f"unchecked(({INTEGERS[native_type.c_name][0]}){words}[{offset}])"

    # Text, bytes and collections are references the constructor of a record rejects when null.
    def null_checked(self, native_type: NativeType) -> bool:
        return native_type.external not in self.adapters and native_type.optional_payload is None and bool(native_type.value_kind or native_type.result_arguments or CsharpProfile.collection(native_type))

    @staticmethod
    def collection(native_type: NativeType) -> bool:
        return any(item is not None for item in (native_type.array_element, native_type.list_element, native_type.record_element, native_type.set_key))

    # A record keeps its own copy of bytes and collections, so a caller that changes its array or list later never changes the record.
    def stored(self, native_type: NativeType, value: str) -> str:
        payload = native_type.optional_payload or native_type

        # The app's own type decides how its values are copied, so a record keeps the value it was given.
        if payload.external in self.adapters:
            return value

        prefix = f"{value} is null ? null : " if native_type.optional_payload is not None else ""

        if payload.value_kind == "POLYGLUE_VALUE_BYTES" or payload.array_element is not None:
            return f"{prefix}({self.type(payload)}){value}.Clone()"

        if payload.list_element is not None or payload.record_element is not None:
            return f"{prefix}global::System.Array.AsReadOnly(global::System.Linq.Enumerable.ToArray({value}))"

        if payload.map_value is not None:
            assert payload.set_key is not None
            return f"{prefix}new global::System.Collections.ObjectModel.ReadOnlyDictionary<{self.type(payload.set_key)}, {self.type(payload.map_value)}>(new global::System.Collections.Generic.Dictionary<{self.type(payload.set_key)}, {self.type(payload.map_value)}>({value}))"

        if payload.set_key is not None:
            return f"{prefix}new global::System.Collections.ObjectModel.ReadOnlySet<{self.type(payload.set_key)}>(new global::System.Collections.Generic.HashSet<{self.type(payload.set_key)}>({value}))"

        return value

    # The runtime call that packs or unpacks a scalar array: its raw elements, a bool as one byte, and an enum or flags element as the word its codec checks.
    def array_codec(self, element: NativeType, values: str, offset: str, value: str | None = None) -> str:
        direction, item = ("Write", f", {value}") if value is not None else ("Read", "")

        if element.nominal:
            codec = f"{self.codecs(element)}.{'Encode' if value is not None else 'Read'}{element.cpp_name}"
            return f"PolyGlueArrays.{direction}Words<{self.type(element)}>({values}, {offset}{item}, {codec})"

        if element.boolean:
            return f"PolyGlueArrays.{direction}Bools({values}, {offset}{item})"

        return f"PolyGlueArrays.{direction}<{self.type(element)}>({values}, {offset}{item})"

    # Each packed list, set and map has a writer and a reader over its element codec, at word offset 0 of each element's own words and byte values.
    def packed_codec(self, native_type: NativeType) -> CsharpPackedCodec:
        key = native_type.record_element or native_type.set_key
        assert key is not None
        name = CsharpProfile.pascal(native_type.c_name)

        held = CsharpProfile.holds(native_type)

        if native_type.map_value is not None:
            key_type, value_type = self.type(key), self.type(native_type.map_value)
            entry = f"global::System.Collections.Generic.KeyValuePair<{key_type}, {value_type}>"
            offset = str(self.layout.width(key))
            write = " ".join((self.encode(key, "item.Key", "words", "0", "elementValues"), self.encode(native_type.map_value, "item.Value", "words", offset, "elementValues")))
            read = f"new {entry}({self.decode(key, 'words', '0', 'elementValues')}, {self.decode(native_type.map_value, 'words', offset, 'elementValues')})"
            return CsharpPackedCodec(name, self.type(native_type), entry, "ReadMap", f"<{key_type}, {value_type}>", write, read, self.layout.entry_width(native_type), tuple(self.layout.entry_slots(native_type)), held)

        listed = native_type.record_element is not None
        slots = tuple(self.layout.element_slots(key)) if listed else tuple(self.layout.entry_slots(native_type))
        width = self.layout.width(key) if listed else self.layout.entry_width(native_type)
        element = self.type(key)
        write = self.encode(key, "item", "words", "0", "elementValues")
        read = self.decode(key, "words", "0", "elementValues")
        return CsharpPackedCodec(name, self.type(native_type), element, "ReadList" if listed else "ReadSet", f"<{element}>", write, read, width, slots, held)

    # Constants keep their exact value: text through JSON escapes C# also reads, floats through their bits and integer extremes through the type's limits.
    # A constant is a C# constant where C# allows one, a read-only field for optionals, floats and lists, and a read-only span for arrays and bytes, so no caller can change it.
    def constant(self, constant: NativeField) -> str:
        assert constant.default is not None
        native_type = constant.type
        value = self.value(native_type, constant.default)

        if native_type.array_element is not None or native_type.value_kind == "POLYGLUE_VALUE_BYTES":
            element = "byte" if native_type.array_element is None else self.type(native_type.array_element)
            return f"static global::System.ReadOnlySpan<{element}> {CsharpProfile.escape(constant.cpp_name)} => {value};"

        constant_kind = native_type.optional_payload is None and not native_type.float_width and native_type.list_element is None
        modifier = "const" if constant_kind else "static readonly"
        return f"{modifier} {self.type(native_type)} {CsharpProfile.escape(constant.cpp_name)} = {value};"

    # The C# expression of a constant or default value. A float keeps its exact bits, and a list, an array or bytes is a collection expression of its items.
    def value(self, native_type: NativeType, source: SourceValue) -> str:
        payload = source.payload
        native_type = native_type.optional_payload or native_type

        if payload is None:
            return "null"

        if isinstance(source, CollectionValue):
            element = native_type.array_element or native_type.list_element
            assert element is not None
            return "[" + ", ".join(self.value(element, item) for item in payload) + "]"

        if native_type.temporal:
            assert isinstance(payload, int)

            if native_type.temporal == "date":
                day = date.fromordinal(payload + EPOCH)
                return f"new global::System.DateOnly({day.year}, {day.month}, {day.day})"

            return f"new {TEMPORAL_TYPES[native_type.temporal]}({'long.MinValue' if payload == -(1 << 63) else f'{payload}L'})"

        if native_type.value_kind == "POLYGLUE_VALUE_BYTES":
            assert isinstance(payload, bytes)
            return "[" + ", ".join(str(byte) for byte in payload) + "]"

        if isinstance(payload, bytes):
            return json.dumps(payload.decode("utf-8"))

        if native_type.boolean:
            return "true" if payload else "false"

        if native_type.float_width:
            bits = f"0x{int(payload):X}U" if native_type.float_width == 32 else f"0x{int(payload):X}UL"
            converter = "UInt32BitsToSingle" if native_type.float_width == 32 else "UInt64BitsToDouble"
            return f"global::System.BitConverter.{converter}({bits})"

        if native_type.nominal:
            return f"{self.named(native_type)}.{CsharpProfile.escape(self.members[native_type.c_name, payload])}"

        name, signed = INTEGERS[native_type.c_name]
        number = int(payload)

        if signed and number == -(1 << (INTEGER_BITS[name] - 1)):
            return f"{name}.MinValue"

        suffix = {"uint": "U", "long": "L", "ulong": "UL"}.get(name, "")
        return f"({name})({number}{suffix})" if suffix == "" else f"{number}{suffix}"

    # The arguments a record's shorter constructor passes on: each required parameter, and the declared default of every other field. A null names its type, because the copy constructor of a record with one field would accept it too.
    def defaulted(self, fields: tuple[NativeField, ...]) -> str:
        return ", ".join(self.parameter(field) if field.default is None else f"({self.type(field.type)})null" if field.default.payload is None else self.value(field.type, field.default) for field in fields)

    # The comparer that follows the PolyGlue rule for a type, or nothing when the default comparer of the type already does.
    def comparer(self, native_type: NativeType) -> str:
        if native_type.optional_payload is not None:
            payload = native_type.optional_payload
            inner = self.comparer(payload)
            return f"new global::PolyGlue.PolyGlueOptionalComparer<{self.type(payload)}>({inner})" if inner and payload.float_width else inner

        if native_type.float_width:
            return f"global::PolyGlue.PolyGlueFloatComparer<{self.type(native_type)}>.Instance"

        if native_type.value_kind == "POLYGLUE_VALUE_BYTES":
            return "new global::PolyGlue.PolyGlueListComparer<byte>(global::System.Collections.Generic.EqualityComparer<byte>.Default)"

        element = native_type.array_element or native_type.list_element or native_type.record_element

        if element is not None:
            return f"new global::PolyGlue.PolyGlueListComparer<{self.type(element)}>({self.compared(element)})"

        if native_type.map_value is not None:
            assert native_type.set_key is not None
            return f"new global::PolyGlue.PolyGlueMapComparer<{self.type(native_type.set_key)}, {self.type(native_type.map_value)}>({self.compared(native_type.map_value)})"

        if native_type.set_key is not None:
            return f"new global::PolyGlue.PolyGlueSetComparer<{self.type(native_type.set_key)}>()"

        if native_type.result_arguments and any(self.comparer(branch) for branch in native_type.result_arguments):
            success, failure = native_type.result_arguments
            types = ", ".join("global::PolyGlue.PolyGlueUnit" if branch.c_name == "void" else self.type(branch) for branch in (success, failure))
            return f"new global::PolyGlue.PolyGlueResultComparer<{types}>({self.compared(success)}, {self.compared(failure)})"

        return ""

    def compared(self, native_type: NativeType) -> str:
        name = "global::PolyGlue.PolyGlueUnit" if native_type.c_name == "void" else self.type(native_type)
        return self.comparer(native_type) or f"global::System.Collections.Generic.EqualityComparer<{name}>.Default"

    # The members of a record whose content the equality the compiler generates would not compare. A record that holds a capability keeps the identity of that capability, and one whose members all compare by value needs nothing.
    def members_of(self, record: NativeRecord) -> list[CsharpMember]:
        return self.structural(record, [(CsharpProfile.escape(field.cpp_name), field.type) for field in record.fields])

    def case_members(self, record: NativeRecord, case: NativeField) -> list[CsharpMember]:
        return self.structural(record, [("Value", case.type)])

    def structural(self, record: NativeRecord, fields: list[tuple[str, NativeType]]) -> list[CsharpMember]:
        if record.type.holds_capability or not any(self.comparer(native_type) for _, native_type in fields):
            return []

        return [CsharpMember(name, self.type(native_type), self.compared(native_type), f"polyglueComparer{index}" if self.comparer(native_type) else "") for index, (name, native_type) in enumerate(fields)]

    # The pattern that matches every declared member of a closed enum.
    def declared(self, definition: NativeEnum) -> str:
        return " or ".join(f"{self.named(definition.type)}.{CsharpProfile.escape(member.cpp_name)}" for member in definition.members)

    def provided(self, interface: NativeInterface) -> bool:
        return interface.implementable_in("csharp")

    # The C# type that holds a native reference of an interface: its proxy when C# may implement it, or else its class.
    def holder(self, interface: NativeInterface) -> str:
        return self.helper(interface, "Proxy") if self.provided(interface) else self.named(interface)

    # The operations a provider of an interface answers: its own, then those it inherits, nearest base first.
    @staticmethod
    def operations(interface: NativeInterface) -> tuple[NativeOperation, ...]:
        return interface.operations + tuple(operation for ancestor in interface.ancestors for operation in ancestor.operations)

    # The operations a class declares itself. A class over a base class inherits that base's calls, and any other class declares every call it answers.
    def class_operations(self, interface: NativeInterface) -> tuple[NativeOperation, ...]:
        if interface.ancestors and not self.provided(interface.ancestors[0]):
            return interface.operations

        return CsharpProfile.operations(interface)

    # The interface that declares an operation, whose binding makes the call.
    @staticmethod
    def declaring(interface: NativeInterface, operation: NativeOperation) -> NativeInterface:
        return next(owner for owner in (interface, *interface.ancestors) if operation in owner.operations)
