from collections import Counter
from collections.abc import Iterable, Iterator, Mapping
from dataclasses import replace
from graphlib import CycleError, TopologicalSorter

from polyglue.annotation_catalog import ANNOTATIONS
from polyglue.annotation_validation import annotation_string
from polyglue.apple_availability import narrowed_availability
from polyglue.callable_signature import CallableSignature
from polyglue.constant_body import ConstantBody
from polyglue.contract_graph import ContractGraph
from polyglue.declaration import Declaration
from polyglue.declaration_kind import DeclarationKind
from polyglue.declared_availability import DeclaredAvailability
from polyglue.enum_body import EnumBody
from polyglue.external_body import ExternalBody
from polyglue.external_target import ExternalTarget
from polyglue.generic_instance import GenericInstance
from polyglue.integer_literal import parse_integer_token
from polyglue.interface_body import InterfaceBody
from polyglue.literal_kind import LiteralKind
from polyglue.name_words import NAME_WORDS
from polyglue.naming_policy import DEFAULT_NAMING, NamingPolicy
from polyglue.native_alias import NativeAlias
from polyglue.native_contract import constant_node, enum_node, interface_node, record_node
from polyglue.native_enum import NativeEnum
from polyglue.native_enum_member import NativeEnumMember
from polyglue.native_field import NativeField
from polyglue.native_generic import NativeGeneric
from polyglue.native_import import NativeImport
from polyglue.native_interface import NativeInterface
from polyglue.native_names import camel_from_snake, lower_names, reserved_c_prefix
from polyglue.native_naming import NativeNaming, explicit_name, handled_annotations, name_namespace, swift_callable, swift_label, target_name
from polyglue.native_note import NativeNote
from polyglue.native_operation import NativeOperation
from polyglue.native_plan import NativePlan
from polyglue.native_record import NativeRecord
from polyglue.native_symbols import NativeSymbols
from polyglue.native_type import NativeType
from polyglue.nothrow_validation import nothrow_span
from polyglue.record_body import RecordBody
from polyglue.scalar_value import ScalarValue
from polyglue.semantic_error import SemanticError
from polyglue.source_analysis import SourceAnalysis
from polyglue.source_scope import SourceScope
from polyglue.source_span import SourceSpan
from polyglue.specialization_body import SpecializationBody
from polyglue.syntax_metadata import SyntaxMetadata
from polyglue.type_expression import TypeExpression
from polyglue.variant_body import VariantBody

REFERENCE_TARGETS = {"c", "cpp"}
# These targets accept an overload only with an explicit target name on it.
NAMED_OVERLOAD_TARGETS = {"dart", "objc", "python", "wasm"}
# The annotation of an interface whose named class is created on the main actor.
MAIN_ACTOR = frozenset({("swift", "main_actor")})
# Each target that creates an implementation the IDL names, with the annotation namespace of its language.
CREATOR_TARGETS = {"kotlin": "kotlin", "java": "java", "objc": "objc", "swift": "swift", "csharp": "csharp", "python": "python", "dart": "dart", "wasm": "javascript"}
VOID = NativeType(("void",), "void", "void")
KEY_INTEGERS = {"int8_t", "int16_t", "int32_t", "int64_t", "uint8_t", "uint16_t", "uint32_t", "uint64_t"}
CONSTANT_SCALARS = {"int8_t", "int16_t", "int32_t", "int64_t", "uint8_t", "uint16_t", "uint32_t", "uint64_t", "float", "double"}
INTEGER_TYPES = {(prefix + str(width),): ("u" if prefix == "uint" else "") + f"int{width}_t" for prefix in ("int", "uint") for width in (8, 16, 32, 64)}
FLOAT_TYPES = {("float32",): ("float", 32), ("float64",): ("double", 64)}
ARRAY_KINDS = {"bool": "BOOL", "float32": "F32", "float64": "F64"} | {f"{name}{width}": f"{kind}{width}" for name, kind in (("int", "I"), ("uint", "U")) for width in (8, 16, 32, 64)}
# The C prefix or the C++ template name of each module or declaration, by its identity.
type NamesByIdentity = Mapping[tuple[str, ...], str]
# The records each record holds, with whether it holds them through a list.
type RecordEdges = Mapping[tuple[str, ...], tuple[tuple[tuple[str, ...], bool], ...]]

VALUE_TYPES = {("string",): NativeType(("string",), "polyglue_bytes_view", "::std::string", value_kind="POLYGLUE_VALUE_UTF8"), ("bytes",): NativeType(("bytes",), "polyglue_bytes_view", "::std::vector<::std::uint8_t>", value_kind="POLYGLUE_VALUE_BYTES")}
SCALAR_SEQUENCES = {(kind,) for kind in ARRAY_KINDS}
TEMPORAL_TYPES = {
    ("date",): NativeType(("date",), "polyglue_date", "::std::chrono::year_month_day", temporal="date"),
    ("time",): NativeType(("time",), "polyglue_time", "::std::chrono::microseconds", temporal="time"),
    ("timestamp",): NativeType(("timestamp",), "polyglue_timestamp", "::std::chrono::sys_time<::std::chrono::microseconds>", temporal="timestamp"),
    ("duration",): NativeType(("duration",), "polyglue_duration", "::std::chrono::nanoseconds", temporal="duration"),
}
UUID = NativeType(("uuid",), "polyglue_uuid", "::polyglue::Uuid", uuid=True)
BUFFER_TYPES = {
    ("DataView",): NativeType(("DataView",), "polyglue_bytes_view", "::std::span<const ::std::uint8_t>", buffer="view"),
    ("MutableDataView",): NativeType(("MutableDataView",), "polyglue_mutable_bytes_view", "::std::span<::std::uint8_t>", buffer="mutable"),
    ("DataRef",): NativeType(("DataRef",), "polyglue_token", "::polyglue::DataRef", buffer="reference", captures_tokens=True),
}


def lower_native(analysis: SourceAnalysis, source_span: SourceSpan, target: str, module: tuple[str, ...], c_prefixes: Mapping[tuple[str, ...], str | None], naming: Mapping[tuple[str, ...], NamingPolicy] | None = None, *, dart_web: bool = False) -> NativePlan:
    graph = {scope.header.name: scope.reachable for scope in analysis.scopes}

    if module not in graph:
        raise SemanticError("NATIVE_EMPTY", "Select at least one IDL source to generate native bindings", source_span)

    if not any(unit.declarations for unit in analysis.units if unit.header.name == module):
        raise SemanticError("NATIVE_EMPTY", "Select at least one declaration to generate native bindings", source_span)

    # A module's reachable set contains every reachable set of its dependencies, so its size orders the closure.
    dependencies = sorted((name for name in graph[module] if name in graph), key=lambda name: (len(graph[name]), name))
    types: dict[tuple[str, ...], NativeType] = {}
    graph = ContractGraph()
    prefixes = {name: module_prefix(name, c_prefixes[name], source_span) for name in (*dependencies, module)}
    declared = NativeSymbols()
    availability = DeclaredAvailability()

    owned: dict[str, NativeAlias] = {}
    enums: dict[tuple[str, ...], NativeEnum] = {}
    templates: dict[tuple[str, ...], str] = {}

    for name in dependencies:
        dependency = lower_module(analysis, source_span, target, name, prefixes, types, graph, module_policy(naming, name), declared, dart_web, templates, availability)
        enums.update((definition.type.identity, definition) for definition in dependency.enums)

        # The first specialize name of an instance names it in every module.
        for alias in dependency.aliases:
            owned.setdefault(alias.type.c_name, alias)

    plan = lower_module(analysis, source_span, target, module, prefixes, types, graph, module_policy(naming, module), declared, dart_web, templates, availability)
    imported: dict[tuple[str, ...], dict[tuple[str, ...], NativeType]] = {}

    # A base interface of another module is imported, because the derived interface extends its class and reaches its table.
    for interface in plan.interfaces:
        for ancestor in interface.ancestors:
            identity = tuple(ancestor.identity.split("."))

            if identity[:-1] != module:
                imported.setdefault(identity[:-1], {})[identity] = types[identity]

    # An instance of a generic record another module defines specializes that module's template, so the module imports it even when no other type of it crosses.
    for record in plan.records:
        if record.type.generic_module and record.type.generic_module != module:
            imported.setdefault(record.type.generic_module, {})

    for native_type in plan.named_types:
        defining_module = native_type.identity[:-1]

        if native_type.identity in types and defining_module != module:
            imported.setdefault(defining_module, {})[native_type.identity] = native_type

    imports = []

    for name, used in sorted(imported.items()):
        aliases = tuple(owned[native_type.c_name] for native_type in used.values() if native_type.c_name in owned)
        imports.append(NativeImport(name, prefixes[name], tuple(native_type for _, native_type in sorted(used.items())), aliases, tuple(enums[identity] for identity in sorted(used) if identity in enums)))

    return replace(plan, imports=tuple(imports), availability=availability.versions)


def module_prefix(module: tuple[str, ...], c_prefix: str | None, source_span: SourceSpan) -> str:
    if c_prefix is not None:
        return c_prefix

    prefix = "_".join(module_c_parts(module, source_span))

    if reserved_c_prefix(prefix):
        # The headers of a module named polyglue would also share the folder of the support headers, which no prefix changes.
        remedy = "Rename the module" if module[0].casefold() == "polyglue" else "Set targets.c.prefix"
        raise SemanticError("NATIVE_NAME", f"Module {'.'.join(module)} derives the C prefix {prefix}, which the PolyGlue support library reserves. {remedy}.", source_span)

    return prefix


