from collections.abc import Mapping
from dataclasses import replace

from jinja2 import Environment

from polyglue.instance_naming import InstanceNaming
from polyglue.kotlin_profile import CALLBACK_READS, JAVA_TIME_SDK, KotlinProfile
from polyglue.native_defaults import java_default
from polyglue.native_field import NativeField
from polyglue.native_interface import NativeInterface
from polyglue.native_names import camel_from_snake, module_file_stem
from polyglue.native_plan import NativePlan
from polyglue.native_record import NativeRecord
from polyglue.native_type import NativeType
from polyglue.semantic_error import SemanticError
from polyglue.source_span import SourceSpan

SCALAR_TYPES = {"int8_t": "byte", "int16_t": "short", "int32_t": "int", "int64_t": "long", "uint8_t": "short", "uint16_t": "int", "uint32_t": "long", "uint64_t": "java.math.BigInteger", "float": "float", "double": "double"}
BOXED_TYPES = {"boolean": "java.lang.Boolean", "byte": "java.lang.Byte", "short": "java.lang.Short", "int": "java.lang.Integer", "long": "java.lang.Long", "float": "java.lang.Float", "double": "java.lang.Double"}
# An unsigned value widens to the next signed Java type, so it is checked against its own range when it crosses.
UNSIGNED_MAXIMUMS = {"uint8_t": "0xFFL", "uint16_t": "0xFFFFL", "uint32_t": "0xFFFFFFFFL"}
UNSIGNED_MASKS = {"uint8_t": ("short", "0xFFL"), "uint16_t": ("int", "0xFFFFL"), "uint32_t": ("long", "0xFFFFFFFFL")}
# The byte width of each scalar array element and how it is put into and read from a native-order buffer. Unsigned elements widen to the next signed Java type and are checked against their range.
ARRAY_WIDTHS = {"bool": 1, "int8_t": 1, "uint8_t": 1, "int16_t": 2, "uint16_t": 2, "int32_t": 4, "uint32_t": 4, "float": 4, "int64_t": 8, "uint64_t": 8, "double": 8}
ARRAY_PUTS = {
    "int8_t": "buffer.put(item)",
    "int16_t": "buffer.putShort(item)",
    "int32_t": "buffer.putInt(item)",
    "int64_t": "buffer.putLong(item)",
    "float": "buffer.putFloat(item)",
    "double": "buffer.putDouble(item)",
    "uint8_t": "buffer.put((byte) polyglue.support.Values.encodeUnsigned(item, 0xFFL))",
    "uint16_t": "buffer.putShort((short) polyglue.support.Values.encodeUnsigned(item, 0xFFFFL))",
    "uint32_t": "buffer.putInt((int) polyglue.support.Values.encodeUnsigned(item, 0xFFFFFFFFL))",
    "uint64_t": "buffer.putLong(polyglue.support.Values.encodeUnsigned64(item))",
}
ARRAY_GETS = {
    "int8_t": "buffer.get()",
    "int16_t": "buffer.getShort()",
    "int32_t": "buffer.getInt()",
    "int64_t": "buffer.getLong()",
    "float": "buffer.getFloat()",
    "double": "buffer.getDouble()",
    "uint8_t": "(short) (buffer.get() & 0xFF)",
    "uint16_t": "buffer.getShort() & 0xFFFF",
    "uint32_t": "buffer.getInt() & 0xFFFFFFFFL",
    "uint64_t": "polyglue.support.Values.decodeUnsigned64(buffer.getLong())",
}
TEMPORAL_TYPES = {"date": ("java.time.LocalDate", "Date"), "timestamp": ("java.time.Instant", "Timestamp"), "duration": ("java.time.Duration", "Duration")}
# The generated codecs of a package live in one helper class, and each binding nests its proxy, so their names are reserved.
RESERVED_TYPES = {"PolyGlueCodecs", "PolyGlueProxy"}
# Java has no keyword escape, so these names cannot be emitted as identifiers.
DECLARATION_KEYWORDS = "abstract assert boolean break byte case catch char class const continue default do double else enum extends false final finally float for goto if implements import instanceof int interface long"
STATEMENT_KEYWORDS = "native new null package private protected public return short static strictfp super switch synchronized this throw throws transient true try void volatile while var yield record sealed permits _"
JAVA_KEYWORDS = frozenset(DECLARATION_KEYWORDS.split()) | frozenset(STATEMENT_KEYWORDS.split())
RESERVED_MEMBERS = {"clone", "equals", "finalize", "getClass", "hashCode", "notify", "notifyAll", "release", "toString", "wait"}
# A record accessor takes no arguments, so it can only clash with the members of java.lang.Object that take none.
RESERVED_ACCESSORS = RESERVED_MEMBERS - {"equals", "release"}


