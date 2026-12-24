import re
from collections.abc import Mapping
from copy import copy
from dataclasses import replace

from jinja2 import Environment

from polyglue.imported_layouts import ImportedLayouts
from polyglue.instance_naming import InstanceNaming
from polyglue.kotlin_word_layout import KotlinWordLayout
from polyglue.native_defaults import KOTLIN_ARRAY_ELEMENTS, kotlin_default
from polyglue.native_field import NativeField
from polyglue.native_interface import NativeInterface
from polyglue.native_names import module_file_stem
from polyglue.native_operation import NativeOperation
from polyglue.native_plan import NativePlan
from polyglue.native_type import NativeType
from polyglue.semantic_error import SemanticError
from polyglue.source_span import SourceSpan

SCALAR_TYPES = {f"{prefix}int{width}_t": f"kotlin.{unsigned}{name}" for prefix, unsigned in (("", ""), ("u", "U")) for width, name in ((8, "Byte"), (16, "Short"), (32, "Int"), (64, "Long"))} | {"float": "kotlin.Float", "double": "kotlin.Double"}
SIGNED_TYPES = {"int8_t", "int16_t", "int32_t", "int64_t"}
# Generated files refer to support types by their qualified names, so a user type may reuse a support name. The list file still imports the error type, a record imports its snapshot helper under a name no property can hide, and each binding nests its proxy.
RESERVED_TYPES = {"PolyGlueProxy", "PolyGlueRuntimeError", "PolyGlueSnapshot"}
RESERVED_MEMBERS = {"clone", "finalize", "getClass", "hashCode", "notify", "notifyAll", "release", "toString", "wait"}
MAX_JVM_PARAMETER_SLOTS = 240
# How a Kotlin binding reads a callback by its lifetime, while scoped and one-shot callbacks are leases.
CALLBACK_READS = {"retained": "retain", "returned": "adopt"}
JAVA_TIME_SDK = 26
# The packages every Kotlin file imports, at the start of a qualified name.
HIDDEN_KOTLIN = re.compile(r"(?<![\w.])kotlin\.(?:collections\.)?")
TEMPORAL_TYPES = {"date": ("java.time.LocalDate", "Date"), "timestamp": ("java.time.Instant", "Timestamp"), "duration": ("java.time.Duration", "Duration")}