# The C name of a declaration. A module named after its main interface, such as shop.cart with Cart, says that name once, unless a method would then get the name of another declaration. Any other declaration is a type of this name, which C++ would mix up with the namespace of the module.
def declared_name(prefix: str, name: str, declaration: Declaration, others: Iterable[str]) -> str:
    if not isinstance(declaration.body, InterfaceBody) or (prefix != name and not prefix.endswith(f"_{name}")):
        return f"{prefix}_{name}"

    methods = {explicit_name(method.metadata, "c") or NAME_WORDS.resolve(method.name, "snake_case") for method in declaration.body.methods}
    return f"{prefix}_{name}" if methods & {*others} else prefix


def module_c_parts(module: tuple[str, ...], source_span: SourceSpan) -> tuple[str, ...]:
    return tuple(lower_names(part, source_span, type_name=True, c_prefixed=True)[0] for part in module)


def lower_module(
    analysis: SourceAnalysis, source_span: SourceSpan, target: str, module: tuple[str, ...], prefixes: NamesByIdentity, types: dict[tuple[str, ...], NativeType], graph: ContractGraph, policy: NamingPolicy, declared: NativeSymbols, dart_web: bool, templates: dict[tuple[str, ...], str], availability: DeclaredAvailability
) -> NativePlan:
    prefix = prefixes[module]
    namespace = "::".join(module_c_parts(module, source_span))
    naming = NativeNaming(policy, target)
    entries = {}

    for unit, scope in zip(analysis.units, analysis.scopes, strict=True):
        if unit.header.name == module:
            for declaration in unit.declarations:
                entries[(*module, declaration.name)] = (declaration, scope)

    enums = []
    constants: dict[str, SourceSpan | None] = {}
    c_names: dict[str, SourceSpan | None] = {}
    cpp_names: dict[str, SourceSpan | None] = {}
    public_constants = []
    specializations = []
    declared_words = {explicit_name(declaration.metadata, "c") or NAME_WORDS.resolve(declaration.name, "snake_case") for declaration, _ in entries.values()}

    for identity, (declaration, scope) in sorted(entries.items()):
        check_metadata(declaration.metadata, target, MAIN_ACTOR if creates_on_main_actor(declaration, target) else frozenset())

        # A field default holds the evaluated value of the constant it names, so a private constant has nothing to generate.
        if isinstance(declaration.body, ConstantBody) and not declaration.public:
            continue

        if isinstance(declaration.body, ConstantBody):
            c_name, cpp_name = naming.names(declaration.metadata, declaration.name, declaration.span, "constants", c_prefixed=True)
            macro = f"{prefix}_{c_name}".upper()
            reserve(macro, constants, declaration.span)
            reserve(cpp_name, cpp_names, declaration.span)
            public_constants.append((identity, declaration, scope, macro, cpp_name))
            continue

        if isinstance(declaration.body, SpecializationBody):
            specializations.append((identity, declaration, scope))
            continue

        # A private declaration is generated like a public one, because visibility only stops other modules from importing it.
        assert isinstance(declaration.body, (RecordBody, VariantBody, InterfaceBody, EnumBody, CallableSignature))

        c_name, cpp_name = naming.names(declaration.metadata, declaration.name, declaration.span, declaration_category(declaration), type_name=True)
        reserve(c_name, c_names, declaration.span)
        reserve(cpp_name, cpp_names, declaration.span)
        c_declared = declared_name(prefix, c_name, declaration, declared_words)

        if isinstance(declaration.body, RecordBody) and not declaration.body.parameters:
            types[identity] = NativeType(identity, c_declared, cpp_name)

        if isinstance(declaration.body, VariantBody):
            types[identity] = NativeType(identity, c_declared, cpp_name, variant=True)

        if isinstance(declaration.body, CallableSignature):
            # A callback is stored unless a parameter or a result gives it another lifetime, so one inside a record, list, optional or result is retained by whoever reads the value.
            types[identity] = NativeType(identity, "polyglue_token", cpp_name, interface=c_declared, captures_tokens=True, callback=True, async_callback=declaration.body.asynchronous, lifetime="stored")

        # Every target references an interface, and C and C++ reach one with async operations through an async proxy.
        if isinstance(declaration.body, InterfaceBody):
            types[identity] = NativeType(identity, "polyglue_token", cpp_name, interface=c_declared, captures_tokens=True)

        if isinstance(declaration.body, EnumBody):
            flags = declaration.kind == DeclarationKind.FLAGS
            kind = "flags" if flags else "enum"
            native_type = NativeType(identity, c_declared, cpp_name, nominal=kind)
            types[identity] = native_type
            enums.append(lower_enum(declaration.body, native_type, flags, constants, naming))

    # An instance of another module's generic record resolves the record's own names in its module and its arguments, which name every declaration in full, in the modules this module reaches.
    reach = next(scope.reachable | {module} for unit, scope in zip(analysis.units, analysis.scopes, strict=True) if unit.header.name == module)
    definitions = {(*unit.header.name, declaration.name): (declaration, scope if unit.header.name == module else replace(scope, reachable=scope.reachable | reach)) for unit, scope in zip(analysis.units, analysis.scopes, strict=True) for declaration in unit.declarations}
    generics = {identity: declaration.body for identity, (declaration, _) in sorted(entries.items()) if isinstance(declaration.body, RecordBody) and declaration.body.parameters}

    # Each generic record keeps the C++ name of its own module, which every module that specializes it uses.
    for identity in generics:
        declaration = entries[identity][0]
        templates[identity] = naming.names(declaration.metadata, declaration.name, declaration.span, "records", type_name=True)[1]

    instances = instance_types(sorted((instance for instance in analysis.instances.values() if instance.owner == module), key=lambda instance: (len(instance.name), instance.name)), definitions, types, prefixes, naming, c_names, templates)
    aliases = lower_aliases(specializations, types, prefix, naming, c_names, cpp_names)
    records = {}
    results: dict[str, NativeType] = {}

    for identity, (declaration, scope) in sorted(entries.items()):
        body = declaration.body

        # A variant lowers like a record whose fields are its cases, with void for a case without payload.
        if isinstance(body, VariantBody):
            records[identity] = NativeRecord(types[identity], variant_cases(body, scope, types, prefix, naming, results, types[identity].cpp_name))
            continue

        if not isinstance(body, RecordBody) or body.parameters:
            continue

        if not body.fields:
            raise unsupported("Expected a nonempty record", declaration.span)

        fields = lower_fields(((field.name, field.type, field.metadata) for field in body.fields), scope, types, prefix, naming, results=results)
        records[identity] = NativeRecord(types[identity], with_defaults(analysis, fields, body))

    # An instance lowers the fields of its generic record with each parameter replaced by its argument.
    for instance in instances:
        declaration, scope = definitions[instance.definition]
        assert isinstance(declaration.body, RecordBody)
        parameters = {parameter.name: argument for parameter, argument in zip(declaration.body.parameters, instance.arguments, strict=True)}
        source = ((field.name, substitute(field.type, parameters), field.metadata) for field in declaration.body.fields)
        identity = (*module, instance.name)
        records[identity] = NativeRecord(types[identity], with_defaults(analysis, lower_fields(source, scope, types, prefix, naming, results=results), declaration.body))

    record_edges = {identity: tuple(edge for field in record.fields for edge in record_links(field.type) if edge[0] in records) for identity, record in records.items()}
    record_spans = {identity: entries[identity][0].span if identity in entries else source_span for identity in records}
    record_order, recursive = ordered_records(record_edges, record_spans)

    if recursive and target not in REFERENCE_TARGETS:
        raise unsupported("Records that list themselves currently require the C or C++ target", record_spans[min(recursive)])

    # A record that lists itself, directly or through other records, owns its list, so every record in the cycle is owned before any of them is lowered.
    for identity in sorted(recursive):
        types[identity] = replace(types[identity])

    adapter_languages = {identity: frozenset(language for language, mapping in external.targets.items() if mapping.adapter is not None) for identity, external in analysis.external_types.items()}
    captures_changed = bool(recursive)

    while captures_changed:
        captures_changed = False

        for identity in sorted(recursive):
            resolved = tuple(resolve_record_type(field.type, types) for field in records[identity].fields)
            current = types[identity]
            tokens = current.captures_tokens or any(item.captures_tokens for item in resolved)

            adapted = current.adapted | adapted_languages(resolved, adapter_languages)
            capability = current.holds_capability or bool(adapted) or any(holds_capability(item) for item in resolved)

            if (tokens, capability, adapted) != (current.captures_tokens, current.holds_capability, current.adapted):
                types[identity] = replace(current, captures_tokens=tokens, holds_capability=capability, adapted=adapted)
                captures_changed = True

    layouts: dict[str, NativeRecord | NativeType] = {}
    arrays: dict[str, NativeType] = {}
    lists: dict[str, NativeType] = {}

    for definition in enums:
        graph.add(enum_node(definition))

    for identity in record_order:
        record = records[identity]
        fields = tuple(replace(field, type=resolve_record_type(field.type, types)) for field in record.fields)
        collect_layouts(layouts, arrays, lists, (field.type for field in fields))

        # A Result a field holds is one of the results of the module. Its layout comes before the record that embeds it.
        for field in fields:
            if field.type.result_arguments:
                results[field.type.c_name] = field.type
                embed_result(layouts, arrays, lists, field.type)

        if any(field.type.captures_tokens for field in fields):
            types[identity] = replace(record.type, captures_tokens=True)

        adapted = adapted_languages((field.type for field in fields), adapter_languages)

        # A host type keeps its own equality, which PolyGlue cannot see, so a record that holds an external type converted by an adapter on any target derives no equality on any target.
        if adapted or any(holds_capability(field.type) for field in fields):
            types[identity] = replace(types[identity], holds_capability=True, adapted=adapted)

        lowered = NativeRecord(types[identity], fields)
        layouts[record.type.c_name] = lowered
        graph.add(record_node(lowered))

    lowered_interfaces = []
    grouped_constants: list[tuple[tuple[str, ...], NativeField]] = []
    # The callbacks each callback signature names, which come before it so a language alias can name them.
    callback_uses: dict[tuple[str, ...], tuple[tuple[str, ...], ...]] = {}
    streams: dict[str, NativeType] = {}
    symbols: dict[str, SourceSpan | None] = {}

    for identity, (declaration, scope) in sorted(entries.items()):
        if isinstance(declaration.body, InterfaceBody):
            # A redeclared inherited operation keeps its declaring interface, so only the interface's own operations are lowered here.
            own = {operation.span for operation in analysis.operations[identity] if operation.declaring == identity}
            inherited = frozenset(operation.name for operation in analysis.operations[identity] if operation.declaring != identity and not operation.static)
            body = replace(declaration.body, methods=tuple(method for method in declaration.body.methods if method.metadata.span in own))
            lowered = lower_interface(declaration, body, identity, scope, types, prefix, graph, results, naming, inherited=inherited, dart_web=dart_web)
            lowered = replace(lowered, constants=lower_interface_constants(analysis, body, scope, types, prefix, lowered, naming, constants))
            grouped_constants.extend(((*identity, constant.logical_name), constant) for constant in lowered.constants)
            lowered_interfaces.append((identity, declaration, lowered))

        # A callback lowers to a one-operation interface whose single operation is invoke.
        if isinstance(declaration.body, CallableSignature):
            body = InterfaceBody(None, (replace(declaration.body, name="invoke"),))
            lowered = lower_interface(declaration, body, identity, scope, types, prefix, graph, results, naming, callback=True)
            invoke = lowered.operations[0]

            signature = (invoke.result, *(argument.type for argument in invoke.arguments))
            callback_uses[identity] = tuple(item.identity for item in NativePlan.reached(signature) if item.callback and item.identity in entries)
            lowered_interfaces.append((identity, declaration, lowered))

    # Contracts are sealed after every interface node exists, so interfaces may refer to each other. A base is sealed before the interfaces that inherit it.
    interfaces = []
    interface_identities = set()
    sealed = dict(declared.interfaces)
    pending = {identity: (declaration, unsealed) for identity, declaration, unsealed in lowered_interfaces}
    dependencies = {identity: tuple(base for base in (unsealed.base,) if base in pending) + callback_uses.get(identity, ()) for identity, (_, unsealed) in pending.items()}

    try:
        order = tuple(TopologicalSorter(dependencies).static_order())
    except CycleError as error:
        cycle = error.args[1]
        raise unsupported(f"Callback signatures cannot name each other in a cycle: {' -> '.join('.'.join(identity) for identity in cycle)}", pending[cycle[0]][0].span) from error

    for identity in order:
        declaration, unsealed = pending[identity]
        interface = seal_interface(unsealed, identity, graph, sealed, declaration.span, symbols, target)
        sealed[identity] = interface
        interfaces.append(interface)
        interface_identities.update((identity, static_identity(identity)) if interface.statics else (identity,))

        for operation in (*interface.operations, *interface.statics):
            reserve(operation.function, symbols, declaration.span)
            roots = (operation.result, *(argument.type for argument in operation.arguments))
            collect_layouts(layouts, arrays, lists, (item for root in roots for item in (root, *root.result_arguments)))

            if operation.result.stream:
                streams.setdefault(operation.result.stream, operation.result)

    lowered_constants = []

    for identity, declaration, scope, macro, cpp_name in public_constants:
        constant = lower_constant(analysis, declaration, scope, types, prefix, macro, cpp_name)
        collect_layouts(layouts, arrays, lists, (constant.type,))
        graph.add(constant_node(identity, constant))
        lowered_constants.append((identity, constant))

    # A constant of an interface has an identity of its own, so its value never changes the contract of the calls beside it.
    for identity, constant in grouped_constants:
        graph.add(constant_node(identity, constant))

    # An alias shares the type of its instance, so only declarations that own their type are fingerprinted.
    owned = {identity for identity in entries if identity in types and types[identity].identity == identity}
    owned.update(interface_identities, (identity for identity, _ in (*lowered_constants, *grouped_constants)), ((*module, instance.name) for instance in instances))
    fingerprints = tuple(graph.fingerprint(identity) for identity in sorted(owned, key=lambda identity: ".".join(identity)))
    # C++ declares every generic record a module defines, so this module and the modules that import it can specialize it.
    declarations = {templates[identity]: tuple(parameter.name for parameter in body.parameters) for identity, body in generics.items()}

    # A result that only an optional or a list holds is one of the results of the module too.
    for layout in layouts.values():
        if isinstance(layout, NativeType) and layout.result_arguments:
            results.setdefault(layout.c_name, layout)

    defined = tuple(lower_generic(analysis, *entries[identity], types, prefix, naming, identity, templates) for identity in generics)
    final_aliases = tuple(replace(alias, type=types[alias.type.identity]) for alias in aliases)
    constant_fields = tuple(constant for _, constant in lowered_constants)
    used = {identity for user, identity, _ in analysis.external_uses if user == module}
    described = {identity for identity in analysis.external_types if identity[:-1] == module}
    cpp_adapters = external_adapters(analysis, used | described, "cpp")
    adapters = external_adapters(analysis, used | described, target)
    notes, spans = collect_notes(analysis, entries, records, enums, lowered_interfaces, lowered_constants, availability)
    plan = NativePlan(
        module,
        namespace,
        tuple(layout for layout in layouts.values() if isinstance(layout, NativeRecord)),
        tuple(layout for layout in layouts.values() if isinstance(layout, NativeType) and layout.optional_payload is not None),
        tuple(interfaces),
        tuple(enums),
        tuple(results.values()),
        tuple(arrays.values()),
        tuple(lists.values()),
        (),
        fingerprints,
        tuple(streams.values()),
        constant_fields,
        tuple(sorted(declarations.items())),
        final_aliases,
        defined,
        notes,
        spans | {alias.c_name: span for alias in final_aliases if (span := c_names.get(alias.c_name.removeprefix(f"{prefix}_"))) is not None},
        prefix,
        tuple((declaration.name, types[identity].instance, declaration.public) for identity, declaration, _ in specializations),
        cpp_adapters,
        adapters,
        external_representations(described, next(scope for scope in analysis.scopes if scope.header.name == module), types, prefix),
        words=policy.words,
        files=policy.files,
    )
    declared.declare(plan, {identity: declaration.span for identity, (declaration, _) in entries.items()}, source_span)
    return plan


