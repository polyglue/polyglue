import re
from collections.abc import Iterable
from dataclasses import replace

from jinja2 import Environment

from polyglue.dart_profile import TYPES, WEB_SUPPORT, DartProfile
from polyglue.dart_type_names import DartTypeNames
from polyglue.instance_naming import InstanceNaming
from polyglue.native_field import NativeField
from polyglue.native_interface import NativeInterface
from polyglue.native_operation import NativeOperation
from polyglue.native_plan import NativePlan
from polyglue.native_record import NativeRecord
from polyglue.native_type import NativeType
from polyglue.output_files import add_output_file

# The libraries a web file needs only for some shapes of its types, with the names that prove it reads them.
OPTIONAL_LIBRARIES = {"dart:js_interop": re.compile(r"\bJS[A-Z]\w*|\.to(?:JS|Dart)"), "dart:typed_data": re.compile(r"\b(?:Uint|Int|Float)\d+List\b"), "package:polyglue_support/value_lists.dart": re.compile(r"\bpolyglueList\.")}


class DartWebProfile:
    """Generates the Dart Web implementation, which reaches the same WASM core through the generated JavaScript bundle with the public API of the native package."""

    def __init__(self, profile: DartProfile, plan: NativePlan) -> None:
        # Dart and JavaScript have no generic records, so both name each concrete instance after its C name, such as BoxInt32 for Box<int32>.
        plan = DartTypeNames.plan(InstanceNaming.plan(plan))
        self.profile = profile
        self.records = self.profile.records | {record.type.c_name: record for record in plan.records}
        self.interfaces = self.profile.interfaces | {interface.c_name: interface for interface in plan.interfaces}
        # A record or interface of another module crosses through the bridge of its own module, whose JavaScript module exports its class.
        self.modules = {native_type.interface or native_type.c_name: ".".join(item.module) for item in plan.imports for native_type in item.types}

    # The element of a list, which crosses as a JavaScript array, or of a scalar array, which crosses as a typed array.
    @staticmethod
    def element(native_type: NativeType) -> NativeType | None:
        return native_type.list_element or native_type.record_element or native_type.array_element

    # A list crosses element by element, while a scalar array other than a list is one JavaScript typed array.
    @staticmethod
    def sequence(native_type: NativeType) -> bool:
        return native_type.identity[0] == "list" or native_type.list_element is not None or native_type.record_element is not None

    # The types a value holds: the element of a list, array or stream, the key of a set, the key and value of a map, and the success and error of a Result.
    @staticmethod
    def children(native_type: NativeType) -> list[NativeType]:
        element = DartWebProfile.element(native_type)
        return [child for child in (element, native_type.stream_element, native_type.set_key, native_type.map_value, *native_type.result_arguments) if child is not None and child.c_name != "void"]

    # Every value a type holds, so the declarations of nested records and enums are imported.
    @staticmethod
    def leaves(native_type: NativeType) -> list[NativeType]:
        payload = native_type.optional_payload or native_type
        weak = [payload.weak_target] if payload.weak_target is not None else []
        return [payload, *weak, *(leaf for child in DartWebProfile.children(payload) for leaf in DartWebProfile.leaves(child))]

    def render(self, environment: Environment, plan: NativePlan) -> dict[str, bytes]:
        plan = DartTypeNames.plan(InstanceNaming.plan(plan))
        record_template = environment.get_template("dart/record.dart.jinja")
        variant_template = environment.get_template("dart/variant.dart.jinja")
        alias_template = environment.get_template("dart/alias.dart.jinja")
        callback_template = environment.get_template("dart/callback.dart.jinja")
        interface_template = environment.get_template("dart/web/interface.dart.jinja")
        members = plan.enum_member_names
        files = {f"dart/lib/src/web/{self.profile.file('service_registry')}": environment.get_template("dart/web/bindings.dart.jinja").render(web=self, plan=plan).encode("utf-8")}

        for record in plan.records:
            template = variant_template if record.type.variant else record_template
            add_output_file(files, f"dart/lib/src/web/{self.profile.file(record.type.c_name)}", template.render(record=record, profile=self.profile, web=self, members=members), self.profile.span)

        for alias in plan.aliases:
            add_output_file(files, f"dart/lib/src/web/{self.profile.file(alias.c_name)}", alias_template.render(alias=alias, profile=self.profile, web=self), self.profile.span)

        for interface in plan.interfaces:
            template = callback_template if interface.callback else interface_template
            add_output_file(files, f"dart/lib/src/web/{self.profile.file(interface.c_name)}", template.render(interface=interface, profile=self.profile, web=self, plan=plan), self.profile.span)

        return self.profile.type_names.files({path: DartWebProfile.prune(contents.decode("utf-8")).encode("utf-8") for path, contents in files.items()})

    # A conversion can do without the library its type names on native platforms, so an import nothing in the file reads is left out.
    @staticmethod
    def prune(text: str) -> str:
        for library, names in OPTIONAL_LIBRARIES.items():
            if names.search(text) is None:
                text = re.sub(rf"^import '{re.escape(library)}'(?: as \w+)?;\n", "", text, flags=re.MULTILINE)

        return re.sub(r"\n{3,}", "\n\n", text)

    # A web record or interface sits next to the other web declarations, while enums and flags are shared with the native package. A call-only interface lives in the library of its topmost call-only ancestor, and a declaration of another module lives in that module's package.
    def source(self, name: str) -> str:
        owner = self.profile.external.get(name)
        library = self.profile.adapter_root(self.interfaces[name]).c_name if name in self.interfaces else name
        web = name in self.interfaces or name in self.records

        if owner is not None:
            return f"package:{owner.package}/src/{'web/' if web else ''}{owner.file(library)}"

        return self.profile.file(library) if web else f"../{self.profile.file(library)}"

    # The bridge a value crosses through: the bridge of the calling module, or for a record or interface of another module the bridge of that module.
    def bridge(self, native_type: NativeType) -> str:
        module = self.modules.get(native_type.interface or native_type.c_name)
        return "bridge" if module is None else f"PolyGlue.bridge('{module}')"

    # The libraries of the interfaces a module offers as services, once each.
    def service_sources(self, plan: NativePlan) -> list[str]:
        return sorted({self.source(interface.c_name) for interface in DartWebProfile.services(plan)})

    # The library of an interface holds the members of its call-only hierarchy, so its imports cover every operation they declare or inherit, the base each extends or implements and the derived interfaces a reference may become.
    def library_imports(self, interface: NativeInterface) -> list[str]:
        members = self.profile.adapter_members(interface)
        library = self.profile.adapter_library(interface)
        derived = [other for member in members if not DartProfile.inherits_foreign(member) for other in self.profile.bound(member)]
        related = [self.source(other.c_name) for member in members for other in (*member.ancestors[:1], *member.ancestors[-1:] * DartProfile.inherits_foreign(member), *self.profile.adopted(member))]
        related += [self.source(other.c_name) for other in derived]
        own = self.source(interface.c_name)
        types = self.operation_types(library)
        return sorted({*self.imports(types), *self.external_imports(types), *related} - {own})

    # A web record imports the scalar helpers only when its class checks a range or compares floating-point values.
    def checks_scalars(self, record: NativeRecord) -> bool:
        payloads = [payload for payload in (field.type.optional_payload or field.type for field in record.fields) if not DartWebProfile.children(payload)]
        return any((payload.float_width and payload.external not in self.profile.adapters) or self.profile.validate(payload, "value") != "value" for payload in payloads)

    # A variant imports the scalar helpers only when a case constructor checks a range.
    def validates(self, types: Iterable[NativeType]) -> bool:
        return any(not DartWebProfile.children(payload) and self.profile.validate(payload, "value") != "value" for payload in (native_type.optional_payload or native_type for native_type in types))

    # The support files a web file names, with the web cancellation types in place of the native ones.
    def support_imports(self, types: Iterable[NativeType]) -> list[str]:
        listed = list(types)
        names = DartProfile.type_imports(listed) + DartProfile.value_result_imports(listed)
        foreign = any(self.bridge(leaf) != "bridge" for native_type in listed for leaf in DartWebProfile.leaves(native_type))
        return [WEB_SUPPORT.get(name, name) for name in names] + (["web_polyglue"] if foreign else [])

    # The support files a callback's function type names, which converts nothing itself.
    def callback_imports(self, types: Iterable[NativeType]) -> list[str]:
        listed = list(types)
        return [WEB_SUPPORT.get(name, name) for name in self.profile.named_imports(listed) + DartProfile.value_result_imports(listed)]

    # The support files of an interface library: those its values need, and the weak reference when a member is a weak target, whose weaken function the library declares.
    def interface_support(self, interface: NativeInterface, types: Iterable[NativeType], weak_targets: set[str]) -> list[str]:
        weak = {"web_weak_ref"} if self.weakens(interface, weak_targets) else set()
        return sorted({*self.support_imports(types), *weak})

    def weakens(self, interface: NativeInterface, weak_targets: set[str]) -> bool:
        return any(member.c_name in weak_targets for member in self.profile.adapter_members(interface))

    @staticmethod
    def services(plan: NativePlan) -> list[NativeInterface]:
        return [interface for interface in plan.interfaces if not interface.pure_static and not interface.callback]

    def imports(self, types: Iterable[NativeType]) -> list[str]:
        payloads = [leaf for native_type in types for leaf in DartWebProfile.leaves(native_type)]
        names = {payload.c_name for payload in payloads if (payload.record or payload.nominal) and payload.external not in self.profile.adapters} | {payload.interface for payload in payloads if payload.interface}
        return sorted({self.source(name) for name in names})

    # A file that converts adapted external types imports each host type, adapter and representation, and the conversion that reports an adapter failure.
    def external_imports(self, types: Iterable[NativeType]) -> list[str]:
        types = list(types)
        adapted = [leaf for native_type in types for leaf in DartWebProfile.leaves(native_type) if leaf.external in self.profile.adapters]

        if not adapted:
            return []

        mappings = [self.profile.adapters[leaf.external] for leaf in adapted]
        libraries = {uri for mapping in mappings for uri in (*mapping.references, *mapping.adapter.references)}
        representations = {self.source(leaf.c_name) for leaf in adapted if leaf.record or leaf.nominal} - set(self.imports(types))
        return sorted(libraries | representations | {"package:polyglue_support/external_conversion.dart"})

    @staticmethod
    def binary(types: Iterable[NativeType]) -> bool:
        return any(leaf.value_kind == "POLYGLUE_VALUE_BYTES" or (leaf.array_element is not None and not DartWebProfile.sequence(leaf)) for native_type in types for leaf in DartWebProfile.leaves(native_type))

    # The types an interface's operations name, with those of each callback they hold, which the interface file converts.
    def operation_types(self, interface: NativeInterface) -> list[NativeType]:
        types = [native_type for operation in (*interface.operations, *interface.statics) for native_type in (operation.result, *(argument.type for argument in operation.arguments))]
        return self.crossing(types)

    # The types a file converts when values of the given types cross: the types themselves, then the arguments and result of each callback they hold, whose function the same file wraps.
    def crossing(self, types: Iterable[NativeType]) -> list[NativeType]:
        crossed = list(types)
        entered: set[str] = set()

        for native_type in crossed:
            for leaf in DartWebProfile.leaves(native_type):
                if leaf.callback and leaf.interface not in entered:
                    entered.add(leaf.interface)
                    operation = self.interfaces[leaf.interface].operations[0]
                    crossed += [operation.result, *(argument.type for argument in operation.arguments)]

        return crossed

    # The declarations a record or variant names or converts, without its own file.
    def record_imports(self, record: NativeRecord, types: Iterable[NativeType]) -> list[str]:
        crossed = self.crossing(types)
        return [uri for uri in [*self.imports(crossed), *self.external_imports(crossed)] if uri != self.source(record.type.c_name)]

    @staticmethod
    def static_function(interface: NativeInterface, operation: NativeOperation) -> str:
        return f"polyglueWebStatic{interface.cpp_name}{operation.cpp_name[:1].upper()}{operation.cpp_name[1:]}"

    # The JavaScript constructor takes the fields without a default in order, then one options object with the omittable ones.
    @staticmethod
    def positional(fields: Iterable[NativeField]) -> list[NativeField]:
        return [field for field in fields if not field.omittable]

    @staticmethod
    def named(fields: Iterable[NativeField]) -> list[NativeField]:
        return [field for field in fields if field.omittable]

    def to_js(self, native_type: NativeType, value: str, depth: int = 0) -> str:
        if native_type.external in self.profile.adapters:
            converted = f"converted{depth + 1}"
            representation = replace(native_type, external=())
            adapted = self.profile.adapt(native_type, value, to_representation=True)
            return f"switch (representationValue<{self.profile.type(representation)}>({adapted})) {{ final {converted} => {self.to_js(representation, converted, depth + 1)} }}"

        if native_type.optional_payload is not None:
            present = f"present{depth + 1}"
            return f"switch ({value}) {{ final {present}? => {self.to_js(native_type.optional_payload, present, depth + 1)}, null => null }}"

        # A Result is the JavaScript object { ok: true, value } or { ok: false, error }, with no value when it succeeds with nothing.
        if native_type.result_arguments:
            success, failure = native_type.result_arguments
            outcome = f"outcome{depth + 1}"
            value_entry = "" if success.c_name == "void" else f", 'value': {self.to_js(success, outcome + '.value', depth + 1)}"
            return f"switch ({value}) {{ final {outcome} when {outcome}.isSuccess => bridge.options({{'ok': true.toJS{value_entry}}}), final {outcome} => bridge.options({{'ok': false.toJS, 'error': {self.to_js(failure, outcome + '.error', depth + 1)}}}) }}"

        if native_type.map_value is not None and native_type.set_key is not None:
            entry = f"entry{depth + 1}"
            return f"bridge.map(<JSAny?>[for (final {entry} in {value}.entries) ...[{self.to_js(native_type.set_key, entry + '.key', depth + 1)}, {self.to_js(native_type.map_value, entry + '.value', depth + 1)}]].toJS)"

        if native_type.set_key is not None:
            item = f"item{depth + 1}"
            return f"bridge.set(<JSAny?>[for (final {item} in {value}) {self.to_js(native_type.set_key, item, depth + 1)}].toJS)"

        element = DartWebProfile.element(native_type)

        if element is not None and DartWebProfile.sequence(native_type):
            item = f"item{depth + 1}"
            return f"<JSAny?>[for (final {item} in {value}) {self.to_js(element, item, depth + 1)}].toJS"

        if element is not None and element.boolean:
            flag = f"flag{depth + 1}"
            return f"Uint8List.fromList([for (final {flag} in {value}) {flag} ? 1 : 0]).toJS"

        if element is not None and self.profile.type(element) == "BigInt":
            return f"bridge.bigints({value}, {TYPES[element.c_name][1]})"

        if native_type.record:
            return f"polyglueWebWrite{native_type.cpp_name}({self.bridge(native_type)}, {value})"

        # A callback crosses as a JavaScript function that converts its arguments and result, and reports the error the Dart function throws.
        if native_type.callback:
            operation = self.interfaces[native_type.interface].operations[0]
            names = [f"level{depth + 1}Argument{index}" for index in range(1, len(operation.arguments) + 1)]
            parameters = ", ".join(f"JSAny? {name}" for name in names)
            arguments = ", ".join(self.from_js(argument.type, name, depth + 1) for argument, name in zip(operation.arguments, names, strict=True))
            answer = f"result{depth + 1}"
            body = f"{value}({arguments});" if operation.result.c_name == "void" else f"final {answer} = {value}({arguments}); return {self.to_js(operation.result, answer, depth + 1)};"
            return f"(({parameters}) {{ try {{ bridge.ensureOpen(); {body} }} catch (error) {{ bridge.fail(error); }} }}).toJS"

        if native_type.interface:
            return f"polyglueWebLend{self.interfaces[native_type.interface].cpp_name}({self.bridge(native_type)}, {value})"

        # A date is a JavaScript PolyGlueDate, and a timestamp and a duration are exact BigInt microseconds and nanoseconds.
        if native_type.temporal == "date":
            return f"bridge.construct('PolyGlueDate', [{value}.year.toJS, {value}.month.toJS, {value}.day.toJS])"

        if native_type.temporal == "timestamp":
            return f"bridge.bigint({value}.microsecondsSinceEpoch)"

        # A Dart implementation returns a stream as the JavaScript AsyncIterable the bundle reads.
        if native_type.stream_element is not None:
            item = f"item{depth + 1}"
            return f"bridge.iterable({value}, ({item}) => {self.to_js(native_type.stream_element, item, depth + 1)})"

        # A buffer crosses as the JavaScript PolyGlueData it wraps, so the bytes are never copied.
        if native_type.buffer:
            return f"{value}.jsData"

        # A weak reference crosses as the JavaScript PolyGlueWeakRef it wraps.
        if native_type.weak_target is not None:
            return f"{value}.jsWeak"

        # A token crosses as the AbortSignal of its source, which the generated JavaScript bundle observes.
        if native_type.cancellation:
            return f"{value}.abortSignal"

        # A uuid crosses as its canonical lowercase text.
        if native_type.uuid:
            return f"{value}.toString().toJS"

        if native_type.temporal:
            return f"bridge.bigint({value}.nanoseconds)"

        if native_type.nominal == "flags":
            return f"{value}.bits.toJS"

        if native_type.nominal:
            return f"{value}.rawValue.toJS"

        if self.profile.type(native_type) == "BigInt":
            return f"bridge.bigint({value})"

        return f"{value}.toJS"

    def from_js(self, native_type: NativeType, value: str, depth: int = 0) -> str:
        if native_type.external in self.profile.adapters:
            representation = self.from_js(replace(native_type, external=()), value, depth)
            return self.profile.adapt(native_type, f"representationValue({representation})", to_representation=False)

        # A Dart implementation keeps the AbortSignal the JavaScript bundle passes as its token.
        if native_type.cancellation:
            return f"CancellationToken.received({value} as JSObject)"

        if native_type.optional_payload is not None:
            present = f"present{depth + 1}"
            return f"switch ({value}) {{ final {present}? => {self.from_js(native_type.optional_payload, present, depth + 1)}, null => null }}"

        if native_type.result_arguments:
            success, failure = native_type.result_arguments
            outcome = f"outcome{depth + 1}"
            result = self.profile.type(native_type)
            payload = f"bridge.field({outcome}, 'value')"
            error = f"bridge.field({outcome}, 'error')"
            succeeded = f"{result}.success()" if success.c_name == "void" else f"{result}.success({self.from_js(success, payload, depth + 1)})"
            return f"switch ({value} as JSObject) {{ final {outcome} when (bridge.field({outcome}, 'ok') as JSBoolean).toDart => {succeeded}, final {outcome} => {result}.failure({self.from_js(failure, error, depth + 1)}) }}"

        if native_type.map_value is not None and native_type.set_key is not None:
            key = f"key{depth + 1}"
            entry = f"value{depth + 1}"
            return f"{{for (final ({key}, {entry}) in bridge.entries({value})) {self.from_js(native_type.set_key, key, depth + 1)}: {self.from_js(native_type.map_value, entry, depth + 1)}}}"

        if native_type.set_key is not None:
            item = f"item{depth + 1}"
            return f"{{for (final {item} in bridge.items({value})) {self.from_js(native_type.set_key, item, depth + 1)}}}"

        element = DartWebProfile.element(native_type)

        if element is not None and DartWebProfile.sequence(native_type):
            item = f"item{depth + 1}"
            return f"[for (final {item} in ({value} as JSArray<JSAny?>).toDart) {self.from_js(element, item, depth + 1)}]"

        if element is not None and element.boolean:
            flag = f"flag{depth + 1}"
            return f"[for (final {flag} in ({value} as JSUint8Array).toDart) {flag} != 0]"

        if element is not None and self.profile.type(element) == "BigInt":
            return f"bridge.dartBigInts({value})"

        if element is not None:
            typed = self.profile.type(native_type)
            return f"{typed}.fromList(({value} as JS{typed.removesuffix('List')}Array).toDart)"

        if native_type.buffer:
            return f"PolyGlueData.wrap({value} as JSObject)"

        # Locking a JavaScript PolyGlueWeakRef returns a JavaScript reference, which Dart takes over as the interface it names.
        if native_type.weak_target is not None:
            return f"PolyGlueWeakRef.wrap({self.bridge(native_type.weak_target)}, {value} as JSObject, (owner, locked) => polyglueWebAdopt{self.interfaces[native_type.weak_target.interface].cpp_name}(owner, locked))"

        # A Dart implementation receives a native callback as the JavaScript function the bundle lends, and a failure of the call reaches it as a PolyGlueError.
        if native_type.callback:
            operation = self.interfaces[native_type.interface].operations[0]
            names = [f"level{depth + 1}Argument{index}" for index in range(1, len(operation.arguments) + 1)]
            parameters = ", ".join(f"{self.profile.type(argument.type)} {name}" for argument, name in zip(operation.arguments, names, strict=True))
            arguments = ", ".join(self.to_js(argument.type, name, depth + 1) for argument, name in zip(operation.arguments, names, strict=True))
            call = f"bridge.invoke({value} as JSFunction, [{arguments}])"
            body = f"{{ {call}; }}" if operation.result.c_name == "void" else f"=> {self.from_js(operation.result, call, depth + 1)}"
            return f"({parameters}) {body}"

        if native_type.stream_element is not None:
            item = f"item{depth + 1}"
            return f"bridge.stream({value}, ({item}) => {self.from_js(native_type.stream_element, item, depth + 1)})"

        if native_type.record:
            return f"polyglueWebRead{native_type.cpp_name}({self.bridge(native_type)}, {value} as JSObject)"

        if native_type.interface:
            return f"polyglueWebAdopt{self.interfaces[native_type.interface].cpp_name}({self.bridge(native_type)}, {value} as JSObject)"

        if native_type.temporal == "date":
            return f"PolyGlueDate.fromDaysSinceEpoch((bridge.field({value} as JSObject, 'epochDays') as JSNumber).toDartInt)"

        if native_type.temporal == "timestamp":
            return f"PolyGlueTimestamp.fromMicrosecondsSinceEpoch(bridge.dartBigInt({value}))"

        if native_type.uuid:
            return f"PolyGlueUuid.parse(({value} as JSString).toDart)"

        if native_type.temporal:
            return f"PolyGlueDuration.fromNanoseconds(bridge.dartBigInt({value}))"

        if native_type.nominal == "flags":
            return f"{native_type.cpp_name}.fromBits(({value} as JSNumber).toDartInt)"

        if native_type.nominal:
            return f"{native_type.cpp_name}.fromRawValue(({value} as JSNumber).toDartInt)"

        if native_type.boolean:
            return f"({value} as JSBoolean).toDart"

        if native_type.float_width:
            return f"({value} as JSNumber).toDartDouble"

        if native_type.value_kind == "POLYGLUE_VALUE_UTF8":
            return f"({value} as JSString).toDart"

        if native_type.value_kind == "POLYGLUE_VALUE_BYTES":
            return f"Uint8List.fromList(({value} as JSUint8Array).toDart)"

        if self.profile.type(native_type) == "BigInt":
            return f"bridge.dartBigInt({value})"

        return f"({value} as JSNumber).toDartInt"