class KotlinProfile:
    # The JVM language whose implementations the shared JNI glue binds.
    language = "kotlin"
    # The packages every generated file names.
    language_roots = frozenset({"java", "kotlin", "kotlinx", "polyglue"})
    # Whether type names carry the package of this module as well.
    nesting = False

    def __init__(self, plan: NativePlan, span: SourceSpan, *, package: str | None = None, min_sdk: int, imports: "Mapping[tuple[str, ...], KotlinProfile] | None" = None, header: str | None = None, models: "KotlinProfile | None" = None) -> None:
        plan = InstanceNaming.plan(plan, self.instance_names())
        # The Java profile of the same module when Java owns its records, enums, flags and variants, so the Kotlin bindings use those classes and their codecs (section 9.5).
        self.models = models
        self.package = package if package is not None else plan.namespace.replace("::", ".")
        self.package_declaration = ".".join(f"`{part}`" for part in self.package.split("."))
        # Kotlin code names this package with each part quoted, also when the profile names a Java package.
        self.kotlin_package = self.package_declaration
        self.jni_prefix = "Java_" + self.package.replace("_", "_1").replace(".", "_")
        self.module = plan.module
        self.imports = dict(imports or {})
        self.header = header or module_file_stem(plan.module)
        self.constants = "".join(plan.words.resolve(part, "PascalCase") for part in plan.module) + "Constants"
        self.merged = self.merge(plan, self.imports)
        # The external types whose mapping names a host type and adapter, which the public API uses in place of the representation, with those that the records of other modules hold.
        self.adapters = self.merged.adapters
        self.callback_arities = {interface.c_name: len(interface.operations[0].arguments) for interface in plan.interfaces if interface.callback}
        self.unsigned_arrays = any(array.identity[0] == "array" and array.identity[1].startswith("uint") for array in self.merged.arrays)
        names = RESERVED_TYPES | ({self.constants} if plan.constants else set())

        for definition in plan.enums:
            self.reserve(definition.type.cpp_name, names, span)

        for record in plan.records:
            self.reserve(record.type.cpp_name, names, span)
            self.validate_parameters(record.fields, span)

        for alias in plan.aliases:
            self.reserve(alias.cpp_name, names, span)

        if plan.served_streams:
            self.reserve("PolyGlueStreams", names, span)

        for interface in plan.interfaces:
            if interface.statics_of:
                continue

            self.reserve(interface.cpp_name, names, span)

            # A callback is a closure type with no service slot, so it has no registry functions.
            if not interface.callback:
                self.reserve_facade(f"{interface.cpp_name}Registry", names, span)

            for operation in interface.operations:
                if operation.cpp_name in RESERVED_MEMBERS:
                    raise SemanticError("KOTLIN_NAME_COLLISION", f"Kotlin operation conflicts with a JVM object member or release: {operation.cpp_name}", span)

                self.validate_parameters(operation.arguments, span)

            # A static operation has no instance to release, so only the members of every JVM object can clash with it.
            for operation in interface.statics:
                if operation.cpp_name in RESERVED_MEMBERS - {"release"}:
                    raise SemanticError("KOTLIN_NAME_COLLISION", f"Kotlin operation conflicts with a JVM object member: {operation.cpp_name}", span)

        for interface in plan.interfaces:
            self.check_erasure(interface.cpp_name, (*interface.operations, *(operation for ancestor in interface.ancestors for operation in ancestor.operations)), span)
            self.check_erasure(interface.cpp_name, interface.statics, span)

            # A class that implements a derived interface also implements its bases, so a base the language may only call cannot have a derived interface it implements.
            if interface.implementable_in(self.language) and any(not ancestor.implementable_in(self.language) for ancestor in interface.ancestors):
                raise SemanticError("NATIVE_UNSUPPORTED", f"{self.language.capitalize()} can implement {interface.cpp_name} only when it can also implement every interface it inherits", span)

        self.bindings = self.allocate_bindings(plan, names)
        self.streams = [stream.stream for stream in plan.served_streams]

        # A Kotlin object passed as a base interface binds through the most derived interface it implements, so its provider advertises every view and a cast in another language finds it.

        if min_sdk < JAVA_TIME_SDK and self.uses_time(plan):
            raise SemanticError("KOTLIN_SDK_FLOOR", f"Dates, timestamps and durations map to java.time, which needs Android API {JAVA_TIME_SDK}, but targets.kotlin.min_sdk is {min_sdk}", span)

        self.layout = KotlinWordLayout(self.merged, span, "KOTLIN")
        self.element_layouts = self.list_element_layouts(self.merged)
        self.nested_keyed = self.element_keyed(self.merged)

    # The names this language gives generic instances by C name. Kotlin names each after its C name and declares a typealias for each specialize name.
    def instance_names(self) -> Mapping[str, str]:
        return {}

    def render(self, environment: Environment, plan: NativePlan) -> dict[str, bytes]:
        # Kotlin names each concrete generic instance after its C name, such as PageUser, and the JNI glue only uses C names.
        plan = InstanceNaming.plan(plan)
        environment.filters["kotlin_default"] = lambda field, members: kotlin_default(field, members, self.spelling)
        directory = "kotlin/" + self.package.replace(".", "/")
        record_template = environment.get_template("kotlin/record.kt.jinja")
        interface_template = environment.get_template("kotlin/interface.kt.jinja")
        binding_template = environment.get_template("kotlin/binding.kt.jinja")
        registry_template = environment.get_template("kotlin/registry.kt.jinja")
        jni_template = environment.get_template("kotlin/bindings.cpp.jinja")
        composites = self.merge(plan, self.imports)
        files = {f"{module_file_stem(plan.module)}-kotlin.cpp": jni_template.render(plan=composites, profile=self).encode("utf-8")}
        members = plan.enum_member_names
        weak_targets = plan.weak_targets

        # When Java owns the models, Kotlin declares none of them, nor the constants built from them, and uses the Java classes.
        owned = self.models is None

        for definition in plan.enums if owned else ():
            template = environment.get_template("kotlin/flags.kt.jinja" if definition.flags else "kotlin/enum.kt.jinja")
            files[f"{directory}/{definition.type.cpp_name}.kt"] = template.render(definition=definition, profile=self).encode("utf-8")

        if plan.served_streams:
            files[f"{directory}/polyglue-streams.kt"] = environment.get_template("kotlin/streams.kt.jinja").render(plan=plan, profile=self).encode("utf-8")

        for alias in plan.aliases if owned else ():
            files[f"{directory}/{alias.cpp_name}.kt"] = environment.get_template("kotlin/alias.kt.jinja").render(alias=alias, profile=self).encode("utf-8")

        for record in plan.records if owned else ():
            template = environment.get_template("kotlin/variant.kt.jinja") if record.type.variant else record_template
            files[f"{directory}/{record.type.cpp_name}.kt"] = template.render(record=record, profile=self, nested=self.nested(), members=members).encode("utf-8")

        if composites.optionals:
            template = environment.get_template("kotlin/optionals.kt.jinja")
            files[f"{directory}/polyglue-optionals.kt"] = template.render(plan=composites, profile=self).encode("utf-8")

        if composites.arrays:
            template = environment.get_template("kotlin/arrays.kt.jinja")
            files[f"{directory}/polyglue-arrays.kt"] = template.render(plan=composites, profile=self).encode("utf-8")

        if self.record_lists(composites):
            template = environment.get_template("kotlin/record-lists.kt.jinja")
            files[f"{directory}/polyglue-record-lists.kt"] = template.render(plan=composites, profile=self).encode("utf-8")

        if composites.keyed:
            template = environment.get_template("kotlin/keyed.kt.jinja")
            files[f"{directory}/polyglue-keyed.kt"] = template.render(plan=composites, profile=self).encode("utf-8")

        if plan.constants and owned:
            template = environment.get_template("kotlin/constants.kt.jinja")
            files[f"{directory}/{module_file_stem(plan.module)}-constants.kt"] = template.render(plan=plan, profile=self, members=members).encode("utf-8")

        if composites.results:
            template = environment.get_template("kotlin/results.kt.jinja")
            files[f"{directory}/polyglue-results.kt"] = template.render(plan=composites, profile=self).encode("utf-8")

        for interface in plan.interfaces:
            if interface.callback:
                files[f"{directory}/{interface.cpp_name}.kt"] = environment.get_template("kotlin/callback.kt.jinja").render(interface=interface, profile=self).encode("utf-8")
                files[f"{directory}/{self.binding(interface)}.kt"] = environment.get_template("kotlin/callback-binding.kt.jinja").render(interface=self.shielded(interface), profile=self).encode("utf-8")
                continue

            files[f"{directory}/{interface.cpp_name}.kt"] = interface_template.render(interface=interface, profile=self).encode("utf-8")
            files[f"{directory}/{self.binding(interface)}.kt"] = binding_template.render(interface=self.shielded(interface), profile=self).encode("utf-8")

            # A pure static interface has no service slot, so it gets no registry functions.
            if not interface.pure_static:
                files[f"{directory}/{interface.cpp_name}Registry.kt"] = registry_template.render(interface=interface, profile=self).encode("utf-8")

            # Every interface with instances gets the extension that weakens it.
            if interface.c_name in weak_targets:
                files[f"{directory}/{interface.cpp_name}WeakRef.kt"] = environment.get_template("kotlin/weak.kt.jinja").render(interface=interface, profile=self).encode("utf-8")

        return files

    # The bundle of an importing module carries its own codecs for the composite values of its dependencies, so its glue and private Kotlin helpers see the layouts of every dependency before its own.
    @staticmethod
    def merge(plan: NativePlan, imports: "Mapping[tuple[str, ...], KotlinProfile]") -> NativePlan:
        return ImportedLayouts.merge(plan, [profile.merged for profile in imports.values()])

    # A declaration of a dependency keeps its own Kotlin package, so the importing module refers to it and to its codecs by qualified names.
    def owner(self, native_type: NativeType) -> "KotlinProfile | None":
        module = native_type.identity[:-1]
        return None if module == self.module else self.imports.get(module)

    # The first part of every package that generated expressions name. A parameter with the same name would hide the package.
    def package_roots(self) -> set[str]:
        packages = [profile.package for profile in self.imports.values()] + [name for adapter in self.adapters.values() for name in (adapter.type, adapter.adapter.type)]

        # Kotlin names the Java models of its own module with their package.
        if self.models is not None:
            packages.append(self.models.package)

        return self.language_roots | {package.split(".")[0] for package in packages}

    # The parameters as the generated code around them names them, where one that would hide a package gets a private name.
    def shielded_fields(self, fields: tuple[NativeField, ...]) -> tuple[NativeField, ...]:
        roots = self.package_roots()
        return tuple(replace(field, cpp_name=f"polyglue{field.cpp_name[:1].upper()}{field.cpp_name[1:]}") if field.cpp_name in roots else field for field in fields)

    # An interface as its binding implements it. The public declaration keeps the names of its parameters.
    def shielded(self, interface: NativeInterface) -> NativeInterface:
        def operations(items: tuple[NativeOperation, ...]) -> tuple[NativeOperation, ...]:
            return tuple(replace(operation, arguments=self.shielded_fields(operation.arguments)) for operation in items)

        ancestors = tuple(replace(ancestor, operations=operations(ancestor.operations)) for ancestor in interface.ancestors)
        return replace(interface, operations=operations(interface.operations), statics=operations(interface.statics), ancestors=ancestors)

    def spelling(self, native_type: NativeType) -> str:
        return self.qualified(native_type, native_type.cpp_name)

    # The default of a record field. A property named kotlin hides the package in the defaults of the class, which then use the names every file imports.
    def default(self, field: NativeField, fields: tuple[NativeField, ...], members: dict[tuple[str, int], str]) -> str:
        value = kotlin_default(field, members, self.spelling)
        return HIDDEN_KOTLIN.sub("", value) if any(item.cpp_name == "kotlin" for item in fields) else value

    # The bases another module declares, whose inherited operations a derived proxy of this module calls through this module's glue.
    def foreign_ancestors(self, plan: NativePlan) -> list[NativeInterface]:
        found = {ancestor.c_name: ancestor for interface in plan.interfaces for ancestor in interface.ancestors if tuple(ancestor.identity.split("."))[:-1] != self.module}
        return [found[c_name] for c_name in sorted(found)]

    # An interface of a dependency, such as the base of a derived interface, keeps its own package.
    def interface_name(self, interface: NativeInterface) -> str:
        owner = self.imports.get(tuple(interface.identity.split("."))[:-1])
        return interface.cpp_name if owner is None or owner.module == self.module else f"{owner.package_declaration}.{interface.cpp_name}"

    def qualified(self, native_type: NativeType, name: str) -> str:
        owner = self.owner(native_type) or (self if self.nesting else None)
        return name if owner is None else f"{owner.package_declaration}.{name}"

    # Whether any declaration of the module names a java.time type, at any depth of its value.
    @staticmethod
    def uses_time(plan: NativePlan) -> bool:
        def temporal(native_type: NativeType) -> bool:
            inner = [native_type.optional_payload, native_type.record_element, native_type.array_element, native_type.list_element, native_type.map_value, native_type.stream_element, *native_type.result_arguments]
            return bool(native_type.temporal) or any(item is not None and temporal(item) for item in inner)

        fields = [field.type for record in plan.records for field in record.fields]
        operations = [item for interface in plan.interfaces for operation in interface.operations for item in (operation.result, *(argument.type for argument in operation.arguments))]
        return any(temporal(item) for item in fields + operations)

    @staticmethod
    def record_lists(plan: NativePlan) -> list[NativeType]:
        return [layout for layout in plan.value_layouts if isinstance(layout, NativeType) and layout.record_element is not None and layout.optional_payload is None]

    # The elements of a list cross through the in-memory word codecs, so every record, optional, result and nested list an element contains needs one.
    @staticmethod
    def list_element_layouts(plan: NativePlan) -> frozenset[str]:
        records = {record.type.c_name: record for record in plan.records}
        pending = [layout.record_element for layout in KotlinProfile.record_lists(plan)] + KotlinProfile.entry_parts(plan.keyed)
        names = set()

        while pending:
            item = pending.pop()

            if item.record_element is not None and item.c_name not in names:
                names.add(item.c_name)
                pending.append(item.record_element)

            if item.set_key is not None:
                pending.extend(KotlinProfile.entry_parts((item,)))

            if item.optional_payload is not None and item.c_name not in names:
                names.add(item.c_name)
                pending.append(item.optional_payload)

            if item.result_arguments and item.c_name not in names:
                names.add(item.c_name)
                pending.extend(argument for argument in item.result_arguments if argument.c_name != "void")

            if item.record and item.c_name not in names:
                names.add(item.c_name)
                pending.extend(field.type for field in records[item.c_name].fields)

        return frozenset(names)

    # The keys of a set, or the keys and values of a map, which cross as the elements of one packed list.
    @staticmethod
    def entry_parts(keyed: tuple[NativeType, ...]) -> list[NativeType]:
        return [part for item in keyed for part in (item.set_key, item.map_value) if part is not None]

    # A set or map inside a list element, a map value or a record those hold crosses inside the packed bytes of the outer value, so it needs an in-memory codec.
    def element_keyed(self, plan: NativePlan) -> frozenset[str]:
        records = {record.type.c_name: record for record in plan.records}
        inner = [field.type for name in self.element_layouts if name in records for field in records[name].fields]
        optionals = [layout.optional_payload for layout in plan.optionals if layout.c_name in self.element_layouts]
        elements = [layout.record_element for layout in self.record_lists(plan)]
        pending = [*self.entry_parts(plan.keyed), *elements, *inner, *optionals]
        names = set()

        while pending:
            item = pending.pop()

            if item.set_key is not None and item.c_name not in names:
                names.add(item.c_name)
                pending.extend(self.entry_parts((item,)))

        return frozenset(names)

    # Kotlin reads the words of an element only when its key or value has a scalar part.
    @staticmethod
    def uses_words(parts: tuple[NativeType, ...]) -> bool:
        return any(not (part.value_kind or part.array_element is not None or part.list_element is not None or part.set_key is not None or part.record_element is not None) for part in parts)

    # The app's own type of an adapted external type copies and compares itself, whatever its representation holds.
    def cloned(self, payload: NativeType) -> bool:
        return payload.external not in self.adapters and (payload.value_kind == "POLYGLUE_VALUE_BYTES" or (payload.array_element is not None and payload.identity[0] == "array"))

    def listed(self, payload: NativeType) -> bool:
        return payload.external not in self.adapters and (payload.list_element is not None or payload.record_element is not None or payload.set_key is not None or (payload.array_element is not None and payload.identity[0] == "list"))

    # Whether a value holds an array that a caller could change, so an accessor returns a copy of it.
    def mutable(self, native_type: NativeType) -> bool:
        payload = native_type.optional_payload or native_type

        if payload.external in self.adapters:
            return False

        if self.cloned(payload) or payload.value_kind == "POLYGLUE_LIST_BYTES":
            return True

        return any(self.mutable(part) for part in (payload.record_element, payload.map_value) if part is not None)

    # The fields of a record or variant case that hold a container or an array, which a generated class snapshots. A class without one is a data class.
    def captured(self, fields: tuple[NativeField, ...]) -> list[NativeField]:
        return [field for field in fields if self.cloned(field.type.optional_payload or field.type) or self.listed(field.type.optional_payload or field.type)]

    # The payload of a variant case as the one field of its class.
    @staticmethod
    def case_fields(case: NativeField) -> tuple[NativeField, ...]:
        return (replace(case, cpp_name="value"),)

    # What a snapshot class compares, hashes and prints: its own copy of a value a caller could change, and the public property of any other field.
    def held_value(self, field: NativeField) -> str:
        return f"`{self.stored(field.cpp_name)}`" if self.mutable(field.type) else f"`{field.cpp_name}`"

    @staticmethod
    def stored(name: str) -> str:
        return "stored" + name[:1].upper() + name[1:]

    # A floating point field compares its bits, so NaN equals itself and +0 differs from -0.
    def bits(self, native_type: NativeType) -> str:
        payload = native_type.optional_payload or native_type

        if payload.external in self.adapters or not payload.float_width:
            return ""

        return "?.toBits()" if native_type.optional_payload is not None else ".toBits()"

    # The profile that names types inside a variant, whose cases are nested classes that hide the types of the package with the same names.
    def nested(self) -> "KotlinProfile":
        nested = copy(self)
        nested.nesting = True
        return nested

    # The internal binding object of an interface is a private helper, so it takes the first free name instead of reserving one the module might use.
    @staticmethod
    def allocate_bindings(plan: NativePlan, names: set[str]) -> dict[str, str]:
        bindings = {}

        for interface in plan.interfaces:
            if interface.statics_of:
                continue

            candidate = f"{interface.cpp_name}Binding"
            suffix = 1

            while candidate in names:
                suffix += 1
                candidate = f"{interface.cpp_name}PolyGlueBinding{suffix if suffix > 2 else ''}"

            names.add(candidate)
            bindings[interface.cpp_name] = candidate

        return bindings

    # A derived interface's proxy and provider handle its own operations first, then each ancestor's from the direct base to the root, so one index names every operation the interface reaches.
    @staticmethod
    def operations(interface: NativeInterface) -> tuple[NativeOperation, ...]:
        return interface.operations + tuple(operation for ancestor in interface.ancestors for operation in ancestor.operations)

    # A caller passes only the words of a cancellation token, DataRef or WeakRef, so its exchange holds each argument that owns one, or a value holding one, until the call returns and the collector cannot release it during the call.
    @staticmethod
    def held(operation: NativeOperation) -> list[NativeField]:
        return [argument for argument in operation.arguments if argument.type.cancellation or argument.type.buffer or argument.type.captures_buffers or argument.type.captures_weak]

    # The stream types a JVM implementation returns, which each get an offer function that hands one item to the native stream.
    def produced_streams(self, plan: NativePlan) -> set[str]:
        return {operation.result.stream for interface in plan.interfaces if interface.implementable_in(self.language) for operation in self.operations(interface) if operation.result.stream_element is not None}

    # Each stream type the module returns, itself or through an inherited operation, has its own take function in the package's PolyGlueStreams object.
    def stream_index(self, native_type: NativeType) -> int:
        return self.streams.index(native_type.stream)

    def binding(self, native_type: NativeType | NativeInterface) -> str:
        owner = self.owner(native_type) if isinstance(native_type, NativeType) else None

        if owner is not None:
            return f"{owner.package_declaration}.{owner.bindings[native_type.cpp_name]}"

        return self.bindings[native_type.cpp_name]

    # A JNI symbol escapes each underscore of a class name as _1, so a binding renamed by a naming policy still links.
    def jni_binding(self, interface: NativeInterface) -> str:
        return self.binding(interface).replace("_", "_1")

    # Kotlin overloads compile to JVM methods, so two overloads whose parameters erase to the same JVM types cannot both exist.
    def check_erasure(self, owner: str, operations: tuple[NativeOperation, ...], span: SourceSpan) -> None:
        signatures: dict[tuple[str, tuple[str, ...]], NativeOperation] = {}

        for operation in operations:
            key = (operation.cpp_name, tuple(self.erasure(argument.type) for argument in operation.arguments))

            if key in signatures:
                raise SemanticError("KOTLIN_NAME_COLLISION", f"Kotlin overloads of {owner}.{operation.cpp_name} erase to the same JVM signature", span)

            signatures[key] = operation

    # The JVM type a Kotlin parameter erases to. An unsigned parameter makes Kotlin mangle the method name, so it keeps its Kotlin type.
    def erasure(self, native_type: NativeType) -> str:
        payload = native_type.optional_payload

        if payload is not None and (payload.boolean or payload.float_width or payload.c_name in SIGNED_TYPES):
            return f"boxed {self.type(payload)}"

        if payload is not None:
            return self.erasure(payload)

        # A callback is a Kotlin function type, which erases to the JVM function interface of its arity.
        if native_type.callback:
            owner = self.owner(native_type) or self
            return f"kotlin.jvm.functions.Function{owner.callback_arities[native_type.interface]}"

        kotlin_type = self.type(native_type)
        return kotlin_type.split("<", 1)[0]

    @staticmethod
    def validate_parameters(fields: tuple[NativeField, ...], span: SourceSpan) -> None:
        slots = len(fields) + sum(field.type.c_name in {"int64_t", "uint64_t", "double"} for field in fields)

        if slots > MAX_JVM_PARAMETER_SLOTS:
            raise SemanticError("KOTLIN_PARAMETER_LIMIT", f"Kotlin declarations may use at most {MAX_JVM_PARAMETER_SLOTS} JVM parameter slots", span)

    @staticmethod
    def reserve(name: str, names: set[str], span: SourceSpan) -> None:
        if name in names:
            raise SemanticError("KOTLIN_NAME_COLLISION", f"Kotlin type name is already used: {name}", span)

        names.add(name)

    # A file facade is a JVM class of the generated package, not a Kotlin type, so it may share a support type's simple name.
    @staticmethod
    def reserve_facade(name: str, names: set[str], span: SourceSpan) -> None:
        if name in names and name not in RESERVED_TYPES:
            raise SemanticError("KOTLIN_NAME_COLLISION", f"Kotlin type name is already used: {name}", span)

        names.add(name)

    def type(self, native_type: NativeType) -> str:
        if native_type.external in self.adapters:
            return self.adapters[native_type.external].type

        if native_type.optional_payload is not None:
            return f"{self.type(native_type.optional_payload)}?"

        if native_type.result_arguments:
            arguments = ", ".join(self.type(branch) for branch in native_type.result_arguments)
            return f"polyglue.support.kotlin.PolyGlueResult<{arguments}>"

        if native_type.c_name == "void":
            return "kotlin.Unit"

        if native_type.boolean:
            return "kotlin.Boolean"

        if native_type.record_element is not None:
            return f"kotlin.collections.List<{self.type(native_type.record_element)}>"

        if native_type.map_value is not None:
            return f"kotlin.collections.Map<{self.type(native_type.set_key)}, {self.type(native_type.map_value)}>"

        if native_type.set_key is not None:
            return f"kotlin.collections.Set<{self.type(native_type.set_key)}>"

        if native_type.identity[0] == "list":
            element = native_type.array_element or native_type.list_element
            assert element is not None
            return f"kotlin.collections.List<{self.type(element)}>"

        if native_type.array_element is not None:
            return f"kotlin.{KOTLIN_ARRAY_ELEMENTS[native_type.identity[1]]}Array"

        if native_type.value_kind:
            return "kotlin.String" if native_type.value_kind == "POLYGLUE_VALUE_UTF8" else "kotlin.ByteArray"

        if self.java_model(native_type):
            return self.java_name(native_type)

        if native_type.record or native_type.nominal or native_type.interface:
            return self.qualified(native_type, native_type.cpp_name)

        if native_type.temporal:
            return TEMPORAL_TYPES[native_type.temporal][0]

        if native_type.uuid:
            return "java.util.UUID"

        if native_type.cancellation:
            return "polyglue.support.CancellationToken"

        # A view borrows the storage of a DataRef the caller owns for the call, and a DataRef owns shared native bytes (section 12.3).
        if native_type.buffer:
            return "polyglue.support.PolyGlueData"

        # A weak reference names an implementation without keeping it alive, and lock() opens it as its interface while it lives.
        if native_type.weak_target is not None:
            return f"polyglue.support.PolyGlueWeakRef<{self.type(native_type.weak_target)}>"

        if native_type.stream_element is not None:
            return f"kotlinx.coroutines.flow.Flow<{self.type(native_type.stream_element)}>"

        return SCALAR_TYPES[native_type.c_name]

    def decode(self, native_type: NativeType, words: str, offset: str | int, references: str, exchange: str = "polyglueExchange") -> str:
        # An external type crosses as its representation, and its adapter makes the host value from what was read.
        if native_type.external in self.adapters:
            return self.adapt(native_type, self.decode(replace(native_type, external=()), words, offset, references, exchange), to_representation=False)

        handles = f", {exchange}" if self.exchanges(native_type) else ""

        # An optional callback reads its payload with the lifetime of its parameter, so a retained one is retained instead of leased.
        if native_type.optional_payload is not None and native_type.optional_payload.callback:
            payload = self.decode(native_type.optional_payload, words, f"{offset} + 1", references, exchange)
            return f"when ({words}[{offset}]) {{ 0L -> null; 1L -> {payload}; else -> throw polyglue.support.PolyGlueRuntimeError(polyglue.support.PolyGlueStatus.InvalidDescriptor) }}"

        # An optional or a result reads its tag word at the offset and its payload after it.
        if native_type.optional_payload is not None or native_type.result_arguments:
            payload = f", {references}" if self.layout.byte_slots(native_type) else ""
            return f"polyglueRead_{native_type.c_name}({words}, {offset}{payload}{handles})"

        if native_type.boolean:
            return f"polyglue.support.kotlin.decodeBoolean({words}[{offset}])"

        if native_type.float_width:
            word = f"{words}[{offset}]"
            return f"kotlin.Float.fromBits({word}.toInt())" if native_type.float_width == 32 else f"kotlin.Double.fromBits({word})"

        if native_type.record_element is not None or native_type.set_key is not None:
            return f"polyglueRead_{native_type.c_name}(polyglue.support.Values.slot({references}, {offset}){handles})"

        if native_type.array_element is not None:
            return f"polyglueRead_{native_type.c_name}(polyglue.support.Values.slot({references}, {offset}))"

        if native_type.list_element is not None:
            reader = "decodeTextList" if native_type.value_kind == "POLYGLUE_LIST_UTF8" else "decodeByteList"
            return f"polyglue.support.kotlin.{reader}(polyglue.support.Values.slot({references}, {offset}))"

        if native_type.value_kind:
            decoder = "decodeText" if native_type.value_kind == "POLYGLUE_VALUE_UTF8" else "decodeBytes"
            return f"polyglue.support.kotlin.{decoder}(polyglue.support.Values.slot({references}, {offset}))"

        if native_type.record:
            payload = f", {references}" if self.layout.byte_slots(native_type) else ""
            reader = self.java_codec("read", native_type) if self.java_model(native_type) else self.qualified(native_type, f"polyglueRead{native_type.cpp_name}")
            return f"{reader}({words}, {offset}{payload}{handles})"

        # A closure inside a value follows the exchange like an interface reference.
        if native_type.callback and native_type.lifetime == "stored":
            return f"{self.binding(native_type)}.read({words}, {offset}, {exchange})"

        # A Kotlin caller adopts the owner token of a returned callback. An implementation keeps a retained one until the collector frees it, and any other is a lease for the call.
        if native_type.callback:
            return f"{self.binding(native_type)}.{CALLBACK_READS.get(native_type.lifetime, 'lease')}({words}, {offset})"

        # The exchange decides the ownership: a caller adopts the owner token of a result, and an implementation retains a reference lent for the call.
        if native_type.interface:
            return f"{self.binding(native_type)}.read({words}, {offset}, {exchange})"

        # A Kotlin caller owns the returned stream source, and the flow subscribes to it when it is collected.
        if native_type.stream_element is not None:
            return f"PolyGlueStreams.flow{self.stream_index(native_type)}({words}.copyOfRange({offset}, {offset} + 4))"

        # A token reaches a Kotlin implementation lent for the call, and the implementation retains it to observe longer.
        if native_type.cancellation:
            return f"polyglue.support.CancellationToken.lease({words}, {offset})"

        # Kotlin only calls operations with buffers, so a DataRef it receives is an owner token native code transferred or retained for it.
        if native_type.data_ref:
            return f"polyglue.support.PolyGlueData.adopt({words}, {offset})"

        # A Kotlin caller adopts the weak ticket a call returned, and locking it opens the owner as its interface.
        if native_type.weak_target is not None:
            return f"polyglue.support.PolyGlueWeakRef.adopt({words}, {offset}, {self.weak_opener(native_type)})"

        if native_type.temporal:
            return f"polyglue.support.kotlin.decode{TEMPORAL_TYPES[native_type.temporal][1]}({words}[{offset}])"

        # The two words are bytes 0 to 7 and 8 to 15 in network order, which are exactly the most and least significant bits of java.util.UUID.
        if native_type.uuid:
            return f"java.util.UUID({words}[{offset}], {words}[{offset} + 1])"

        if native_type.nominal:
            return self.nominal_from(native_type, f"{words}[{offset}]", word=True)

        return f"{words}[{offset}].to{self.type(native_type).removeprefix('kotlin.')}()"

    # One direction of the user adapter of an external type, which turns any exception it throws into a conversion failure.
    def adapt(self, native_type: NativeType, value: str, *, to_representation: bool) -> str:
        adapter = self.adapters[native_type.external].adapter
        assert adapter is not None
        function = adapter.to_representation if to_representation else adapter.from_representation
        return f"polyglue.support.ExternalConversion.run {{ {adapter.type}.{function}({value}) }}"

    # A value that holds interface references or shared bytes takes the call's exchange, which decides whether they are lent, adopted, retained or transferred.
    @staticmethod
    def exchanges(native_type: NativeType) -> bool:
        return native_type.captures_owners

    # An implementation that receives or returns such values decodes and encodes them through its own exchange.
    def provides_values(self, operation: NativeOperation) -> bool:
        return any(self.exchanges(item) for item in (operation.result, *(argument.type for argument in operation.arguments)))

    # A DataRef or WeakRef inside a record, an optional, a result or a list follows the exchange: a caller adopts what native code returned, and an implementation retains what its caller lent.
    def decode_field(self, native_type: NativeType, words: str, offset: str | int, references: str, exchange: str = "polyglueExchange") -> str:
        if native_type.data_ref:
            return f"polyglue.support.PolyGlueData.fromWords({words}, {offset}, {exchange})"

        if native_type.weak_target is not None:
            return f"polyglue.support.PolyGlueWeakRef.fromWords({words}, {offset}, {exchange}, {self.weak_opener(native_type)})"

        return self.decode(native_type, words, offset, references, exchange)

    # A DataRef or WeakRef inside a record, an optional, a result or a list follows the exchange: a caller lends it for the call, and an implementation transfers a new owner or weak ticket that the glue releases after its caller retains what it keeps.
    def encode_field(self, native_type: NativeType, value: str, words: str, offset: str | int, references: str, failure: str, exchange: str = "polyglueExchange") -> str:
        if native_type.data_ref:
            return f"polyglue.support.PolyGlueData.toWords({value}, {exchange}).copyInto({words}, {offset})"

        if native_type.weak_target is not None:
            return f"polyglue.support.PolyGlueWeakRef.toWords({value}, {exchange}).copyInto({words}, {offset})"

        return self.encode(native_type, value, words, offset, references, failure, exchange)

    # The arguments a Kotlin closure receives, which borrow views and retain a DataRef like any Kotlin implementation.
    def decoded_arguments(self, operation: NativeOperation, words: str, references: str) -> str:
        return ", ".join(self.receive(argument.type, words, offset, references) for argument, offset in self.layout.fields(operation.arguments))

    def needs_failure_status(self, native_type: NativeType) -> bool:
        return any(kind == "POLYGLUE_VALUE_UTF8" or kind.startswith("POLYGLUE_LIST_") for _, _, kind in self.layout.byte_slots(native_type))

    # A JVM implementation borrows a view for its call, which the runtime revokes when the call returns, and retains a DataRef its caller lent, so it may keep the DataRef.
    def receive(self, native_type: NativeType, words: str, offset: str | int, references: str, exchange: str = "polyglueExchange") -> str:
        if native_type.data_ref:
            return f"polyglue.support.PolyGlueData.retained({words}, {offset})"

        if native_type.buffer:
            return f"polyglue.support.PolyGlueData.borrowed({words}, {offset})"

        if native_type.weak_target is not None:
            return f"polyglue.support.PolyGlueWeakRef.retained({words}, {offset}, {self.weak_opener(native_type)})"

        return self.decode(native_type, words, offset, references, exchange)

    # Locking a weak reference adopts the new owner token as the interface it names.
    def weak_opener(self, native_type: NativeType) -> str:
        assert native_type.weak_target is not None
        return f"{{ polyglueOwner -> {self.binding(native_type.weak_target)}.adopt(polyglueOwner, 0) }}"

    # A DataRef a JVM implementation returns hands its native caller a new reference, which the glue releases after the caller retains what it keeps.
    def hand_back(self, native_type: NativeType, value: str, words: str, offset: str | int, references: str, failure: str, exchange: str = "polyglueExchange") -> str:
        if native_type.data_ref or native_type.weak_target is not None:
            return self.transfer_data(value, words, offset)

        encoded = self.encode(native_type, value, words, offset, references, failure, exchange)
        return self.encode_scope(encoded, exchange) if self.expects(native_type) else encoded

    # A result that holds references among other parts can fail after some of them were transferred, so its exchange releases those when the rest fails to encode.
    @staticmethod
    def encode_scope(encoded: str, exchange: str) -> str:
        return f"{exchange}.encode {{ {encoded} }}"

    # Whether a value holds owner tokens among other parts that can fail. A value that is one token itself has nothing left to fail once it crossed.
    def expects(self, native_type: NativeType) -> bool:
        return self.exchanges(native_type) and not native_type.owner_token

    # Decodes a result a native call returned. Its exchange takes every owner token of a composite result before an adapter or a check can fail.
    def take(self, native_type: NativeType, words: str, references: str) -> str:
        decoded = self.decode(native_type, words, 0, references)
        return self.adopt_scope(self.expect(native_type, words, "0", references), decoded) if self.expects(native_type) else decoded

    @staticmethod
    def adopt_scope(expected: str, decoded: str) -> str:
        return f"polyglueExchange.adopt({{ {expected} }}, {{ {decoded} }})"

    # The statements that make the exchange expect every owner token of a value, in the order its decoder reads them.
    def expect(self, native_type: NativeType, words: str, offset: str, references: str, depth: int = 0) -> str:
        native_type = replace(native_type, external=())

        if native_type.data_ref:
            return self.statement(f"polyglueExchange.expectData({words}, {offset})")

        if native_type.weak_target is not None:
            return self.statement(f"polyglueExchange.expectWeak({words}, {offset})")

        if native_type.interface:
            return self.statement(f"polyglueExchange.expectProvider({words}, {offset})")

        branches = ((1, native_type.optional_payload),) if native_type.optional_payload is not None else tuple(enumerate(native_type.result_arguments))

        if branches:
            return self.separator.join(self.expect_case(tag, payload, words, offset, references, depth) for tag, payload in branches if payload is not None and self.exchanges(payload))

        if native_type.record:
            payload = f", {references}" if self.layout.byte_slots(native_type) else ""
            return self.statement(f"{self.record_expectation(native_type)}({words}, {offset}{payload}, polyglueExchange)")

        # A list holds one element per entry, and a map holds a key, which never owns anything, followed by its value.
        element = native_type.record_element or native_type.map_value
        assert element is not None
        width = self.layout.width(element) if native_type.record_element is not None else self.layout.entry_width(native_type)
        slots = [slot[0] for slot in self.layout.byte_slots(element)] if native_type.record_element is not None else self.layout.entry_slots(native_type)
        start = 0 if native_type.map_value is None else self.layout.width(native_type.set_key)
        element_words, element_bytes = f"polyglueWords{depth}", f"polyglueBytes{depth}"
        expected = self.expect(element, element_words, str(start), element_bytes, depth + 1)
        return self.statement(f"polyglueExchange.expectElements({references}, {offset}, {width}, {self.slot_array(slots)}, {self.element_scope(element_words, element_bytes, expected)})")

    # The payload of an optional, a result or a variant case, whose tag word says whether it crossed.
    def expect_case(self, tag: int, payload: NativeType, words: str, offset: str, references: str, depth: int = 0) -> str:
        return f"if ({words}[{offset}] == {tag}L) {{ {self.expect(payload, words, f'{offset} + 1', references, depth)} }}"

    # Kotlin separates the statements of one line, and Java ends each one.
    separator = "; "

    @staticmethod
    def statement(call: str) -> str:
        return call

    @staticmethod
    def slot_array(slots: list[int]) -> str:
        return f"kotlin.intArrayOf({', '.join(str(slot) for slot in slots)})"

    @staticmethod
    def element_scope(words: str, references: str, expected: str) -> str:
        used = [name if name in expected else "_" for name in (words, references)]
        return f"{{ {', '.join(used)} -> {expected} }}"

    # The function that expects the owner tokens of a record or variant, next to its reader and writer.
    def record_expectation(self, native_type: NativeType) -> str:
        return self.java_codec("expect", native_type) if self.java_model(native_type) else self.qualified(native_type, f"polyglueExpect{native_type.cpp_name}")

    @staticmethod
    def transfer_data(value: str, words: str, offset: str | int) -> str:
        return f"{value}.transfer().copyInto({words}, {offset})"

    def encode(self, native_type: NativeType, value: str, words: str, offset: str | int, references: str, failure: str, exchange: str = "polyglueExchange") -> str:
        # An external type crosses as its representation, which its adapter makes from the host value.
        if native_type.external in self.adapters:
            return self.encode(replace(native_type, external=()), self.adapt(native_type, value, to_representation=True), words, offset, references, failure, exchange)

        handles = f", {exchange}" if self.exchanges(native_type) else ""

        if native_type.optional_payload is not None or native_type.result_arguments:
            payload = f", {references}" if self.layout.byte_slots(native_type) else ""

            if self.needs_failure_status(native_type):
                payload += f", {failure}"

            return f"polyglueWrite_{native_type.c_name}({value}, {words}, {offset}{payload}{handles})"

        if native_type.boolean:
            return f"{words}[{offset}] = if ({value}) 1L else 0L"

        if native_type.float_width:
            bits = f"{value}.toRawBits()"
            return f"{words}[{offset}] = {bits}.toUInt().toLong()" if native_type.float_width == 32 else f"{words}[{offset}] = {bits}"

        if native_type.record_element is not None or native_type.set_key is not None:
            return f"{references}[{offset}] = polyglueWrite_{native_type.c_name}({value}, {failure}{handles})"

        if native_type.array_element is not None:
            if native_type.identity[0] == "list":
                return f"{references}[{offset}] = polyglueWrite_{native_type.c_name}({value}, {failure})"

            return f"{references}[{offset}] = polyglueWrite_{native_type.c_name}({value})"

        if native_type.list_element is not None:
            writer = "encodeTextList" if native_type.value_kind == "POLYGLUE_LIST_UTF8" else "encodeByteList"
            return f"{references}[{offset}] = polyglue.support.kotlin.{writer}({value}, {failure})"

        if native_type.value_kind:
            encoded = f"polyglue.support.kotlin.encodeText({value}, {failure})" if native_type.value_kind == "POLYGLUE_VALUE_UTF8" else value
            return f"{references}[{offset}] = {encoded}"

        if native_type.record:
            payload = f", {references}" if self.layout.byte_slots(native_type) else ""

            if self.java_model(native_type):
                models = self.java_owner(native_type)
                assert models is not None
                failures = f", {failure}" if models.needs_failure_status(native_type) else ""
                return f"{self.java_codec('write', native_type)}({value}, {words}, {offset}{payload}{failures}{handles})"

            if self.needs_failure_status(native_type):
                payload += f", {failure}"

            return f"{self.qualified(native_type, f'polyglueWrite{native_type.cpp_name}')}({value}, {words}, {offset}{payload}{handles})"

        # A Kotlin implementation's flow is pumped into a new native stream, whose source ticket native code takes over.
        if native_type.stream_element is not None:
            return f"polyglue.support.kotlin.StreamProducer.produce({value}, PolyGlueStreams::offer{self.stream_index(native_type)}).copyInto({words}, {offset})"

        # A Kotlin implementation transfers an owner token for the closure it returns.
        if native_type.callback and native_type.lifetime == "returned":
            return f"{self.binding(native_type)}.transfer({value}).copyInto({words}, {offset})"

        # A closure inside a value follows the exchange like an interface reference.
        if native_type.callback and native_type.lifetime == "stored":
            return f"{self.binding(native_type)}.write({value}, {exchange}).copyInto({words}, {offset})"

        # A Kotlin caller lends a closure for the call, and native code retains it when its parameter keeps it.
        if native_type.callback:
            return f"{self.binding(native_type)}.lend({value}, {exchange}).copyInto({words}, {offset})"

        # The exchange decides the ownership: a caller lends a reference until the call returns, and an implementation transfers an owner token for its result.
        if native_type.interface:
            return f"{self.binding(native_type)}.write({value}, {exchange}).copyInto({words}, {offset})"

        # A Kotlin caller lends its token for the call, and the runtime retains it when the operation keeps observing. A DataRef or view is lent the same way, and native code retains a DataRef it keeps. The call's exchange holds the owner of these words until the call returns.
        if native_type.cancellation or native_type.buffer or native_type.weak_target is not None:
            return f"{value}.borrow().copyInto({words}, {offset})"

        if native_type.temporal:
            return f"{words}[{offset}] = polyglue.support.kotlin.encode{TEMPORAL_TYPES[native_type.temporal][1]}({value})"

        if native_type.uuid:
            return f"{value}.let {{ polyglueUuid -> {words}[{offset}] = polyglueUuid.mostSignificantBits; {words}[{offset} + 1] = polyglueUuid.leastSignificantBits }}"

        if native_type.nominal:
            return f"{words}[{offset}] = {self.nominal_raw(native_type, value)}.toUInt().toLong()"

        return f"{words}[{offset}] = {value}.toLong()"

    # The Java profile of the module that declares a type, when Java owns the models of that module.
    def java_owner(self, native_type: NativeType) -> "KotlinProfile | None":
        return (self.owner(native_type) or self).models

    # A type under the name this profile declares it with. Another profile of the module can name a generic instance differently.
    def declared(self, native_type: NativeType) -> NativeType:
        return replace(native_type, cpp_name=self.instance_names().get(native_type.c_name, native_type.cpp_name))

    # A record, variant, enum or flags value of a module whose models Java owns is the Java class.
    def java_model(self, native_type: NativeType) -> bool:
        return bool(native_type.record or native_type.nominal) and self.java_owner(native_type) is not None

    def java_name(self, native_type: NativeType) -> str:
        models = self.java_owner(native_type)
        assert models is not None
        return f"{models.kotlin_package}.{models.type(models.declared(native_type))}"

    # The Java codecs of the module that declares a model read and write it, so Kotlin calls them instead of declaring its own.
    def java_codec(self, prefix: str, native_type: NativeType) -> str:
        models = self.java_owner(native_type)
        assert models is not None
        return f"{models.kotlin_package}.PolyGlueCodecs.{models.codec(prefix, models.declared(native_type))}"

    # The raw value of an enum or flags value: an Int for an enum and a UInt for Kotlin flags, which Kotlin reads as a property, and an Int a Java model returns from rawValue().
    def nominal_raw(self, native_type: NativeType, value: str) -> str:
        return f"{value}.rawValue()" if self.java_model(native_type) else f"{value}.rawValue"

    # The raw value as the Int a scalar array holds.
    def nominal_int(self, native_type: NativeType, value: str) -> str:
        raw = self.nominal_raw(native_type, value)
        return f"{raw}.toInt()" if native_type.nominal == "flags" and not self.java_model(native_type) else raw

    # The enum or flags value of a Long word or of an Int. Kotlin flags take a UInt, and every other conversion takes an Int.
    def nominal_from(self, native_type: NativeType, value: str, *, word: bool = False) -> str:
        conversion = "fromBits" if native_type.nominal == "flags" else "fromRawValue"
        unsigned = native_type.nominal == "flags" and not self.java_model(native_type)

        if unsigned:
            return f"{self.type(native_type)}.{conversion}({value}.toUInt())"

        return f"{self.type(native_type)}.{conversion}({value}.toInt())" if word else f"{self.type(native_type)}.{conversion}({value})"

    @staticmethod
    def array_element(array: NativeType) -> str:
        return KOTLIN_ARRAY_ELEMENTS[array.identity[1]]