# The notes and the places in the IDL are keyed by C names, which are unique in a plan: a declaration by its C name and a member by the C names of its owner and itself.
def collect_notes(
    analysis: SourceAnalysis,
    entries: Mapping[tuple[str, ...], tuple[Declaration, SourceScope]],
    records: Mapping[tuple[str, ...], NativeRecord],
    enums: Iterable[NativeEnum],
    interfaces: Iterable[tuple[tuple[str, ...], Declaration, NativeInterface]],
    constants: Iterable[tuple[tuple[str, ...], NativeField]],
    availability: DeclaredAvailability,
) -> tuple[dict[str, NativeNote], dict[str, SourceSpan]]:
    notes: dict[str, NativeNote] = {}
    spans: dict[str, SourceSpan] = {}

    # An instance of a generic record has no declaration of its own, and it needs what its fields need.
    for identity, record in records.items():
        availability.declare(record.type.c_name, entries[identity][0].metadata if identity in entries else None, [field.type for field in record.fields])

    for definition in enums:
        availability.declare(definition.type.c_name, entries[definition.type.identity][0].metadata, [])

    # The interfaces are not sealed yet, so an interface names its direct base by identity, and the base's own base follows from it.
    interfaces = list(interfaces)
    names = {identity: interface.c_name for identity, _, interface in interfaces}

    for _, declaration, interface in interfaces:
        # A callback names the types of its signature in its own type.
        signature = [item for operation in interface.operations for item in (*(argument.type for argument in operation.arguments), operation.result)] if interface.callback else []
        availability.declare(interface.c_name, declaration.metadata, signature, [names[interface.base]] if interface.base in names else [])

    def add(key: str, metadata: SyntaxMetadata) -> None:
        deprecated = annotation_value(metadata, ("deprecated",))
        spans[key] = metadata.span

        if metadata.documentation or deprecated is not None:
            notes[key] = NativeNote(metadata.documentation, deprecated)

    for identity, record in records.items():
        availability.resolve(record.type.c_name)

        if identity not in entries:
            continue

        declaration = entries[identity][0]
        add(record.type.c_name, declaration.metadata)
        members = declaration.body.cases if isinstance(declaration.body, VariantBody) else declaration.body.fields if isinstance(declaration.body, RecordBody) else ()

        for field, member in zip(record.fields, members, strict=False):
            add(f"{record.type.c_name}.{field.c_name}", member.metadata)

    for definition in enums:
        declaration = entries[definition.type.identity][0]
        assert isinstance(declaration.body, EnumBody)
        availability.resolve(definition.type.c_name)
        add(definition.type.c_name, declaration.metadata)

        for native_member, member in zip(definition.members, declaration.body.members, strict=True):
            add(f"{definition.type.c_name}.{native_member.c_name}", member.metadata)

    for identity, declaration, interface in interfaces:
        container = availability.resolve(interface.c_name)
        add(interface.c_name, declaration.metadata)

        if not isinstance(declaration.body, InterfaceBody):
            continue

        own = {operation.span for operation in analysis.operations[identity] if operation.declaring == identity}
        methods = [method for method in declaration.body.methods if method.metadata.span in own]
        operations = iter(interface.operations)
        statics = iter(interface.statics)

        for method in methods:
            operation = next(statics) if method.static else next(operations)
            signature = [argument.type for argument in operation.arguments] + [operation.result]
            key = f"{interface.c_name}.{operation.c_name}"
            availability.resolved[key] = narrowed_availability(availability.required(container, signature), method.metadata, "its interface and the types it uses")
            add(key, method.metadata)

        for constant, member in zip(interface.constants, declaration.body.constants, strict=True):
            add(constant.c_name, member.metadata)

    for identity, constant in constants:
        add(constant.c_name, entries[identity][0].metadata)

    return notes, spans