# Java shares the JNI glue, the word layout and the binding names of the Kotlin backend, so both reach the same C ABI the same way. Java renders its own public types, codecs and bindings.
class JavaProfile(KotlinProfile):
    language = "java"
    language_roots = frozenset({"java", "polyglue"})

    def __init__(self, plan: NativePlan, span: SourceSpan, *, package: str | None = None, imports: "Mapping[tuple[str, ...], JavaProfile] | None" = None, header: str | None = None, shared: bool = False) -> None:
        # The Kotlin bindings of the same module use these models when Java owns them, so its codecs are public.
        self.shared = shared
        self.aliases = InstanceNaming.alias_names(plan, "Java", span)
        plan = InstanceNaming.plan(plan, self.aliases)
        self.check_names(plan, span)
        super().__init__(plan, span, package=package, min_sdk=JAVA_TIME_SDK, imports=imports, header=header)
        self.package_declaration = self.package

    # Java has no type aliases, so it names each instance after its specialize name, in its own module and in the modules that import it.
    def instance_names(self) -> Mapping[str, str]:
        return self.aliases

    # Java has no keyword escape, so a declaration named like a keyword cannot be emitted, and an operation named like a member of java.lang.Object would override it.
    @staticmethod
    def check_names(plan: NativePlan, span: SourceSpan) -> None:
        names = set(RESERVED_TYPES)
        identifiers = []

        for definition in plan.enums:
            JavaProfile.reserve_type(definition.type.cpp_name, names, span)
            identifiers.extend(member.cpp_name for member in definition.members)

        for record in plan.records:
            JavaProfile.reserve_type(record.type.cpp_name, names, span)
            identifiers.extend(field.cpp_name for field in record.fields)

            for field in record.fields:
                if not record.type.variant and field.cpp_name in RESERVED_ACCESSORS:
                    raise SemanticError("JAVA_NAME_COLLISION", f"Java accessor conflicts with a java.lang.Object member: {record.type.cpp_name}.{field.cpp_name}. Rename it with @java.name", span)

                # A nested class cannot have the name of the class around it.
                if record.type.variant and field.cpp_name == record.type.cpp_name:
                    raise SemanticError("JAVA_NAME_COLLISION", f"Java variant case has the name of its variant: {field.cpp_name}. Rename it with @java.name", span)

        for interface in plan.interfaces:
            if interface.statics_of:
                continue

            JavaProfile.reserve_type(interface.cpp_name, names, span)

            for operation in interface.operations + interface.statics:
                if operation.cpp_name in RESERVED_MEMBERS:
                    raise SemanticError("JAVA_NAME_COLLISION", f"Java operation conflicts with a java.lang.Object member or release: {operation.cpp_name}", span)

                identifiers.append(operation.cpp_name)
                identifiers.extend(argument.cpp_name for argument in operation.arguments)

        for name in identifiers:
            if name in JAVA_KEYWORDS:
                raise SemanticError("JAVA_NAME_COLLISION", f"Java identifier is a keyword: {name}. Rename it with @java.name", span)

    # The Kotlin backend reserves its own support and facade names. Java declares neither, so it only reports names its own types already use.
    @staticmethod
    def reserve(name: str, names: set[str], span: SourceSpan) -> None:
        names.add(name)

    @staticmethod
    def reserve_facade(name: str, names: set[str], span: SourceSpan) -> None:
        names.add(name)

    @staticmethod
    def reserve_type(name: str, names: set[str], span: SourceSpan) -> None:
        if name in names or name in JAVA_KEYWORDS:
            raise SemanticError("JAVA_NAME_COLLISION", f"Java type name is already used: {name}", span)

        names.add(name)

    def render(self, environment: Environment, plan: NativePlan) -> dict[str, bytes]:
        plan = InstanceNaming.plan(plan, self.aliases)
        directory = "java/" + self.package.replace(".", "/")
        members = plan.enum_member_names
        weak_targets = plan.weak_targets
        composites = self.merge(plan, self.imports)
        files = {f"{module_file_stem(plan.module)}-java.cpp": environment.get_template("kotlin/bindings.cpp.jinja").render(plan=composites, profile=self).encode("utf-8")}

        for definition in plan.enums:
            template = environment.get_template("java/flags.java.jinja" if definition.flags else "java/enum.java.jinja")
            files[f"{directory}/{definition.type.cpp_name}.java"] = template.render(definition=definition, profile=self).encode("utf-8")

        for record in plan.records:
            template = environment.get_template("java/variant.java.jinja" if record.type.variant else "java/record.java.jinja")
            files[f"{directory}/{record.type.cpp_name}.java"] = template.render(record=record, profile=self, nested=self.nested(), members=members).encode("utf-8")

        if plan.constants:
            files[f"{directory}/{self.constants}.java"] = environment.get_template("java/constants.java.jinja").render(plan=plan, profile=self, members=members).encode("utf-8")

        # Java has no visibility across packages short of public, so the codecs of a package also read and write the records of every module it imports, each named after its C name.
        if composites.records or composites.optionals or composites.arrays or composites.keyed or composites.results or self.record_lists(composites):
            files[f"{directory}/PolyGlueCodecs.java"] = environment.get_template("java/codecs.java.jinja").render(plan=composites, profile=self).encode("utf-8")

        if plan.streams:
            files[f"{directory}/PolyGlueStreams.java"] = environment.get_template("java/streams.java.jinja").render(plan=plan, profile=self).encode("utf-8")

        for interface in plan.interfaces:
            kind = "callback" if interface.callback else "interface"
            binding = "callback-binding" if interface.callback else "binding"
            files[f"{directory}/{interface.cpp_name}.java"] = environment.get_template(f"java/{kind}.java.jinja").render(interface=interface, profile=self, weak=interface.c_name in weak_targets).encode("utf-8")
            files[f"{directory}/{self.binding(interface)}.java"] = environment.get_template(f"java/{binding}.java.jinja").render(interface=self.shielded(interface), profile=self).encode("utf-8")

        return files

    def type(self, native_type: NativeType) -> str:
        if native_type.external in self.adapters:
            return self.adapters[native_type.external].type

        if native_type.optional_payload is not None:
            return self.boxed(native_type.optional_payload)

        if native_type.c_name == "void":
            return "void"

        if native_type.cancellation:
            return "polyglue.support.CancellationToken"

        # A view borrows the storage of a DataRef the caller owns for the call, and a DataRef owns shared native bytes (section 12.3).
        if native_type.buffer:
            return "polyglue.support.PolyGlueData"

        # A weak reference names an implementation without keeping it alive, and lock() opens it as its interface while it lives.
        if native_type.weak_target is not None:
            return f"polyglue.support.PolyGlueWeakRef<{self.type(native_type.weak_target)}>"

        if native_type.stream_element is not None:
            return f"java.util.concurrent.Flow.Publisher<{self.boxed(native_type.stream_element)}>"

        if native_type.result_arguments:
            success, failure = native_type.result_arguments
            value = "java.lang.Void" if success.c_name == "void" else self.boxed(success)
            return f"polyglue.support.PolyGlueResult<{value}, {self.boxed(failure)}>"

        if native_type.boolean:
            return "boolean"

        # An array is a Java array of its element, and a list is an unmodifiable java.util.List of its boxed element.
        if native_type.array_element is not None:
            element = native_type.array_element
            return f"java.util.List<{self.boxed(element)}>" if native_type.identity[0] == "list" else f"{self.type(element)}[]"

        if native_type.list_element is not None:
            return f"java.util.List<{self.type(native_type.list_element)}>"

        if native_type.record_element is not None:
            return f"java.util.List<{self.boxed(native_type.record_element)}>"

        if native_type.map_value is not None:
            return f"java.util.Map<{self.boxed(native_type.set_key)}, {self.boxed(native_type.map_value)}>"

        if native_type.set_key is not None:
            return f"java.util.Set<{self.boxed(native_type.set_key)}>"

        if native_type.value_kind:
            return "java.lang.String" if native_type.value_kind == "POLYGLUE_VALUE_UTF8" else "byte[]"

        if native_type.record or native_type.nominal or native_type.interface:
            return self.qualified(native_type, native_type.cpp_name)

        if native_type.temporal:
            return TEMPORAL_TYPES[native_type.temporal][0]

        if native_type.uuid:
            return "java.util.UUID"

        return SCALAR_TYPES[native_type.c_name]

    # The reference type of a value, as optionals and futures need.
    def boxed(self, native_type: NativeType) -> str:
        if native_type.c_name == "void":
            return "java.lang.Void"

        java_type = self.type(native_type)
        return BOXED_TYPES.get(java_type, java_type)

    def result_type(self, native_type: NativeType, asynchronous: bool) -> str:
        return f"java.util.concurrent.CompletableFuture<{self.boxed(native_type)}>" if asynchronous else self.type(native_type)

    def codec(self, prefix: str, native_type: NativeType) -> str:
        return f"{prefix}{native_type.cpp_name}" if native_type.record and self.owner(native_type) is None else camel_from_snake(f"{prefix}_{native_type.c_name}")

    # The statement that puts one element of a scalar array into the buffer of its codec.
    @staticmethod
    def array_put(element: NativeType) -> str:
        if element.boolean:
            return "buffer.put((byte) (item ? 1 : 0))"

        if element.nominal:
            return "buffer.putInt(item.rawValue())"

        return ARRAY_PUTS[element.c_name]

    # The expression that reads one element of a scalar array from the buffer of its codec.
    def array_get(self, element: NativeType) -> str:
        if element.boolean:
            return "polyglue.support.Values.decodeBoolean(buffer.get())"

        if element.nominal:
            conversion = "fromBits" if element.nominal == "flags" else "fromRawValue"
            return f"{self.qualified(element, element.cpp_name)}.{conversion}(buffer.getInt())"

        return ARRAY_GETS[element.c_name]

    # A constant's Java value. Bytes and arrays are built anew on every read, and a list is immutable.
    def constant(self, constant: NativeField, members: dict[tuple[str, int], str]) -> str:
        return java_default(constant, members, self.spelling)

    def spelling(self, native_type: NativeType) -> str:
        return self.qualified(native_type, native_type.cpp_name)

    # An array or bytes constant is a method, so Java names it in camelCase.
    @staticmethod
    def constant_method(constant: NativeField) -> str:
        return camel_from_snake(constant.cpp_name.lower())

    # The arguments a record's shorter constructor passes to the full one: each field without a default, or the default it declares.
    def defaulted(self, record: NativeRecord, members: dict[tuple[str, int], str]) -> str:
        return ", ".join(field.cpp_name if field.default is None else java_default(field, members, self.spelling) for field in self.shielded_fields(record.fields))

    # Java checks every packed value it writes, including the range of an unsigned array element, so any byte slot gives its codec the status of invalid input.
    def needs_failure_status(self, native_type: NativeType) -> bool:
        return any(kind == "POLYGLUE_VALUE_UTF8" or kind.startswith(("POLYGLUE_LIST_", "POLYGLUE_SCALAR_")) for _, _, kind in self.layout.byte_slots(native_type))

    # The elements a Java array holds as primitives, which can never be null.
    primitive_elements = frozenset(ARRAY_WIDTHS) - {"uint64_t"}

    @staticmethod
    def array_width(element: NativeType) -> int:
        return 1 if element.boolean else 4 if element.nominal else ARRAY_WIDTHS[element.c_name]

    # A record keeps its own copy of mutable values: bytes and arrays are cloned and containers are deep copied into unmodifiable ones.
    def copy(self, native_type: NativeType, value: str) -> str:
        payload = native_type.optional_payload or native_type
        copied = f"polyglue.support.ValueLists.copy({value})" if self.listed(payload) else f"{value}.clone()" if self.cloned(payload) else value

        if copied == value:
            return value

        return f"{value} == null ? null : {copied}" if native_type.optional_payload is not None else copied

    def equality(self, native_type: NativeType, first: str, second: str) -> str:
        payload = native_type.optional_payload or native_type

        if self.cloned(payload):
            return f"java.util.Arrays.equals({first}, {second})"

        if self.listed(payload):
            return f"polyglue.support.ValueLists.same({first}, {second})"

        if native_type.external in self.adapters:
            return f"java.util.Objects.equals({first}, {second})"

        if native_type.float_width == 32:
            return f"java.lang.Float.floatToIntBits({first}) == java.lang.Float.floatToIntBits({second})"

        if native_type.float_width == 64:
            return f"java.lang.Double.doubleToLongBits({first}) == java.lang.Double.doubleToLongBits({second})"

        if self.type(native_type) in ("boolean", "byte", "short", "int", "long"):
            return f"{first} == {second}"

        return f"java.util.Objects.equals({first}, {second})"

    def hash(self, native_type: NativeType, value: str) -> str:
        payload = native_type.optional_payload or native_type

        if self.cloned(payload):
            return f"java.util.Arrays.hashCode({value})"

        if self.listed(payload):
            return f"polyglue.support.ValueLists.hash({value})"

        return f"java.util.Objects.hashCode({value})"

    def text(self, native_type: NativeType, value: str) -> str:
        return f"java.util.Arrays.toString({value})" if self.cloned(native_type.optional_payload or native_type) else value

    # A field that is never null is checked once, when the record is built.
    def requires_value(self, native_type: NativeType) -> bool:
        if native_type.external in self.adapters:
            return True

        return native_type.optional_payload is None and native_type.c_name not in SCALAR_TYPES.keys() - {"uint64_t"} and not native_type.boolean

    def decode(self, native_type: NativeType, words: str, offset: str | int, references: str, exchange: str = "polyglueExchange") -> str:
        # An external type crosses as its representation, and its adapter makes the host value from what was read.
        if native_type.external in self.adapters:
            return self.adapt(native_type, self.decode(replace(native_type, external=()), words, offset, references, exchange), to_representation=False)

        handles = f", {exchange}" if self.exchanges(native_type) else ""
        word = f"{words}[{offset}]"

        # An optional callback reads its payload with the lifetime of its parameter, so a retained one is retained instead of leased.
        if native_type.optional_payload is not None and native_type.optional_payload.callback:
            payload = self.decode(native_type.optional_payload, words, f"{offset} + 1", references, exchange)
            return f"polyglue.support.Values.decodeBoolean({word}) ? {payload} : null"

        if native_type.optional_payload is not None or native_type.record or native_type.result_arguments:
            payload = f", {references}" if self.layout.byte_slots(native_type) else ""
            return f"PolyGlueCodecs.{self.codec('read', native_type)}({words}, {offset}{payload}{handles})"

        if native_type.boolean:
            return f"polyglue.support.Values.decodeBoolean({word})"

        if native_type.float_width:
            return f"java.lang.Float.intBitsToFloat((int) {word})" if native_type.float_width == 32 else f"java.lang.Double.longBitsToDouble({word})"

        if native_type.array_element is not None or native_type.record_element is not None or native_type.set_key is not None:
            return f"PolyGlueCodecs.{self.codec('read', native_type)}(polyglue.support.Values.slot({references}, {offset}){handles})"

        if native_type.list_element is not None:
            decoder = "decodeTextList" if native_type.value_kind == "POLYGLUE_LIST_UTF8" else "decodeByteList"
            return f"polyglue.support.ValueLists.{decoder}(polyglue.support.Values.slot({references}, {offset}))"

        if native_type.value_kind:
            decoder = "decodeText" if native_type.value_kind == "POLYGLUE_VALUE_UTF8" else "decodeBytes"
            return f"polyglue.support.Values.{decoder}(polyglue.support.Values.slot({references}, {offset}))"

        # A lambda inside a value follows the exchange like an interface reference.
        if native_type.callback and native_type.lifetime == "stored":
            return f"{self.binding(native_type)}.read({words}, {offset}, {exchange})"

        # A Java caller adopts the owner token of a returned callback. An implementation keeps a retained one until the collector frees it, and any other is a lease for the call.
        if native_type.callback:
            return f"{self.binding(native_type)}.{CALLBACK_READS.get(native_type.lifetime, 'lease')}({words}, {offset})"

        # A token reaches a Java implementation lent for the call, and the implementation retains it to observe longer.
        if native_type.cancellation:
            return f"polyglue.support.CancellationToken.lease({words}, {offset})"

        # Java only calls operations with buffers, so a DataRef it receives is an owner token native code transferred or retained for it.
        if native_type.data_ref:
            return f"polyglue.support.PolyGlueData.adopt({words}, {offset})"

        # A Java caller adopts the weak ticket a call returned, and locking it opens the owner as its interface.
        if native_type.weak_target is not None:
            return f"polyglue.support.PolyGlueWeakRef.adopt({words}, {offset}, {self.weak_opener(native_type)})"

        # A caller owns the returned stream source until a subscriber subscribes to its publisher.
        if native_type.stream_element is not None:
            return f"PolyGlueStreams.publisher{self.stream_index(native_type)}(java.util.Arrays.copyOfRange({words}, {offset}, {offset} + 4))"

        # The exchange decides the ownership: a caller adopts the owner token of a result, and an implementation retains a reference lent for the call.
        if native_type.interface:
            return f"{self.binding(native_type)}.read({words}, {offset}, {exchange})"

        if native_type.temporal:
            return f"polyglue.support.TimeValues.decode{TEMPORAL_TYPES[native_type.temporal][1]}({word})"

        if native_type.uuid:
            return f"new java.util.UUID({word}, {words}[{offset} + 1])"

        if native_type.nominal:
            conversion = "fromBits" if native_type.nominal == "flags" else "fromRawValue"
            return f"{self.qualified(native_type, native_type.cpp_name)}.{conversion}((int) {word})"

        if native_type.c_name == "uint64_t":
            return f"polyglue.support.Values.decodeUnsigned64({word})"

        if native_type.c_name in UNSIGNED_MASKS:
            java_type, mask = UNSIGNED_MASKS[native_type.c_name]
            return f"{word} & {mask}" if java_type == "long" else f"({java_type}) ({word} & {mask})"

        java_type = SCALAR_TYPES[native_type.c_name]
        return word if java_type == "long" else f"({java_type}) {word}"

    # Every encoding is one statement, so templates place it as written.
    # A DataRef or WeakRef field of a record follows the exchange: a caller lends its bytes for the call, and an implementation transfers a new owner that the glue releases after its caller retains what it keeps.
    def encode_field(self, native_type: NativeType, value: str, words: str, offset: str | int, references: str, failure: str, exchange: str = "polyglueExchange") -> str:
        if native_type.data_ref:
            return f"System.arraycopy(polyglue.support.PolyGlueData.toWords({value}, {exchange}), 0, {words}, {offset}, 4);"

        if native_type.weak_target is not None:
            return f"System.arraycopy(polyglue.support.PolyGlueWeakRef.toWords({value}, {exchange}), 0, {words}, {offset}, 4);"

        return self.encode(native_type, value, words, offset, references, failure)

    def encode(self, native_type: NativeType, value: str, words: str, offset: str | int, references: str, failure: str, exchange: str = "polyglueExchange") -> str:
        # An external type crosses as its representation, which its adapter makes from the host value.
        if native_type.external in self.adapters:
            return self.encode(replace(native_type, external=()), self.adapt(native_type, value, to_representation=True), words, offset, references, failure, exchange)

        handles = f", {exchange}" if self.exchanges(native_type) else ""
        word = f"{words}[{offset}]"

        if native_type.optional_payload is not None or native_type.record or native_type.result_arguments:
            payload = f", {references}" if self.layout.byte_slots(native_type) else ""

            if self.needs_failure_status(native_type):
                payload += f", {failure}"

            return f"PolyGlueCodecs.{self.codec('write', native_type)}({value}, {words}, {offset}{payload}{handles});"

        if native_type.boolean:
            return f"{word} = {value} ? 1L : 0L;"

        if native_type.float_width:
            return f"{word} = java.lang.Float.floatToRawIntBits({value}) & 0xFFFFFFFFL;" if native_type.float_width == 32 else f"{word} = java.lang.Double.doubleToRawLongBits({value});"

        if native_type.array_element is not None or native_type.record_element is not None or native_type.set_key is not None:
            return f"{references}[{offset}] = PolyGlueCodecs.{self.codec('write', native_type)}({value}, {failure}{handles});"

        if native_type.list_element is not None:
            encoder = "encodeTextList" if native_type.value_kind == "POLYGLUE_LIST_UTF8" else "encodeByteList"
            return f"{references}[{offset}] = polyglue.support.ValueLists.{encoder}({value}, {failure});"

        if native_type.value_kind:
            encoded = f"polyglue.support.Values.encodeText({value}, {failure})" if native_type.value_kind == "POLYGLUE_VALUE_UTF8" else f"polyglue.support.Values.encodeBytes({value})"
            return f"{references}[{offset}] = {encoded};"

        # A Java caller lends its token for the call, and the runtime retains it when the operation keeps observing. A DataRef or view is lent the same way, and native code retains a DataRef it keeps. The call's exchange holds the owner of these words until the call returns.
        if native_type.cancellation or native_type.buffer or native_type.weak_target is not None:
            return f"polyglue.support.Values.writeReference(polyglue.support.Values.require({value}).borrow(), {words}, {offset});"

        # A Java implementation's publisher feeds a new native stream, whose source ticket native code takes over.
        if native_type.stream_element is not None:
            return f"polyglue.support.Values.writeReference(polyglue.support.StreamSubscriber.produce({value}, PolyGlueStreams::offer{self.stream_index(native_type)}), {words}, {offset});"

        # A lambda inside a value follows the exchange like an interface reference.
        if native_type.callback and native_type.lifetime == "stored":
            return f"polyglue.support.Values.writeReference({self.binding(native_type)}.write({value}, {exchange}), {words}, {offset});"

        # A Java implementation transfers an owner token for the lambda it returns.
        if native_type.callback and native_type.lifetime == "returned":
            return f"polyglue.support.Values.writeReference({self.binding(native_type)}.transfer({value}), {words}, {offset});"

        # A Java caller lends a lambda for the call, and native code retains it when its parameter keeps it.
        if native_type.callback:
            return f"polyglue.support.Values.writeReference({self.binding(native_type)}.lend({value}, {exchange}), {words}, {offset});"

        # The exchange decides the ownership: a caller lends a reference until the call returns, and an implementation transfers an owner token for its result.
        if native_type.interface:
            return f"polyglue.support.Values.writeReference({self.binding(native_type)}.write({value}, {exchange}), {words}, {offset});"

        if native_type.temporal:
            return f"{word} = polyglue.support.TimeValues.encode{TEMPORAL_TYPES[native_type.temporal][1]}({value});"

        if native_type.uuid:
            return f"polyglue.support.Values.writeUuid({value}, {words}, {offset});"

        if native_type.nominal:
            return f"{word} = polyglue.support.Values.require({value}).rawValue() & 0xFFFFFFFFL;"

        if native_type.c_name == "uint64_t":
            return f"{word} = polyglue.support.Values.encodeUnsigned64({value});"

        if native_type.c_name in UNSIGNED_MAXIMUMS:
            return f"{word} = polyglue.support.Values.encodeUnsigned({value}, {UNSIGNED_MAXIMUMS[native_type.c_name]});"

        return f"{word} = {value};"

    # One direction of the user adapter of an external type, which turns any exception it throws into a conversion failure.
    def adapt(self, native_type: NativeType, value: str, *, to_representation: bool) -> str:
        adapter = self.adapters[native_type.external].adapter
        assert adapter is not None
        function = adapter.to_representation if to_representation else adapter.from_representation
        return f"polyglue.support.ExternalConversion.run(() -> {adapter.type}.{function}({value}))"

    def parameters(self, operation_arguments: tuple) -> str:
        return ", ".join(f"{self.type(argument.type)} {argument.cpp_name}" for argument in operation_arguments)

    # Locking a weak reference adopts the new owner token as the interface it names.
    def weak_opener(self, native_type: NativeType) -> str:
        assert native_type.weak_target is not None
        return f"polyglueOwner -> {self.binding(native_type.weak_target)}.read(polyglueOwner, 0, polyglue.support.PolyGlueExchange.caller())"

    @staticmethod
    def encode_scope(encoded: str, exchange: str) -> str:
        return f"{exchange}.encode(() -> {encoded.removesuffix(';')});"

    @staticmethod
    def adopt_scope(expected: str, decoded: str) -> str:
        return f"polyglueExchange.adopt(() -> {{ {expected} }}, () -> {decoded})"

    separator = " "

    @staticmethod
    def statement(call: str) -> str:
        return f"{call};"

    @staticmethod
    def slot_array(slots: list[int]) -> str:
        return f"new int[] {{{', '.join(str(slot) for slot in slots)}}}"

    @staticmethod
    def element_scope(words: str, references: str, expected: str) -> str:
        return f"({words}, {references}) -> {{ {expected} }}"

    def record_expectation(self, native_type: NativeType) -> str:
        return f"PolyGlueCodecs.{self.codec('expect', native_type)}"

    @staticmethod
    def transfer_data(value: str, words: str, offset: str | int) -> str:
        return f"System.arraycopy(polyglue.support.Values.require({value}).transfer(), 0, {words}, {offset}, 4);"

    def arguments(self, operation_arguments: tuple) -> str:
        return ", ".join(argument.cpp_name for argument in operation_arguments)

    @staticmethod
    def implementable(interface: NativeInterface) -> bool:
        return interface.implementable_in("java")