# A public constant holds an evaluated value, so only scalars, text, bytes, enums, flags, their optionals and their lists and arrays are materialized.
def lower_constant(analysis: SourceAnalysis, declaration: Declaration, scope: SourceScope, types: dict[tuple[str, ...], NativeType], prefix: str, macro: str, cpp_name: str) -> NativeField:
    assert isinstance(declaration.body, ConstantBody)
    native_type = lower_type(declaration.body.type, scope, types, prefix)
    element = native_type.array_element or native_type.list_element
    single = native_type.optional_payload or native_type

    if not constant_element(single) and single.value_kind != "POLYGLUE_VALUE_BYTES" and (element is None or not constant_element(element)):
        raise unsupported("Public constants of this type are not implemented. Use a scalar, string, bytes, enum, flags, an optional of them or a list or array of them", declaration.span)

    span = declaration.body.value.span
    value = analysis.collection_values[span] if element is not None else analysis.scalar_values[span]
    return NativeField(declaration.name, macro, cpp_name, native_type, value)


# A constant of an interface is a compile-time value in every language, so it holds a number, a bool or text.
def lower_interface_constants(analysis: SourceAnalysis, body: InterfaceBody, scope: SourceScope, types: dict[tuple[str, ...], NativeType], prefix: str, lowered: NativeInterface, naming: NativeNaming, macros: dict[str, SourceSpan | None]) -> tuple[NativeField, ...]:
    members: dict[str, SourceSpan | None] = dict.fromkeys((lowered.cpp_name, *(operation.cpp_name for operation in (*lowered.operations, *lowered.statics))))
    constants = []

    for constant in body.constants:
        check_metadata(constant.metadata, naming.target)
        c_name, cpp_name = naming.names(constant.metadata, constant.name, constant.span, "constants", c_prefixed=True)
        macro = f"{lowered.c_name}_{c_name}".upper()
        native_type = lower_type(constant.body.type, scope, types, prefix)

        if native_type.external or not constant_element(native_type) or native_type.nominal:
            raise unsupported("A constant of an interface holds a number, a bool or text. Declare a constant of another type outside the interface", constant.span)

        reserve(macro, macros, constant.span)
        reserve(cpp_name, members, constant.span)
        constants.append(NativeField(constant.name, macro, cpp_name, native_type, analysis.scalar_values[constant.body.value.span]))

    return tuple(constants)


def constant_element(native_type: NativeType) -> bool:
    plain = native_type.optional_payload is None and native_type.array_element is None and native_type.list_element is None
    return plain and (native_type.value_kind == "POLYGLUE_VALUE_UTF8" or native_type.nominal in {"enum", "flags"} or native_type.boolean or native_type.c_name in CONSTANT_SCALARS)


def with_defaults(analysis: SourceAnalysis, fields: tuple[NativeField, ...], body: RecordBody) -> tuple[NativeField, ...]:
    lowered = []

    for field, source_field in zip(fields, body.fields, strict=True):
        literal = source_field.default

        if literal is None:
            lowered.append(field)
            continue

        value = analysis.scalar_values.get(literal.span)
        payload = field.type.optional_payload or field.type

        if payload.array_element is not None or payload.list_element is not None:
            value = analysis.collection_values[literal.span]

        if value is None:
            if literal.kind != LiteralKind.NULL:
                raise unsupported("Expected a scalar, date, time, text or bytes default, a list of scalars, text or bytes, or explicit null", literal.span)

            assert field.type.optional_payload is not None
            value = ScalarValue(field.type.optional_payload.identity, True, None)

        lowered.append(replace(field, default=value))

    return tuple(lowered)


# A generic record keeps its parameters as types of their own, for the languages that declare it once.
def lower_generic(analysis: SourceAnalysis, declaration: Declaration, scope: SourceScope, types: dict[tuple[str, ...], NativeType], prefix: str, naming: NativeNaming, identity: tuple[str, ...], templates: NamesByIdentity) -> NativeGeneric:
    body = declaration.body
    assert isinstance(body, RecordBody)
    parameters = tuple(parameter.name for parameter in body.parameters)
    known = types | {name: NativeType(name, "", template) for name, template in templates.items()} | {(name,): NativeType((name,), name, name, parameter=True) for name in parameters}
    fields = lower_fields(((field.name, field.type, field.metadata) for field in body.fields), scope, known, prefix, naming, results={})
    c_name = naming.names(declaration.metadata, declaration.name, declaration.span, "records", type_name=True)[0]
    return NativeGeneric(f"{prefix}_{c_name}", templates[identity], parameters, with_defaults(analysis, fields, body))


# Each concrete instance owned by the module becomes a record named after its definition and arguments. Inner instances have shorter names, so they are named first.
def instance_types(instances: list[GenericInstance], definitions: Mapping[tuple[str, ...], tuple[Declaration, SourceScope]], types: dict[tuple[str, ...], NativeType], prefixes: NamesByIdentity, naming: NativeNaming, c_names: dict[str, SourceSpan | None], templates: NamesByIdentity) -> tuple[GenericInstance, ...]:
    for instance in instances:
        prefix = prefixes[instance.owner]
        declaration, scope = definitions[instance.definition]
        arguments = tuple(lower_type(argument, scope, types, prefix) for argument in instance.arguments)

        stem = naming.names(declaration.metadata, declaration.name, declaration.span, "records", type_name=True)[0]
        template = templates[instance.definition]
        parts = [stem]
        parts.extend(argument_word(argument, prefixes.get(argument.identity[:-1], prefix)) for argument in arguments)
        c_name = "_".join(parts)
        reserve(c_name, c_names, instance.span)
        identity = (*instance.owner, instance.name)
        cpp_name = f"{template}<{', '.join(cpp_spelling(argument) for argument in arguments)}>"
        types[identity] = NativeType(identity, f"{prefix}_{c_name}", cpp_name, generic=template, instance=instance.name, generic_arguments=arguments, generic_module=instance.definition[:-1])
        # A use names the instance from its definition, and an instance name is unique in the project, so the use finds the instance this module owns there.
        types[(*instance.definition[:-1], instance.name)] = types[identity]

    return tuple(instances)


# The specialize names of a module, in the order of its sources.
def lower_aliases(specializations: Iterable[tuple[tuple[str, ...], Declaration, SourceScope]], types: dict[tuple[str, ...], NativeType], prefix: str, naming: NativeNaming, c_names: dict[str, SourceSpan | None], cpp_names: dict[str, SourceSpan | None]) -> tuple[NativeAlias, ...]:
    aliases = []

    for identity, declaration, scope in sorted(specializations, key=lambda entry: (entry[1].span.source_name, entry[1].span.start_offset)):
        assert isinstance(declaration.body, SpecializationBody)
        types[identity] = lower_type(declaration.body.target, scope, types, prefix)

        if not declaration.public:
            continue

        c_name, cpp_name = naming.names(declaration.metadata, declaration.name, declaration.span, "records", type_name=True)
        reserve(c_name, c_names, declaration.span)
        reserve(cpp_name, cpp_names, declaration.span)
        aliases.append(NativeAlias(f"{prefix}_{c_name}", cpp_name, types[identity]))

    return tuple(aliases)


# A list of records has no C++ name of its own, because the C++ templates qualify its element, so an instance name spells it as a vector.
def cpp_spelling(native_type: NativeType) -> str:
    if native_type.record_element is not None and not native_type.cpp_name:
        return f"::std::vector<{cpp_spelling(native_type.record_element)}>"

    return native_type.cpp_name


# An argument's word is its C name without the prefix of the module that names it. An interface reference crosses as a token, so its word comes from the interface's own C name.
def argument_word(argument: NativeType, prefix: str) -> str:
    # The host names an instance after the external type itself, such as SpanGeoPoint for Span<GeoPoint>.
    if argument.external:
        return NAME_WORDS.resolve(argument.external[-1], "snake_case")

    word = argument.interface or argument.c_name

    if word.startswith(f"{prefix}_"):
        word = word.removeprefix(f"{prefix}_")

        for held in (inner for inner in NativePlan.nested(argument) if inner.external):
            word = word.replace(payload_name(held, prefix), NAME_WORDS.resolve(held.external[-1], "snake_case"))

        return word

    # A builtin such as DataRef keeps the snake_case of a C name, while lowercase names such as int32 keep their digits.
    return "_".join(part if part.islower() else NAME_WORDS.resolve(part, "snake_case") for part in argument.identity)


def substitute(node: TypeExpression, parameters: Mapping[str, TypeExpression]) -> TypeExpression:
    if not node.builtin and len(node.name) == 1 and node.name[0] in parameters:
        return parameters[node.name[0]]

    return replace(node, arguments=tuple(substitute(argument, parameters) for argument in node.arguments))


# Each record a type holds, with whether it is held through a list element and so has no fixed place inside the holder.
def record_links(native_type: NativeType, listed: bool = False) -> Iterator[tuple[tuple[str, ...], bool]]:
    if native_type.record:
        yield native_type.identity, listed

    for inner in (native_type.optional_payload, native_type.map_value, *native_type.result_arguments):
        if inner is not None:
            yield from record_links(inner, listed)

    if native_type.record_element is not None:
        yield from record_links(native_type.record_element, True)


# The records each record reaches through its links.
def reachable_records(edges: RecordEdges) -> dict[tuple[str, ...], set[tuple[str, ...]]]:
    reachable = {}

    for start, links in edges.items():
        seen: set[tuple[str, ...]] = set()
        pending = [dependency for dependency, _ in links]

        while pending:
            current = pending.pop()

            if current not in seen:
                seen.add(current)
                pending.extend(dependency for dependency, _ in edges[current])

        reachable[start] = seen

    return reachable


# The records in the order their layouts need, with the ones in a cycle. A list inside a cycle needs only a forward declaration of its element, and every other link of the cycle holds its record in place, so the held record comes first.
def ordered_records(edges: RecordEdges, spans: Mapping[tuple[str, ...], SourceSpan]) -> tuple[tuple[tuple[str, ...], ...], frozenset[tuple[str, ...]]]:
    reachable = reachable_records(edges)
    recursive = frozenset(identity for identity in edges if identity in reachable[identity])
    complete = {identity: tuple(dependency for dependency, listed in links if not (listed and identity in reachable[dependency])) for identity, links in edges.items()}

    try:
        return tuple(TopologicalSorter(complete).static_order()), recursive
    except CycleError as error:
        cycle = error.args[1]
        # The last part of a generic instance is its whole name, such as shop.Page<shop.Item>.
        names = (identity[-1] if "<" in identity[-1] else ".".join(identity) for identity in cycle)
        raise unsupported(f"Records cannot hold themselves in place, also through an optional or a map: {' -> '.join(names)}. Hold one of them through a list", spans[cycle[0]]) from error


# A lowered record can gain owned storage, so a type that wraps it reads the record again, through every nested optional and list element.
def resolve_record_type(native_type: NativeType, types: dict[tuple[str, ...], NativeType]) -> NativeType:
    payload = native_type.optional_payload

    if payload is not None:
        resolved = resolve_record_type(payload, types)
        return replace(native_type, optional_payload=resolved, captures_tokens=resolved.captures_tokens)

    if native_type.record_element is not None:
        resolved = resolve_record_type(native_type.record_element, types)
        return replace(native_type, record_element=resolved, captures_tokens=resolved.captures_tokens)

    if native_type.map_value is not None:
        resolved = resolve_record_type(native_type.map_value, types)
        return replace(native_type, map_value=resolved, captures_tokens=resolved.captures_tokens)

    if native_type.result_arguments:
        arguments = tuple(resolve_record_type(argument, types) for argument in native_type.result_arguments)
        return replace(native_type, result_arguments=arguments, captures_tokens=any(item.captures_tokens for item in arguments))

    return replace(types[native_type.identity], external=native_type.external) if native_type.record else native_type


# A capability leaf keeps its identity instead of a value, at any depth of the type.
def holds_capability(native_type: NativeType) -> bool:
    if native_type.holds_capability or native_type.interface or native_type.callback or native_type.buffer or native_type.weak_target is not None or native_type.stream:
        return True

    inner = (native_type.optional_payload, native_type.array_element, native_type.list_element, native_type.record_element, native_type.set_key, native_type.map_value, *native_type.result_arguments)
    return any(holds_capability(item) for item in inner if item is not None)


# The languages whose adapters convert an external type at any depth of the types, including the fields of the records they hold.
def adapted_languages(native_types: Iterable[NativeType], languages: Mapping[tuple[str, ...], frozenset[str]]) -> frozenset[str]:
    nested = (item for native_type in native_types for item in NativePlan.nested(native_type))
    return frozenset().union(*(item.adapted | languages.get(item.external, frozenset()) for item in nested))


def collect_layouts(layouts: dict[str, NativeRecord | NativeType], arrays: dict[str, NativeType], lists: dict[str, NativeType], candidates: Iterable[NativeType]) -> None:
    for candidate in candidates:
        payload = candidate.optional_payload or candidate

        if payload.array_element is not None:
            arrays.setdefault(payload.c_name, payload)

        if payload.list_element is not None:
            lists.setdefault(payload.c_name, payload)

        # A stream element is emitted before the stream events that carry it.
        if payload.stream_element is not None:
            collect_layouts(layouts, arrays, lists, (payload.stream_element,))

        # A map value is emitted before the map that holds it.
        if payload.map_value is not None:
            collect_layouts(layouts, arrays, lists, (payload.map_value,))

        if payload.set_key is not None:
            layouts.setdefault(payload.c_name, payload)

        # An element wrapper, such as an optional, an inner list or a result, is emitted before the list that holds it.
        if payload.record_element is not None:
            collect_layouts(layouts, arrays, lists, (payload.record_element,))
            embed_result(layouts, arrays, lists, payload.record_element)
            layouts.setdefault(payload.c_name, payload)

        # An optional follows the set, map, list or result it holds, because its layout embeds theirs.
        if candidate.optional_payload is not None:
            embed_result(layouts, arrays, lists, candidate.optional_payload)
            layouts.setdefault(candidate.c_name, candidate)


# A result that a record, an optional or a list embeds joins the value layouts after the types it holds, while a result an operation returns or takes directly follows them.
def embed_result(layouts: dict[str, NativeRecord | NativeType], arrays: dict[str, NativeType], lists: dict[str, NativeType], native_type: NativeType) -> None:
    if not native_type.result_arguments:
        return

    collect_layouts(layouts, arrays, lists, native_type.result_arguments)
    layouts.setdefault(native_type.c_name, native_type)


def lower_enum(body: EnumBody, native_type: NativeType, flags: bool, constants: dict[str, SourceSpan | None], naming: NativeNaming) -> NativeEnum:
    minimum, maximum = (0, (1 << 32) - 1) if flags else (-(1 << 31), (1 << 31) - 1)
    # The members of a flags class of C++ are in one scope with the functions every flags class has.
    cpp_names: dict[str, SourceSpan | None] = dict.fromkeys((native_type.cpp_name, *(("bits", "fromBits") if flags and naming.target == "cpp" else ())))
    members = []
    known_mask = 0

    for member in body.members:
        check_metadata(member.metadata, naming.target)
        c_name, cpp_name = naming.names(member.metadata, member.name, member.metadata.span, "enum_values", type_name=True, c_prefixed=True)
        constant = f"{native_type.c_name}_{c_name}".upper()
        reserve(constant, constants, member.metadata.span)
        reserve(cpp_name, cpp_names, member.metadata.span)
        value = parse_integer_token(member.integer_token, minimum, maximum, member.metadata.span)
        members.append(NativeEnumMember(member.name, constant, cpp_name, value))

        if flags:
            known_mask |= value

    return NativeEnum(native_type, tuple(members), flags, known_mask)


def lower_interface(
    declaration: Declaration, body: InterfaceBody, identity: tuple[str, ...], scope: SourceScope, types: dict[tuple[str, ...], NativeType], prefix: str, graph: ContractGraph, results: dict[str, NativeType], naming: NativeNaming, *, inherited: frozenset[str] = frozenset(), callback: bool = False, dart_web: bool = False
) -> NativeInterface:
    target = naming.target
    base = None

    if body.base is not None:
        base = scope.resolve(body.base.name, body.base.span)

    cpp_name = naming.names(declaration.metadata, declaration.name, declaration.span, "callbacks" if callback else "interfaces", type_name=True)[1]
    c_interface = types[identity].interface
    c_members: dict[str, SourceSpan | None] = {}
    cpp_signatures: dict[str, dict[tuple[object, ...], SourceSpan]] = {}
    operations = []
    statics: list[NativeOperation] = []
    # An operation that overloads an inherited one is overloaded too, so the base keeps its C name and the new operation gets a distinct one.
    overloaded = {name for name, count in Counter(method.name for method in body.methods).items() if count > 1} | {method.name for method in body.methods if not method.static and method.name in inherited}

    for method in body.methods:
        check_metadata(method.metadata, target)

        # A target without faithful overloads needs an explicit name on every overload, never a silent numbering.
        if method.name in overloaded and target in NAMED_OVERLOAD_TARGETS and target_name(method.metadata, target) is None:
            raise unsupported(f"Overloaded operation {method.name} needs @{name_namespace(target)}.name on every overload for the {target} target", method.metadata.span)

        c_method, cpp_method = naming.names(method.metadata, method.name, method.metadata.span, "async_methods" if method.asynchronous else "methods")
        arguments = lower_fields(((parameter.name, parameter.type, parameter.metadata) for parameter in method.parameters), scope, types, prefix, naming, parameters=True, results=results)

        if target == "swift":
            arguments = swift_arguments(method, arguments, naming.policy.labels)

        # An overload without an explicit C name gets a stable C name derived from its argument types. C++ keeps real overloads whose mapped parameters differ.
        if method.name in overloaded and explicit_name(method.metadata, "c") is None:
            c_method = "_".join((c_method, *(signature_part(argument.type, prefix) for argument in arguments))) if arguments else f"{c_method}_void"

        signature = tuple(cpp_key(argument.type) for argument in arguments)
        reserve(c_method, c_members, method.metadata.span)

        earlier = cpp_signatures.setdefault(cpp_method, {}).get(signature)

        # A target without faithful overloads calls every operation by its name alone, so two operations with one name collide whatever their parameters.
        if earlier is None and target in NAMED_OVERLOAD_TARGETS and cpp_signatures[cpp_method]:
            earlier = next(iter(cpp_signatures[cpp_method].values()))

        # A method named like its class would be a constructor.
        if cpp_method == cpp_name or earlier is not None:
            raise SemanticError("NATIVE_NAME_COLLISION", f"Native identifier collision: {cpp_method}", method.metadata.span, () if earlier is None else (earlier,))

        cpp_signatures[cpp_method][signature] = method.metadata.span
        result = lower_return_type(method.return_type, scope, types, prefix, results)
        function = f"{c_interface}_{c_method}"
        async_prefix = function if method.asynchronous else ""

        # Symbols keep the snake_case C name, and the function table member uses camelCase like every other member.
        c_member = c_method if explicit_name(method.metadata, "c") else camel_from_snake(c_method)
        selector = annotation_value(method.metadata, ("objc", "selector")) if target == "objc" else None
        nothrow = target == "swift" and not method.asynchronous and (nothrow_span(declaration.metadata) or nothrow_span(method.metadata)) is not None
        lowered = NativeOperation(method.name, c_member, cpp_method, function, arguments, result, async_prefix, selector or "", nothrow=nothrow)

        # A static operation is a function the application defines in C or C++, so it stays out of the instance table and the instance contract.
        if method.static:
            statics.append(lowered)
            continue

        operations.append(lowered)

    asynchronous = any(operation.async_prefix for operation in operations)
    implementations = tuple(marker.language for marker in body.implementations)
    implementation = annotation_value(declaration.metadata, (CREATOR_TARGETS[target], "implementation")) if target in CREATOR_TARGETS else None
    check_web_creators(declaration, target, dart_web)

    graph.add(interface_node(identity, c_interface, cpp_name, operations, "callback" if callback else "interface", base))

    # The static operations have a contract of their own, so a change of one keeps the objects of the interface compatible.
    if statics:
        graph.add(interface_node(static_identity(identity), c_interface, cpp_name, statics, "interface"))

    return NativeInterface(c_interface, cpp_name, tuple(operations), b"", asynchronous, callback, base, statics=tuple(statics), implementations=implementations, implementation=implementation or "", wire_implementations=wire_creations(declaration), main_actor=creates_on_main_actor(declaration, target))


# The identity of the static operations of an interface, which no declaration can take because static is a word of the IDL.
def static_identity(identity: tuple[str, ...]) -> tuple[str, ...]:
    return (*identity, "static")


def seal_interface(interface: NativeInterface, identity: tuple[str, ...], graph: ContractGraph, sealed: Mapping[tuple[str, ...], NativeInterface], span: SourceSpan, symbols: dict[str, SourceSpan | None], target: str) -> NativeInterface:
    contract = graph.fingerprint(identity).abi
    ancestors: tuple[NativeInterface, ...] = ()

    if interface.base is not None:
        parent = sealed[interface.base]
        ancestors = (parent, *parent.ancestors)

    # An interface that inherits an async operation is async itself, so every target gives it the provider shape of an async interface.
    has_async = interface.has_async or any(ancestor.has_async for ancestor in ancestors)

    inherited = [operation for ancestor in ancestors for operation in ancestor.operations]
    signatures = {(operation.cpp_name, tuple(cpp_key(argument.type) for argument in operation.arguments)) for operation in inherited}
    names = {operation.cpp_name for operation in inherited}
    # The C table of an interface has the functions of its bases beside its own.
    c_names = {operation.c_name for operation in inherited}

    # An overload of an inherited operation needs parameters that differ in the target, and a target without faithful overloads needs a different name.
    for operation in interface.operations:
        if operation.c_name in c_names:
            raise SemanticError("NATIVE_NAME_COLLISION", f"Native identifier collision: {operation.c_name}", span)

        signature = (operation.cpp_name, tuple(cpp_key(argument.type) for argument in operation.arguments))

        if signature in signatures or (target in NAMED_OVERLOAD_TARGETS and operation.cpp_name in names):
            raise SemanticError("NATIVE_NAME_COLLISION", f"Native identifier collision: {operation.cpp_name}", span)

    for operation in inherited:
        reserve(f"{interface.c_name}_{operation.function}", symbols, span)

    return replace(interface, contract=contract, has_async=has_async, ancestors=ancestors, identity=".".join(identity))


# Every interface reference crosses as polyglue_token, so a wrapper of one is named after the interface.
def payload_name(native_type: NativeType, prefix: str) -> str:
    if native_type.interface:
        return native_type.interface.removeprefix(f"{prefix}_")

    if native_type.buffer == "reference":
        return "data_ref"

    # An external type converts to its host type rather than its representation, so its optionals, lists and results have names of their own.
    if native_type.external:
        return "external_" + "_".join(NAME_WORDS.resolve(part, "snake_case") for part in native_type.external)

    # Weak references to different interfaces convert to different C++ types, so each target names its own optional and list.
    if native_type.weak_target is not None:
        return f"weak_{payload_name(native_type.weak_target, prefix)}"

    return native_type.identity[0] if len(native_type.identity) == 1 else native_type.c_name.removeprefix(f"{prefix}_")


def signature_part(native_type: NativeType, prefix: str) -> str:
    name = native_type.interface or native_type.c_name

    if name.startswith(f"{prefix}_"):
        return name.removeprefix(f"{prefix}_")

    return "_".join(native_type.identity).lower()


# Callbacks are std::function aliases, so two callbacks with the same signature are one C++ type and never distinguish overloads. Bytes, a list and an array of the same element are one std::vector.
def cpp_key(native_type: NativeType) -> tuple[object, ...]:
    if native_type.callback:
        return ("callback",)

    if native_type.weak_target is not None:
        return ("weak", cpp_key(native_type.weak_target))

    if native_type.result_arguments:
        return ("result", *(cpp_key(argument) for argument in native_type.result_arguments))

    if native_type.optional_payload is not None:
        return ("optional", cpp_key(native_type.optional_payload))

    if native_type.identity == ("bytes",):
        return ("vector", ("uint8_t",))

    element = native_type.record_element or native_type.list_element or native_type.array_element

    if element is not None:
        return ("vector", cpp_key(element))

    # Sets and maps have no single C++ spelling here, so their key and value types tell their overloads apart.
    if native_type.set_key is not None:
        return ("map" if native_type.map_value is not None else "set", cpp_key(native_type.set_key), *(() if native_type.map_value is None else (cpp_key(native_type.map_value),)))

    # Two modules can give their declarations the same name.
    if native_type.record or native_type.nominal or native_type.interface:
        return native_type.identity

    return (native_type.cpp_name,)


def lower_fields(fields: Iterable[tuple[str, TypeExpression, SyntaxMetadata]], scope: SourceScope, types: dict[tuple[str, ...], NativeType], prefix: str, naming: NativeNaming, *, parameters: bool = False, results: dict[str, NativeType] | None = None) -> tuple[NativeField, ...]:
    lowered = []
    c_names: dict[str, SourceSpan | None] = {}
    cpp_names: dict[str, SourceSpan | None] = {}

    for name, node, metadata in fields:
        c_name, cpp_name = naming.names(metadata, name, node.span, "parameters" if parameters else "fields")
        c_name = c_name if explicit_name(metadata, "c") else camel_from_snake(c_name)
        reserve(c_name, c_names, node.span)

        # Swift argument labels may repeat, and the generated parameters have their own names.
        if not (parameters and naming.target == "swift"):
            reserve(cpp_name, cpp_names, node.span)

        native_type = lower_return_type(node, scope, types, prefix, results) if results is not None and node.name == ("Result",) else lower_type(node, scope, types, prefix)
        optional_callback = parameters and native_type.optional_payload is not None and native_type.optional_payload.callback

        # A callback parameter takes its declared lifetime, and an optional one keeps it on its payload, which native code leases when it is present. A callback field stays stored.
        if optional_callback:
            check_metadata(metadata, naming.target, frozenset({("ownership",)}))
            lifetime = callback_lifetime(metadata)
            native_type = replace(native_type, optional_payload=replace(native_type.optional_payload, lifetime=lifetime), lifetime=lifetime)
        elif native_type.callback and parameters:
            check_metadata(metadata, naming.target, frozenset({("ownership",)}))
            native_type = replace(native_type, lifetime=callback_lifetime(metadata))
        else:
            check_metadata(metadata, naming.target)

        lowered.append(NativeField(name, c_name, cpp_name, native_type))

    return tuple(lowered)


# Swift labels come from the labels of @swift.name, from @swift.label on each parameter, or from the label policy. A label given in both places must agree.
def swift_arguments(method: CallableSignature, arguments: tuple[NativeField, ...], policy: str) -> tuple[NativeField, ...]:
    callable_name = swift_callable(method.metadata)
    labels = None if callable_name is None else callable_name[1]
    explicit = [swift_label(parameter.metadata) is not None or explicit_name(parameter.metadata, "swift") is not None for parameter in method.parameters]

    if labels is not None:
        if len(labels) != len(arguments):
            raise SemanticError("SWIFT_NAME", f"@swift.name gives {len(labels)} argument labels, but {method.name} has {len(arguments)} parameters", method.metadata.span)

        for argument, label, named in zip(arguments, labels, explicit, strict=True):
            if named and argument.cpp_name != label:
                raise SemanticError("SWIFT_NAME", f"@swift.label {argument.cpp_name} disagrees with the label {label} that @swift.name gives {method.name}", method.metadata.span)

        return tuple(replace(argument, cpp_name=label) for argument, label in zip(arguments, labels, strict=True))

    omitted = {"parameter_names": 0, "omit_first": 1, "omit_all": len(arguments)}[policy]
    return tuple(replace(argument, cpp_name="_") if index < omitted and not explicit[index] else argument for index, argument in enumerate(arguments))


def variant_cases(body: VariantBody, scope: SourceScope, types: dict[tuple[str, ...], NativeType], prefix: str, naming: NativeNaming, results: dict[str, NativeType], owner: str) -> tuple[NativeField, ...]:
    cases = []
    c_names: dict[str, SourceSpan | None] = {}
    # Each case is a class nested in the class of the variant, which these languages do not let it be named after.
    cpp_names: dict[str, SourceSpan | None] = {owner: None} if naming.target in ("cpp", "csharp", "java") else {}

    # Java, Kotlin and Dart declare each case as a class, so its name follows the type rules rather than the enum constant rules.
    category = "types" if naming.target in ("java", "kotlin", "dart") else "enum_values"

    for case in body.cases:
        check_metadata(case.metadata, naming.target)
        c_name, cpp_name = naming.names(case.metadata, case.name, case.metadata.span, category, type_name=True)
        reserve(c_name, c_names, case.metadata.span)
        reserve(cpp_name, cpp_names, case.metadata.span)
        payload = VOID if case.payload is None else lower_return_type(case.payload, scope, types, prefix, results) if case.payload.name == ("Result",) else lower_type(case.payload, scope, types, prefix)
        cases.append(NativeField(case.name, c_name, cpp_name, payload))

    return tuple(cases)


def callback_lifetime(metadata: SyntaxMetadata) -> str:
    lifetime = "scoped"

    for annotation in metadata.annotations:
        if annotation.name == ("ownership",):
            lifetime = annotation_string(annotation)

    return lifetime


def lower_return_type(node: TypeExpression, scope: SourceScope, types: dict[tuple[str, ...], NativeType], prefix: str, results: dict[str, NativeType]) -> NativeType:
    if node.name == ("Stream",):
        return lower_stream(node, scope, types, prefix)

    if node.name != ("Result",):
        lowered = lower_type(node, scope, types, prefix)

        # A returned callback is owned by the caller, which adopts the owner token and may keep and call it until it drops it.
        if lowered.callback:
            return replace(lowered, lifetime="returned")

        return lowered

    lowered = lower_result(node, scope, types, prefix)
    return results.setdefault(lowered.c_name, lowered)


# A business result names its success and error types, so the same Result type is shared by every position that uses it.
def lower_result(node: TypeExpression, scope: SourceScope, types: dict[tuple[str, ...], NativeType], prefix: str) -> NativeType:
    success, error = node.arguments
    success_type = lower_type(success, scope, types, prefix)
    error_type = lower_type(error, scope, types, prefix)

    arguments = (success_type, error_type)
    success_name = payload_name(success_type, prefix)
    error_name = payload_name(error_type, prefix)
    c_name = f"{prefix}_result_{len(success_name)}_{success_name}_{error_name}"
    identity = ("Result", c_name)
    return NativeType(identity, c_name, "", result_arguments=arguments, captures_tokens=any(argument.captures_tokens for argument in arguments))


# A stream item is a snapshot of its element that retains the references and DataRef owners it names. Analysis keeps views and streams out of elements, and a snapshot cannot own a callback.
def lower_stream(node: TypeExpression, scope: SourceScope, types: dict[tuple[str, ...], NativeType], prefix: str) -> NativeType:
    element = lower_type(node.arguments[0], scope, types, prefix)

    if element.callback:
        raise unsupported("Stream elements with callbacks are not implemented", node.arguments[0].span)

    stream = f"{prefix}_stream_{payload_name(element, prefix)}"
    return NativeType(("Stream", *(element.external or element.identity)), "polyglue_token", "", stream=stream, stream_element=element)


def lower_type(node: TypeExpression, scope: SourceScope, types: dict[tuple[str, ...], NativeType], prefix: str) -> NativeType:
    # An external type lowers as its representation, marked with the external type a target may convert it to.
    if node.external:
        return replace(lower_type(replace(node, external=()), scope, types, prefix), external=node.external)

    if node.builtin:
        if node.name == ("optional",):
            payload = lower_result(node.arguments[0], scope, types, prefix) if node.arguments[0].name == ("Result",) else lower_type(node.arguments[0], scope, types, prefix)

            c_name = f"{prefix}_optional_{payload_name(payload, prefix)}"
            return NativeType(("optional", c_name), c_name, "", optional_payload=payload, captures_tokens=payload.captures_tokens)

        if node.name in {("set",), ("map",)}:
            return lower_keyed(node, scope, types, prefix)

        sequence = node.name[0]
        # An adapter converts one element at a time, so a list of an external type never packs its elements as numbers or text.
        packed = bool(node.arguments) and not node.arguments[0].external

        if (packed or sequence == "array") and sequence in {"array", "list"} and node.arguments[0].name in SCALAR_SEQUENCES:
            element = lower_type(node.arguments[0], scope, types, prefix)
            name = element.identity[0]
            scalar_list = sequence == "list"
            kind = f"POLYGLUE_{'LIST' if scalar_list else 'SCALAR'}_{ARRAY_KINDS[name]}"
            return NativeType((sequence, name), f"{prefix}_{sequence}_{name}", f"::std::vector<{element.cpp_name}>", value_kind=kind, array_element=element)

        if packed and node.name == ("list",) and node.arguments[0].name in VALUE_TYPES:
            element = VALUE_TYPES[node.arguments[0].name]
            name = element.identity[0]
            kind = element.value_kind.replace("POLYGLUE_VALUE_", "POLYGLUE_LIST_")
            cpp_name = f"::std::vector<{element.cpp_name}>"
            return NativeType(("list", name), f"{prefix}_list_{name}", cpp_name, value_kind=kind, list_element=element)

        if packed and node.name == ("list",) and not node.arguments[0].builtin and not names_parameter(node.arguments[0], types):
            argument = node.arguments[0]
            element = lower_type(argument, scope, types, prefix) if argument.arguments else types.get(scope.resolve(argument.name, argument.span))

            if element is not None and element.nominal:
                name = element.c_name.removeprefix(f"{prefix}_")
                kind = "POLYGLUE_LIST_I32" if element.nominal == "enum" else "POLYGLUE_LIST_U32"
                cpp_name = f"::std::vector<{element.cpp_name}>"
                return NativeType(("list", *element.identity), f"{prefix}_list_{name}", cpp_name, value_kind=kind, array_element=element)

        # A list of records, interface references or DataRef owners carries its own element array, so the element must already be resolved.
        if node.name == ("list",):
            element = owner_element(node.arguments[0], scope, types, prefix)
            c_name = f"{prefix}_list_{payload_name(element, prefix)}"
            return NativeType(("list", *(element.external or element.identity)), c_name, "", record_element=element, captures_tokens=element.captures_tokens)

        if node.name == ("bool",):
            return NativeType(node.name, "uint8_t", "bool", boolean=True)

        if node.name in FLOAT_TYPES:
            name, width = FLOAT_TYPES[node.name]
            return NativeType(node.name, name, name, float_width=width)

        if node.name in VALUE_TYPES:
            return VALUE_TYPES[node.name]

        if node.name in BUFFER_TYPES:
            return BUFFER_TYPES[node.name]

        if node.name in TEMPORAL_TYPES:
            return TEMPORAL_TYPES[node.name]

        if node.name == ("uuid",):
            return UUID

        # Analysis already limits a weak reference to an interface, and a weak ticket never retains its provider.
        if node.name == ("WeakRef",):
            target = lower_type(node.arguments[0], scope, types, prefix)
            return NativeType(("WeakRef", *target.identity), "polyglue_token", "", weak_target=target, captures_tokens=True)

        # Operations, fields, variant cases, lists and optional values lower a Result before this.
        if node.name == ("Result",):
            raise unsupported("A Result crosses only as a parameter, a return value, a field, a variant case, a list element or an optional value", node.span)

        # Source analysis admits void only as a result, and every other builtin type is an integer.
        c_name = "void" if node.name == ("void",) else INTEGER_TYPES[node.name]
        return NativeType(node.name, c_name, c_name)

    if names_parameter(node, types):
        return types[node.name]

    identity = scope.resolve(node.name, node.span)

    # Inside a generic record, a use of another one can pass a parameter on, and no instance has its name.
    if any(passes_parameter(argument, types) for argument in node.arguments):
        arguments = tuple(lower_type(argument, scope, types, prefix) for argument in node.arguments)
        name = types[identity].cpp_name
        return NativeType(identity, "", name, generic=name, generic_arguments=arguments, generic_module=identity[:-1])

    # A generic use names its instance by the definition's module and the canonical instance name.
    if node.arguments:
        identity = (*identity[:-1], instance_name(node, scope, types))

    # Every declaration a type names is lowered, and an alias shares its instance type, which is read again because lowering can refine it.
    return types[types[identity].identity]


# The external types whose mapping in the language converts through an adapter.
def external_adapters(analysis: SourceAnalysis, identities: Iterable[tuple[str, ...]], language: str) -> dict[tuple[str, ...], ExternalTarget]:
    mappings = {identity: analysis.external_types[identity].targets.get(language) for identity in sorted(identities)}
    return {identity: mapping for identity, mapping in mappings.items() if mapping is not None and mapping.adapter is not None}


# The representation of each external type the module describes, which its adapters make and read, also when only another module uses the type.
def external_representations(adapters: Iterable[tuple[str, ...]], scope: SourceScope, types: dict[tuple[str, ...], NativeType], prefix: str) -> dict[tuple[str, ...], NativeType]:
    bodies = {identity: scope.symbols[identity].body for identity in adapters if identity[:-1] == scope.header.name}
    return {identity: lower_type(body.representation, scope, types, prefix) for identity, body in bodies.items() if isinstance(body, ExternalBody)}


# A set holds distinct keys and a map holds entries with distinct keys. Both cross as an element array that the boundary checks for duplicates.
def lower_keyed(node: TypeExpression, scope: SourceScope, types: dict[tuple[str, ...], NativeType], prefix: str) -> NativeType:
    key = lower_type(node.arguments[0], scope, types, prefix)

    # Source analysis admits only portable key types, also for the parameter of a generic record.
    assert key.parameter or key.boolean or key.c_name in KEY_INTEGERS or key.value_kind == "POLYGLUE_VALUE_UTF8" or key.nominal == "enum" or key.uuid

    key_name = payload_name(key, prefix)

    if node.name == ("set",):
        c_name = f"{prefix}_set_{key_name}"
        return NativeType(("set", c_name), c_name, "", set_key=key)

    value = lower_type(node.arguments[1], scope, types, prefix)
    c_name = f"{prefix}_map_{len(key_name)}_{key_name}_{payload_name(value, prefix)}"
    return NativeType(("map", c_name), c_name, "", set_key=key, map_value=value, captures_tokens=value.captures_tokens)


# Elements that need their own storage, such as optionals and inner lists, cross as an array of element values.
def owner_element(argument: TypeExpression, scope: SourceScope, types: dict[tuple[str, ...], NativeType], prefix: str) -> NativeType:
    if argument.external or (argument.builtin and argument.name in {("optional",), ("list",), ("array",)}):
        return lower_type(argument, scope, types, prefix)

    if argument.name == ("Result",):
        return lower_result(argument, scope, types, prefix)

    # A date, a time, a uuid, a set or a map is a fixed run of words or an owned value, so a list of them packs its elements like a list of records.
    if argument.builtin and (argument.name in TEMPORAL_TYPES or argument.name in {("uuid",), ("set",), ("map",), ("WeakRef",)}):
        return lower_type(argument, scope, types, prefix)

    # Numbers and text pack before this, so a DataRef owner is the only other builtin element.
    if argument.builtin:
        return BUFFER_TYPES[argument.name]

    # Every other element is a record, an interface reference or a callback, because enums and flags pack as numbers before this.
    return lower_type(argument, scope, types, prefix) if argument.arguments or names_parameter(argument, types) else types[scope.resolve(argument.name, argument.span)]


# Whether a type is a parameter of the generic record whose fields are lowered. Every other name has its module before it.
def names_parameter(node: TypeExpression, types: Mapping[tuple[str, ...], NativeType]) -> bool:
    return not node.builtin and len(node.name) == 1 and node.name in types


def passes_parameter(node: TypeExpression, types: Mapping[tuple[str, ...], NativeType]) -> bool:
    return names_parameter(node, types) or any(passes_parameter(argument, types) for argument in node.arguments)


def instance_name(node: TypeExpression, scope: SourceScope, types: Mapping[tuple[str, ...], NativeType]) -> str:
    if node.external:
        label = ".".join(node.external)
    elif node.builtin:
        label = node.name[0]
    else:
        identity = scope.resolve(node.name, node.span)
        known = types.get(identity)

        if known is not None and known.instance and not node.arguments:
            return known.instance

        label = ".".join(identity)

    if not node.arguments:
        return label

    return f"{label}<{', '.join(instance_name(argument, scope, types) for argument in node.arguments)}>"


def module_policy(naming: Mapping[tuple[str, ...], NamingPolicy] | None, module: tuple[str, ...]) -> NamingPolicy:
    return naming[module] if naming is not None and module in naming else DEFAULT_NAMING


def declaration_category(declaration: Declaration) -> str:
    if isinstance(declaration.body, RecordBody):
        return "records"

    if isinstance(declaration.body, EnumBody):
        return "flags" if declaration.kind == DeclarationKind.FLAGS else "enums"

    return "callbacks" if isinstance(declaration.body, CallableSignature) else "interfaces"


# A collision between two declarations reports both. A name the generator keeps for itself has no declaration, so it reports only the new one.
def reserve(name: str, used: dict[str, SourceSpan | None], span: SourceSpan) -> None:
    if name in used:
        earlier = used[name]
        raise SemanticError("NATIVE_NAME_COLLISION", f"Native identifier collision: {name}", span, () if earlier is None else (earlier,))

    used[name] = span


# Dart Web runs on the WebAssembly instance of the page, and one web binary cannot hold a JavaScript and a Dart implementation of the same interface.
def check_web_creators(declaration: Declaration, target: str, dart_web: bool) -> None:
    annotations = {annotation.name[0]: annotation for annotation in declaration.metadata.annotations if annotation.name in {("dart", "implementation"), ("javascript", "implementation")}}

    if dart_web and target in {"dart", "wasm"} and len(annotations) == 2:
        raise SemanticError("IMPLEMENTATION_CONFLICT", f"{declaration.name} names implementations in Dart and JavaScript, which share one web binary because targets.dart.web is true. Keep one of them", annotations["javascript"].span, (annotations["dart"].span,))


# The classes named for the languages that reach C++ through the wire bridge.
def wire_creations(declaration: Declaration) -> tuple[tuple[str, str], ...]:
    named = ((language, annotation_value(declaration.metadata, (language, "implementation"))) for language in ("csharp", "dart", "javascript"))
    return tuple((language, name) for language, name in named if name is not None)


# On an interface that names its Swift class, the annotation says where that class is created. Anywhere else it stays rejected.
def creates_on_main_actor(declaration: Declaration, target: str) -> bool:
    names = {annotation.name for annotation in declaration.metadata.annotations}
    return target == "swift" and MAIN_ACTOR <= names and ("swift", "implementation") in names


def annotation_value(metadata: SyntaxMetadata, name: tuple[str, ...]) -> str | None:
    return next((annotation_string(annotation) for annotation in metadata.annotations if annotation.name == name), None)


def check_metadata(metadata: SyntaxMetadata, target: str, extra: frozenset[tuple[str, ...]] = frozenset()) -> None:
    handled = handled_annotations(target) | extra

    for annotation in metadata.annotations:
        rule = ANNOTATIONS[annotation.name]

        if (rule.targets and target not in rule.targets) or annotation.name in handled:
            continue

        raise unsupported(f"@{'.'.join(annotation.name)} is not implemented here for the {target} target", annotation.span)


def unsupported(message: str, span: SourceSpan) -> SemanticError:
    return SemanticError("NATIVE_UNSUPPORTED", message, span)
