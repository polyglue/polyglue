from dataclasses import replace
from functools import partial
from importlib.metadata import version
from os.path import relpath
from pathlib import Path, PurePosixPath

from jinja2 import Environment, PackageLoader, StrictUndefined, TemplateError, TemplateNotFound, TemplateSyntaxError

from polyglue.abi_inventory import AbiInventory
from polyglue.csharp_profile import CsharpProfile
from polyglue.dart_implementations import DartImplementations
from polyglue.dart_profile import DartProfile
from polyglue.dart_web import DartWebProfile
from polyglue.esm_package import EsmPackage
from polyglue.file_header import FileHeader
from polyglue.flutter_plugins import FlutterPlugins
from polyglue.flutter_profile import FlutterProfile
from polyglue.formatting import Formatting
from polyglue.generated_output import publish_native, reusable_manifest
from polyglue.generation_inputs import GenerationInputs
from polyglue.generic_instance import GenericInstance
from polyglue.header_unit import HeaderUnit
from polyglue.header_units import HeaderUnits
from polyglue.implementation_validation import LANGUAGE_NAMES
from polyglue.java_profile import JavaProfile
from polyglue.kotlin_profile import KotlinProfile
from polyglue.language_names import valid_dart_package, valid_java_package, valid_kotlin_package, valid_swift_module
from polyglue.native_constants import c_scalar, c_string, cpp_scalar
from polyglue.native_contract import module_abi
from polyglue.native_defaults import cpp_default, swift_default
from polyglue.native_dependency import NativeDependency
from polyglue.native_lowering import lower_native
from polyglue.native_names import camel_from_snake, cpp_abi_name, hides_standard_header, module_file_stem, valid_cpp_namespace
from polyglue.native_plan import NativePlan
from polyglue.note_renderer import NoteRenderer
from polyglue.objc_profile import ObjcProfile
from polyglue.output_inventory import MANIFEST, OutputInventory
from polyglue.planning_environment import PlanningEnvironment
from polyglue.public_api import NAMED_ARGUMENTS, PublicApi
from polyglue.python_profile import PythonProfile
from polyglue.real_path import real_path
from polyglue.semantic_error import SemanticError
from polyglue.source_analysis import SourceAnalysis
from polyglue.source_config import check_formatting, load_source_config
from polyglue.source_manifest import SourceManifest
from polyglue.source_span import SourceSpan
from polyglue.source_warning import SourceWarning
from polyglue.support_resources import load_native_support
from polyglue.swift_parameters import swift_parameter, swift_parameters
from polyglue.swift_profile import (
    swift_arena_values,
    swift_argument,
    swift_call_label,
    swift_callbacks,
    swift_closure,
    swift_closure_types,
    swift_constant_names,
    swift_descendants,
    swift_identifier,
    swift_inherited,
    swift_label,
    swift_module_name,
    swift_throwing_types,
    swift_type,
    swift_variant_cases,
    validate_swift,
    validate_swift_modules,
)
from polyglue.template_catalog import BUILTIN_NAMESPACE
from polyglue.template_loader import TemplateLoader
from polyglue.wasm_profile import WasmProfile

# The one support plugin of a Flutter app, which every generated plugin depends on.
FLUTTER_SUPPORT = {"flutter-support/pubspec.yaml": "flutter-pubspec.yaml.jinja", "flutter-support/hook/build.dart": "flutter-hook.dart.jinja", "flutter-support/linux/CMakeLists.txt": "flutter-linux.cmake.jinja"}
FLUTTER_ANDROID_SUPPORT = {"flutter-support/android/build.gradle.kts": "flutter-android.gradle.kts.jinja", "flutter-support/android/src/main/kotlin/polyglue/support/flutter/PolyGluePlugin.kt": "flutter-plugin.kt.jinja"}
# The support components each target's generated native sources need. Targets that compile no native sources have no integration file.
INTEGRATION_COMPONENTS = {"c": ("c",), "cpp": ("cpp",), "java": ("jni",), "kotlin": ("jni",), "dart": ("dart",), "wasm": ("wasm",), "objc": ("objc",), "python": ("cpp", "python"), "csharp": ("csharp",)}
# The support files that name the app binary, which the support of these targets opens on first use. They are the same for every module of the app, so one copy serves every bundle.
# The targets that generate an npm package.
ESM_TARGETS = frozenset({"javascript", "typescript"})
BINARY_FILES = {
    "csharp": {"support/csharp/runtime/PolyGlueBinary.cs": "csharp-binary.cs.jinja"},
    "dart": {"dart-support/lib/polyglue_binary.dart": "dart-binary.dart.jinja"},
    "java": {"support/jvm/polyglue/support/PolyGlueBinary.java": "jvm-binary.java.jinja"},
    "kotlin": {"support/jvm/polyglue/support/PolyGlueBinary.java": "jvm-binary.java.jinja"},
    "python": {"python/polyglue_support/binary.py": "python-binary.py.jinja", "support/python/polyglue-binary.cpp": "python-binary.cpp.jinja"},
    "wasm": {"support/wasm/polyglue-binary.mjs": "wasm-binary.mjs.jinja"},
}

# What an operation of a template expression can raise besides the errors of the template engine.
TEMPLATE_EXPRESSION_ERRORS = (ArithmeticError, AttributeError, LookupError, RecursionError, TypeError, ValueError)


class Compiler:
    def __init__(self, config: Path) -> None:
        self.config = config

    @classmethod
    def from_file(cls, config: str | Path) -> "Compiler":
        return cls(Path(config))

    def modules(self) -> tuple[tuple[str, ...], ...]:
        _, _, selected = load_source_config(self.config)
        return selected

    # The warnings of the chosen modules, sorted by location and code.
    def warnings(self, modules: tuple[tuple[str, ...], ...]) -> tuple[SourceWarning, ...]:
        analysis, _, _ = load_source_config(self.config)
        return tuple(warning for warning in analysis.warnings if warning.module in modules)

    # Validation plans the complete output inventory without loading or rendering templates, so unportable paths fail before anything is written.
    def validate(self, target: str, module: tuple[str, ...] | None = None) -> NativePlan:
        plan, span, profile, manifest, dependencies, _ = self.prepare(target, module)
        planned = tuple(self.render(target, plan, profile, manifest, dependencies, PlanningEnvironment())) + tuple(Compiler.support(target, span, profile, manifest.binary))
        problem = OutputInventory.problem(planned)

        if problem is not None:
            raise SemanticError("OUTPUT_INVENTORY", problem, span)

        return plan

    def declared_targets(self, module: tuple[str, ...] | None = None) -> tuple[str, ...]:
        _, manifests, selected = load_source_config(self.config)
        return manifests[self.select(selected, module)].generated_targets

    def prepare_output(self, target: str, module: tuple[str, ...] | None = None) -> Path:
        _, manifests, selected = load_source_config(self.config)
        manifest = manifests[self.select(selected, module)]
        root = manifest.path.parent
        output = root.joinpath(*manifest.output(target).split("/"))
        current = root

        for part in output.relative_to(root).parts[:-1]:
            current = current / part

            try:
                blocked = current.is_symlink() or (current.exists() and not current.is_dir())

                if not blocked:
                    current.mkdir(exist_ok=True)
            except OSError as error:
                raise SemanticError("OUTPUT_WRITE", f"Could not create the output folder {current}: {error.strerror}", self.config_span()) from error

            if blocked:
                raise SemanticError("OUTPUT_PATH", f"Configured output path component is not a plain directory: {current}", self.config_span())

        return output

    # Every bundle owns its whole folder, so the configured outputs of the modules never share one or nest, also where the file system ignores case.
    def check_outputs(self, modules: tuple[tuple[str, ...], ...]) -> None:
        _, manifests, _ = load_source_config(self.config)
        owners: dict[tuple[str, ...], str] = {}

        for module in modules:
            manifest = manifests[module]

            for target in manifest.generated_targets:
                folder = manifest.folder(target)
                parts = tuple(part.casefold() for part in folder.parts)
                conflict = next((owner for other, owner in owners.items() if other[: len(parts)] == parts or parts[: len(other)] == other), None)

                if conflict is not None:
                    raise manifest.document.error("OUTPUT_PATH", f"The {target} output of module {'.'.join(module)} shares its folder with the {conflict}: {folder}", f"targets.{target}.output")

                owners[parts] = f"{target} output of module {'.'.join(module)}"

    def config_span(self) -> SourceSpan:
        return SourceSpan(self.config.as_posix(), 1, 1, 1, 1, 0, 0)

    def select(self, selected: tuple[tuple[str, ...], ...], module: tuple[str, ...] | None) -> tuple[str, ...]:
        if module is None:
            if len(selected) != 1:
                raise SemanticError("MODULE_REQUIRED", "Choose a module when the configuration selects several modules", self.config_span())

            return selected[0]

        if module not in selected:
            raise SemanticError("UNKNOWN_MODULE", f"The configuration does not select module {'.'.join(module)}", self.config_span())

        return module

    # A Dart module that does not own the support package depends on the package of its owner, so its bundle carries no copy of its own. The files that name the app binary belong to the support, so their templates are not part of the template catalog and no override reaches them.
    @staticmethod
    def support(target: str, span: SourceSpan, profile: CsharpProfile | DartProfile | EsmPackage | FlutterProfile | KotlinProfile | ObjcProfile | PythonProfile | WasmProfile | None, binary: str) -> dict[str, bytes]:
        environment = Environment(loader=PackageLoader("polyglue", "support_templates"), undefined=StrictUndefined, keep_trailing_newline=True, trim_blocks=True, lstrip_blocks=True)

        # The plugin runs no native code of its own, because the Dart package carries the support sources.
        if isinstance(profile, FlutterProfile):
            android = FLUTTER_ANDROID_SUPPORT if profile.sources else {}
            templates = FLUTTER_SUPPORT | android if profile.owns_support else {}
            return {name: environment.get_template(template).render(binary=binary, version=version("polyglue"), profile=profile).encode("utf-8") for name, template in templates.items()}

        source = "wasm" if isinstance(profile, EsmPackage) else target
        files = load_native_support(span, target=source)

        if isinstance(profile, DartProfile) and not profile.owns_support:
            return {name: contents for name, contents in files.items() if not name.startswith("dart-support/")}

        scripts = profile.scripts if isinstance(profile, DartProfile) else {}
        named = {name: environment.get_template(template).render(binary=binary, scripts=scripts).encode("utf-8") for name, template in BINARY_FILES.get(source, {}).items()}
        files |= named

        # A package carries only the support modules its JavaScript imports, and the WebAssembly bundle beside it only the native support.
        if isinstance(profile, EsmPackage) or (isinstance(profile, WasmProfile) and not profile.owns_scripts):
            packaged = isinstance(profile, EsmPackage)
            return {name: contents for name, contents in files.items() if name.endswith(".mjs") == packaged}

        return files

    # The generated JavaScript and Dart import the classes the IDL names from one library the module YAML names, so a named class without that library cannot be created.
    @staticmethod
    def check_implementations(plan: NativePlan, span: SourceSpan, target: str, library: str | DartImplementations | None) -> None:
        named = [interface.cpp_name for interface in plan.interfaces if interface.implementation]

        if named and library is None:
            raise SemanticError("IMPLEMENTATION_LIBRARY", f"{', '.join(named)} name a {'JavaScript' if target == 'wasm' else 'Dart'} implementation, so set targets.{target}.implementations to the library that defines it", span)

    # The generated package imports the app types and adapters of external types, and it depends only on the app package that targets.dart.implementations names, so every adapter library is a library of that package.
    @staticmethod
    def check_dart_adapters(plan: NativePlan, span: SourceSpan, implementations: DartImplementations | None) -> None:
        for identity, mapping in plan.adapters.items():
            name = ".".join(identity)
            adapter = mapping.adapter
            assert adapter is not None
            libraries = (*mapping.references, *adapter.references)
            package = f"package:{implementations.package}/" if implementations is not None else None
            foreign = [library for library in libraries if package is None or not library.startswith(package)]

            if foreign:
                raise SemanticError("IMPLEMENTATION_LIBRARY", f"External type {name} imports {', '.join(foreign)} for its dart adapter, so set targets.dart.implementations to a library of the app package that defines the type and the adapter", span)

    # Dart Web calls the core through the generated JavaScript module, which must carry the representation, because a JavaScript adapter would expect the page's own type.
    @staticmethod
    def check_dart_web_bundle(manifest: SourceManifest, span: SourceSpan) -> None:
        if not manifest.dart_web:
            return

        for external in manifest.external_types:
            mapping = external.targets.get("wasm")

            if mapping is not None and mapping.adapter is not None:
                name = ".".join((*manifest.name, external.name))
                raise SemanticError("NATIVE_UNSUPPORTED", f"Dart Web calls the generated JavaScript module, where external type {name} has a wasm adapter. Set targets.wasm.expose_representation in {external.descriptor}, and the Dart adapter converts the representation", span)

    # C uses the representation, and a constant holds its value before any caller exists that a failed adapter could report to. Every target that holds C++ implementation code converts with the C++ adapter as well.
    @staticmethod
    def check_external_uses(analysis: SourceAnalysis, manifest: SourceManifest, target: str) -> None:
        reachable = {manifest.name}.union(*(scope.reachable for scope in analysis.scopes if scope.header.name == manifest.name))

        for (module, identity, position), span in sorted(analysis.external_uses.items()):
            external = analysis.external_types[identity]

            for language in sorted({target, "cpp"} & external.targets.keys()):
                if module not in reachable or external.targets[language].adapter is None or (language != "c" and position != "constant"):
                    continue

                use, reason = ("", "C uses the representation and generates no adapter") if language == "c" else (" as a constant", f"A constant has no caller that a failed {language} adapter could report to")
                raise SemanticError("NATIVE_UNSUPPORTED", f"Module {'.'.join(module)} uses external type {'.'.join(identity)}{use}. {reason}, so set targets.{language}.expose_representation in {external.descriptor}.", span)

    # Two instances of a generic record that differ only in an external type are one C++ template instance where C++ uses the representation, or where two external types share the app's type.
    @staticmethod
    def check_cpp_instances(analysis: SourceAnalysis, manifest: SourceManifest) -> None:
        reachable = {manifest.name}.union(*(scope.reachable for scope in analysis.scopes if scope.header.name == manifest.name))
        adapted = {identity: external.targets["cpp"].type for identity, external in analysis.external_types.items() if "cpp" in external.targets and external.targets["cpp"].adapter is not None}
        spelled: dict[tuple[tuple[str, ...], tuple[str, ...]], GenericInstance] = {}

        for instance in analysis.instances.values():
            if instance.owner not in reachable:
                continue

            first = spelled.setdefault((instance.definition, instance.cpp_arguments(adapted)), instance)

            if first is not instance:
                name = ".".join(instance.definition)
                raise SemanticError("NATIVE_NAME_COLLISION", f"{name}<{', '.join(first.argument_names)}> and {name}<{', '.join(instance.argument_names)}> are the same C++ type. Use one of them, or give each external type a cpp adapter with a type of its own", instance.span)

    # PolyGlue cannot see how the app's type compares, so it converts no key of a set or map. A weak reference owns nothing, while an adapter needs the object it converts. An array packs its numbers in one block.
    @staticmethod
    def check_adapted_types(analysis: SourceAnalysis, plan: NativePlan, target: str) -> None:
        for native_type in NativePlan.reached(plan.held_types):
            element = native_type.set_key or native_type.weak_target or native_type.array_element

            if element is None or not (element.external in plan.cpp_adapters or element.external in plan.adapters):
                continue

            if native_type.set_key:
                reason = "the key of a set or map, and PolyGlue cannot see how the app's type compares"
            elif native_type.weak_target:
                reason = "the target of a weak reference, which owns no object an adapter could convert"
            else:
                reason = "an element of an array, which packs its numbers in one block, while a list converts each element"

            language = target if element.external in plan.adapters else "cpp"
            uses = {position: span for (_, identity, position), span in sorted(analysis.external_uses.items()) if identity == element.external}
            # A generic record that uses its parameter as a key names the external type only as a type argument.
            span = uses.get("key", next(iter(uses.values())))
            raise SemanticError("NATIVE_UNSUPPORTED", f"External type {'.'.join(element.external)} is {reason}. Set targets.{language}.expose_representation in its descriptor to use the representation there.", span)

    def prepare(self, target: str, module: tuple[str, ...] | None, output: Path | None = None) -> tuple[NativePlan, SourceSpan, CsharpProfile | DartProfile | EsmPackage | FlutterProfile | KotlinProfile | ObjcProfile | PythonProfile | WasmProfile | None, SourceManifest, tuple[NativeDependency, ...], SourceAnalysis]:
        if target == "flutter":
            return self.prepare_flutter(module, output)

        if target in ESM_TARGETS:
            return self.prepare_package(target, module)

        span = self.config_span()

        if target not in {"c", "cpp", "dart", "swift", "java", "kotlin", "objc", "wasm", "python", "csharp"}:
            raise SemanticError("TARGET_UNSUPPORTED", f"Generation is not implemented for target: {target}", span)

        analysis, manifests, selected = load_source_config(self.config)
        manifest = manifests[self.select(selected, module)]
        # The YAML is checked for its declared targets, and --target can choose another one.
        check_formatting(manifest.document, target, manifest.formatting[target])
        unmapped = [external for external in manifest.external_types if target not in external.targets]

        if unmapped:
            raise unmapped[0].document.error("EXTERNAL_TYPE_TARGET", f"External type {unmapped[0].name} has no mapping for the target {target}. Add targets.{target} to {unmapped[0].descriptor}.", "targets")

        self.check_external_uses(analysis, manifest, target)

        if target == "cpp":
            self.check_cpp_instances(analysis, manifest)

        header = self.native_header(manifest, target)

        if hides_standard_header(header):
            raise SemanticError("NATIVE_NAME", f"Module {'.'.join(manifest.name)} writes the C header {header}.h, which hides the standard header of the same name wherever its folder is an include path. Rename the module or set targets.{target}.include_prefix.", span)

        c_prefixes = {name: dependency.c_prefix for name, dependency in manifests.items()}
        naming = {name: dependency.naming[target] for name, dependency in manifests.items()} if target != "c" else None
        plan = lower_native(analysis, span, target, manifest.name, c_prefixes, naming, dart_web=manifest.dart_web)

        check_default_name(manifest, plan, target, span)

        # The folder of the declaration headers would otherwise mix with the headers of the support library or the system.
        if target != "swift" and header.casefold() in {"polyglue", "sys"}:
            raise SemanticError("NATIVE_NAME", f"Module {header} writes its declaration headers to the folder {header}, which holds other headers on the include path. Rename the module or set targets.{target}.include_prefix.", span)

        self.check_adapted_types(analysis, plan, target)

        cache: dict[tuple[str, ...], NativeDependency] = {}

        # A dependency is generated separately, so an importing module includes its header through the dependency's own include prefix.
        def dependency(name: tuple[str, ...]) -> NativeDependency:
            if name in cache:
                return cache[name]

            dependency_plan = lower_native(analysis, span, target, name, c_prefixes, naming, dart_web=manifests[name].dart_web)

            # A Swift module publishes its C header under the name of its ABI module, so no Swift module name hides a system header, and an importing module finds its types through the Swift module.
            if target == "swift":
                swift_module = swift_module_name(manifests[name])
                nested = tuple(dependency(item.module) for item in dependency_plan.imports)
                inventory = AbiInventory(dependency_plan, (item.inventory for item in nested))
                checked = dependency_plan.checked_types(frozenset().union(*(item.checked_types for item in nested)))
                cache[name] = NativeDependency(dependency_plan, f"{swift_module}NativeABI", swift_module, inventory, checked, nested)
                return cache[name]

            # The Python and C# glue include the C header of the C++ bundle, so their dependencies publish their headers through the C++ prefix.
            header_target = "cpp" if target in {"python", "csharp"} else target
            prefix = manifests[name].include_prefixes.get(header_target)

            if prefix is None:
                raise SemanticError("NATIVE_IMPORT", f"Set targets.{header_target}.include_prefix in module {'.'.join(name)} so importing modules can include its {header_target} header", span)

            nested = tuple(dependency(item.module) for item in dependency_plan.imports)
            inventory = AbiInventory(dependency_plan, (item.inventory for item in nested))
            checked = dependency_plan.checked_types(frozenset().union(*(item.checked_types for item in nested)))
            published = {language: f"{prefix}/{manifests[name].naming[language].files.stem(name[-1].replace('_', '-'))}" for language in ("c", "cpp")}
            cache[name] = NativeDependency(dependency_plan, published["c"], manifests[name].cpp_namespace or dependency_plan.namespace, inventory, checked, nested, published["cpp"])
            return cache[name]

        dependencies = tuple(dependency(item.module) for item in plan.imports)

        if target == "cpp":
            namespace = manifest.cpp_namespace or plan.namespace

            if not valid_cpp_namespace(namespace):
                raise SemanticError("NATIVE_NAME", f"Invalid derived C++ namespace: {namespace}. Set targets.cpp.namespace to choose a public namespace.", span)

            plan = replace(plan, namespace=namespace)

        if target == "swift":
            validate_swift(plan, span)

        profile = None

        if target == "dart":
            packages: dict[tuple[str, ...], DartProfile] = {}
            folders = {name: manifests[name].folder(target) for name in cache}

            # Each dependency package lives in that module's configured Dart output, and the support package comes from the modules without Dart dependencies. The cache holds a dependency before the modules that import it.
            def support_folder(name: tuple[str, ...]) -> Path:
                roots = {support_folder(item.module) for item in cache[name].plan.imports}
                return folders[name] / "dart-support" if not roots else Compiler.single_support(roots, span)

            for name, item in cache.items():
                packages[name] = DartProfile(item.plan, span, package=manifests[name].dart_package, imports=dict(packages), header=self.include(manifests[name], target), integer_profile=manifests[name].dart_integer_profile)

            folder = real_path(output if output is not None else manifest.folder(target))
            located = {packages[item.module].package: Path(relpath(folders[item.module] / "dart", folder / "dart")).as_posix() for item in plan.imports}

            # An invocation that generates every module it reaches, such as a project, gives all of them the support package of one owner, a module without dependencies first by name. A module whose dependencies are generated on their own uses the support package of their root.
            if set(manifests) == set(selected):
                candidates = {name for name, item in manifests.items() if "dart" in item.targets} | {manifest.name}
                owner = min(candidates, key=lambda name: (bool(manifests[name].dependencies), name))
                owns_support = owner == manifest.name
                owner_folder = folder if owns_support else manifests[owner].folder(target)
                support_package = owner_folder / "dart-support"
                served = [name for name in candidates if manifests[name].dart_web]
            else:
                owns_support = not plan.imports
                support_package = folder / "dart-support" if owns_support else Compiler.single_support({support_folder(item.module) for item in plan.imports}, span)
                served = [manifest.name] if manifest.dart_web else []

            support = Path(relpath(support_package, folder / "dart")).as_posix()
            Compiler.check_implementations(plan, span, "dart", manifest.dart_implementations)
            Compiler.check_dart_adapters(plan, span, manifest.dart_implementations)
            Compiler.check_dart_web_bundle(manifest, span)
            profile = DartProfile(
                plan,
                span,
                package=manifest.dart_package,
                imports=packages,
                header=self.include(manifest, target),
                dependencies=located,
                support=support,
                owns_support=owns_support,
                scripts={".".join(name): manifests[name].naming["wasm"].files.stem(module_file_stem(name)) for name in served},
                version=manifest.version,
                integer_profile=manifest.dart_integer_profile,
                web=manifest.dart_web,
                implementations=manifest.dart_implementations,
                implementations_path=Path(relpath(manifest.dart_implementations.root, folder / "dart")).as_posix() if manifest.dart_implementations is not None else "",
            )

        if target in ("java", "kotlin"):
            check_jvm_packages(manifest, plan, span)
            profile = self.jvm_profiles(target, plan, tuple(cache), manifests, manifest, analysis, c_prefixes, span)

        if target == "objc":
            objc_imports: dict[tuple[str, ...], ObjcProfile] = {}

            # Every dependency is generated on its own, so its profile names the same Objective-C types and module its bundle declares. The cache holds a dependency before the modules that import it.
            for name, item in cache.items():
                objc_imports[name] = ObjcProfile(item.plan, span, module=manifests[name].objc_module, prefix=manifests[name].objc_prefix, imports=dict(objc_imports), header=self.native_header(manifests[name], target), swift_names=manifests[name].objc_swift_names, naming=manifests[name].naming["objc"])

            profile = ObjcProfile(plan, span, module=manifest.objc_module, prefix=manifest.objc_prefix, imports=objc_imports, header=self.native_header(manifest, target), swift_names=manifest.objc_swift_names, naming=manifest.naming["objc"])

        if target == "csharp":
            namespaces: dict[tuple[str, ...], CsharpProfile] = {}

            # A dependency keeps its own namespace and glue, so the importing module refers to its declarations and codecs there, and its glue carries the dependency's word layouts. The cache holds a dependency before the modules that import it.
            for name, item in cache.items():
                namespaces[name] = CsharpProfile(item.plan, span, namespace=manifests[name].csharp_namespace, imports=dict(namespaces))

            profile = CsharpProfile(plan, span, namespace=manifest.csharp_namespace, header=self.include(manifest, target), imports=namespaces)

        if target == "wasm":
            modules: dict[tuple[str, ...], WasmProfile] = {}

            # A dependency keeps its own bundle and ESM specifier, so the importing glue carries its codecs and the importing JavaScript imports its helpers. The cache holds a dependency before the modules that import it.
            for name, item in cache.items():
                modules[name] = WasmProfile(item.plan, span, imports=dict(modules), header=self.include(manifests[name], target), specifier=manifests[name].esm_specifier("wasm"))

            Compiler.check_implementations(plan, span, "wasm", manifest.wasm_implementations)
            profile = WasmProfile(plan, span, imports=modules, header=self.include(manifest, target), implementations=manifest.wasm_implementations, owns_scripts=not manifest.esm_packages)

        if target == "python":
            packages: dict[tuple[str, ...], PythonProfile] = {}

            # A dependency keeps its own Python package, so the importing package refers to its declarations there and its glue carries the dependency's codecs. The cache holds a dependency before the modules that import it.
            for name, item in cache.items():
                packages[name] = PythonProfile(item.plan, span, binary=manifests[name].binary, package=manifests[name].python_package, imports=dict(packages))

            profile = PythonProfile(plan, span, binary=manifest.binary, package=manifest.python_package, header=self.include(manifest, "cpp"), imports=packages)

        return plan, span, profile, manifest, dependencies, analysis

    # The plugin has the names and checks of the Dart package it exports, so it is planned from the Dart target.
    def prepare_flutter(self, module: tuple[str, ...] | None, output: Path | None) -> tuple[NativePlan, SourceSpan, FlutterProfile, SourceManifest, tuple[NativeDependency, ...], SourceAnalysis]:
        _, manifests, selected = load_source_config(self.config)
        manifest = manifests[self.select(selected, module)]

        if "flutter" not in manifest.targets:
            raise SemanticError("TARGET_UNSUPPORTED", f"Declare targets.flutter and targets.dart in the module YAML of {'.'.join(manifest.name)} to generate its Flutter plugin", self.config_span())

        plan, span, dart, _, dependencies, analysis = self.prepare("dart", manifest.name)
        assert isinstance(dart, DartProfile)
        folder = real_path(output if output is not None else manifest.folder("flutter"))
        profile = FlutterPlugins(manifests, selected, span).profile(manifest, dart, folder)
        return plan, span, profile, manifest, dependencies, analysis

    # A package has the JavaScript of the WebAssembly bundle and is planned from it. It imports the packages of its dependencies.
    def prepare_package(self, target: str, module: tuple[str, ...] | None) -> tuple[NativePlan, SourceSpan, EsmPackage, SourceManifest, tuple[NativeDependency, ...], SourceAnalysis]:
        _, manifests, selected = load_source_config(self.config)
        manifest = manifests[self.select(selected, module)]

        if target not in manifest.esm_packages:
            shared = target in manifest.targets
            message = "targets.javascript generates the package with the TypeScript declarations. Choose --target javascript" if shared else f"Declare targets.{target} and targets.wasm in the module YAML of {'.'.join(manifest.name)} to generate its package"
            raise SemanticError("TARGET_UNSUPPORTED", message, self.config_span())

        plan, span, wasm, _, dependencies, analysis = self.prepare("wasm", manifest.name)
        assert isinstance(wasm, WasmProfile)
        peers = {}

        for name, dependency in wasm.imports.items():
            dependency.specifier = manifests[name].esm_specifier(target)
            package = EsmPackage.package_of(dependency.specifier)

            if package is not None:
                peers[package] = manifests[name].version or "*"

        declarations = target == "typescript" or manifest.shares_declarations
        profile = EsmPackage(manifest.esm_specifier(target), manifest.version, wasm, declarations, dict(sorted(peers.items())))
        return plan, span, profile, manifest, dependencies, analysis

    def generate(self, target: str, output: Path, *, module: tuple[str, ...] | None = None, overwrite_owned: bool = False, cleanup_retired: bool = False) -> tuple[str, ...]:
        plan, span, profile, manifest, dependencies, analysis = self.prepare(target, module, output)
        support = Compiler.support(target, span, profile, manifest.binary)
        formatter = manifest.formatters.get(target)
        inputs = GenerationInputs.collect(manifest, analysis, target, version("polyglue"), support, formatter.identity(span) if formatter is not None else None)
        identity = {"format": 1, "module": list(plan.module), "target": target}
        current = reusable_manifest(output, identity)

        # Output whose manifest records the same input fingerprint and whose files are intact is reused without rendering. Template lookup is resolved again, so a changed or newly added override invalidates it. A formatter reads configuration files of its own, so its output is always made again, and publication leaves identical files alone.
        if current is not None and formatter is None and not cleanup_retired and self.reusable(target, manifest, span, inputs, current):
            return tuple(name for name in current["files"] if name not in support)

        loader = TemplateLoader(manifest.templates.get(target), span)
        environment = Environment(loader=loader, undefined=StrictUndefined, keep_trailing_newline=True, trim_blocks=True, lstrip_blocks=True)
        environment.filters["camel"] = camel_from_snake
        environment.filters["cpp_abi"] = cpp_abi_name

        try:
            files = self.render(target, plan, profile, manifest, dependencies, environment)
        except TemplateNotFound as error:
            raise SemanticError("TEMPLATE_MISSING", f"Template {error.name} was not found in targets.{target}.templates or, when inherited, in the built-in catalog", span) from error
        except TemplateSyntaxError as error:
            raise SemanticError("TEMPLATE_SYNTAX", f"Template {error.name} line {error.lineno}: {error.message}", span) from error
        except TemplateError as error:
            raise SemanticError("TEMPLATE_RENDER", f"Template rendering failed: {error.message}", span) from error
        except SemanticError:
            raise
        except TEMPLATE_EXPRESSION_ERRORS as error:
            # An expression of a custom template fails with the error of its operation. Without a custom template the generator itself is wrong, and its error stays as it is.
            custom = sorted(template["source"] for template in loader.selected.values() if not template["source"].startswith(BUILTIN_NAMESPACE))

            if not custom:
                raise

            raise SemanticError("TEMPLATE_RENDER", f"Template rendering failed with the custom templates {', '.join(custom)}: {type(error).__name__}: {error}", span) from error

        header = manifest.file_headers.get(target, FileHeader())
        header_lines = header.lines(".".join(plan.module), inputs.generator_version, manifest.sources)
        formatting = manifest.formatting.get(target, Formatting())
        files = {name: formatting.apply(name, header.apply(name, contents, header_lines), span) for name, contents in files.items()}

        # An explicitly configured formatter runs on the staged files before publication, so its failure leaves the published output unchanged.
        if formatter is not None:
            files = formatter.format(target, files, span)
        templates = dict(sorted(loader.selected.items()))
        # The manifest records each instance the module owns with its arguments, its C name and every specialize name with its visibility.
        c_names = {record.type.instance: record.type.c_name for record in plan.records if record.type.instance}
        specializations = {name: {alias: "public" if public else "private" for alias, instance, public in plan.specializations if instance == name} for name in c_names}
        owners = {name: {"definition": ".".join(instance.definition), "owner": ".".join(instance.owner), "arguments": list(instance.argument_names), "c_name": c_names[name], "specializations": specializations[name]} for name, instance in sorted(analysis.instances.items()) if instance.owner == plan.module}
        metadata = {
            "generator_version": inputs.generator_version,
            "declared_targets": list(manifest.targets),
            "input_fingerprint": inputs.fingerprint(templates),
            "templates": templates,
            "support": {"files": len(support), "sha256": inputs.support},
            "public_api": PublicApi.digest(plan, target, public_package(target, plan, profile, manifest), manifest.naming[target].labels if target in NAMED_ARGUMENTS else ""),
            "abi": module_abi(plan).hex(),
            "generic_owners": owners,
            "capabilities": PublicApi.capabilities(plan),
            "external_types": {external.name: external.manifest_entry() for external in manifest.external_types},
        }
        publish_native(output, plan.module, target, files | support, metadata, overwrite_owned=overwrite_owned, cleanup_retired=cleanup_retired)
        return tuple(files)

    def reusable(self, target: str, manifest: SourceManifest, span: SourceSpan, inputs: GenerationInputs, current: dict) -> bool:
        recorded = current.get("templates")

        if not isinstance(recorded, dict) or current.get("input_fingerprint") is None:
            return False

        loader = TemplateLoader(manifest.templates.get(target), span)
        environment = Environment(loader=loader)

        try:
            for template in recorded:
                loader.get_source(environment, template)
        except (TemplateNotFound, TemplateSyntaxError):
            return False

        return inputs.fingerprint(dict(sorted(loader.selected.items()))) == current["input_fingerprint"]

    # Java and Kotlin share one set of model classes when Java owns them, so both profiles of a module are built and validated together, each from the plan of its own target. Generating either target then checks the same names and erasures, and Kotlin names the classes and codecs the Java bundle declares, also for a dependency whose models Java owns.
    def jvm_profiles(self, target: str, plan: NativePlan, names: tuple[tuple[str, ...], ...], manifests: dict[tuple[str, ...], SourceManifest], manifest: SourceManifest, analysis: SourceAnalysis, c_prefixes: dict[tuple[str, ...], str | None], span: SourceSpan) -> KotlinProfile:
        def lowered(language: str, name: tuple[str, ...]) -> NativePlan:
            if language == target and name == manifest.name:
                return plan

            naming = {module: dependency.naming[language] for module, dependency in manifests.items()}
            return lower_native(analysis, span, language, name, c_prefixes, naming, dart_web=manifests[name].dart_web)

        # Every dependency is generated on its own, so its profile allocates the same names its bundle declares. The names come in dependency order, before the modules that import them.
        uses_java = target == "java" or "java" in manifest.targets
        uses_kotlin = target == "kotlin" or "kotlin" in manifest.targets
        java_profiles: dict[tuple[str, ...], JavaProfile] = {}

        for name in names:
            if target == "java" or "java" in manifests[name].targets:
                java_profiles[name] = JavaProfile(lowered("java", name), span, package=manifests[name].java_package, imports=dict(java_profiles), shared=shares_models(manifests[name]))

        java = JavaProfile(lowered("java", manifest.name), span, package=manifest.java_package, imports=java_profiles, header=self.native_header(manifest, "java"), shared=shares_models(manifest)) if uses_java else None
        kotlin = None

        if uses_kotlin:
            kotlin_imports: dict[tuple[str, ...], KotlinProfile] = {}

            for name in names:
                dependency_plan = lowered("kotlin", name)
                models = java_profiles.get(name) if shares_models(manifests[name]) else None
                kotlin_imports[name] = KotlinProfile(dependency_plan, span, package=kotlin_package(manifests[name], dependency_plan), min_sdk=manifests[name].kotlin_min_sdk, imports=dict(kotlin_imports), models=models)

            kotlin = KotlinProfile(lowered("kotlin", manifest.name), span, package=kotlin_package(manifest, plan), min_sdk=manifest.kotlin_min_sdk, imports=kotlin_imports, header=self.native_header(manifest, "kotlin"), models=java if shares_models(manifest) else None)

        profile = java if target == "java" else kotlin
        assert profile is not None
        return profile

    # An include prefix publishes the module's umbrella headers under include/<prefix>. The C and the C++ header each follow the file naming of their own language.
    @staticmethod
    def native_header(manifest: SourceManifest, target: str, language: str = "c") -> str:
        include_prefix = manifest.include_prefixes.get(target)
        files = manifest.naming[language].files

        if target == "swift":
            return f"native-abi/{swift_module_name(manifest)}NativeABI"

        if include_prefix is None:
            return files.stem(module_file_stem(manifest.name))

        return f"include/{include_prefix}/{files.stem(manifest.name[-1].replace('_', '-'))}"

    # The include spelling of a bundle's own C or C++ header: its file, or the published path when the module sets an include prefix.
    @staticmethod
    def include(manifest: SourceManifest, target: str, language: str = "c") -> str:
        header = PurePosixPath(f"{Compiler.native_header(manifest, target, language)}.{'h' if language == 'c' else 'hpp'}")
        return f'"{header}"' if manifest.include_prefixes.get(target) is None else f"<{header.relative_to('include')}>"

    # Dart resolves one package per name, so every dependency of a Dart module must reach the same support package.
    @staticmethod
    def single_support(folders: set[Path], span: SourceSpan) -> Path:
        if len(folders) != 1:
            raise SemanticError("DART_SUPPORT", "The Dart dependencies of a module use different support packages. Generate the modules from one project file", span)

        return next(iter(folders))

    # A header under include/ is reached through its prefix, so the folder above the prefix is the include directory.
    @staticmethod
    def include_folder(header: PurePosixPath) -> str:
        if header.parts[0] == "include":
            return "/include"

        return "" if header.parent == PurePosixPath(".") else f"/{header.parent}"

    # The headers of one declaration live in a folder named after the module, so a declaration named like a standard header never hides it. They include each other by relative path.
    @staticmethod
    def declaration_headers(unit: HeaderUnit, headers: HeaderUnits, folder: str, abi: AbiInventory, context: dict[str, object], environment: Environment) -> dict[str, bytes]:
        if unit.plan is None:
            template = environment.get_template("native/forward.h.jinja")
            return {f"{folder}/{headers.file(unit.name, extension)}": template.render(guard=f"{unit.guard}_{extension.upper()}", target_header=headers.file(unit.includes[0], extension)).encode("utf-8") for extension in headers.files}

        modules = headers.modules(unit.plan)
        dependencies = [dependency for dependency in context["dependencies"] if dependency.plan.module in modules]
        public = replace(unit.plan, interfaces=tuple(interface for interface in unit.plan.interfaces if not interface.statics_of))
        statics = tuple(interface for interface in unit.plan.interfaces if interface.statics_of)
        scope = {**context, "guard": unit.guard, "dependencies": dependencies, "abi": AbiInventory(unit.plan, (abi,))}
        plans = {"h": unit.plan, "hpp": public}
        files: dict[str, bytes] = {}

        for extension, naming in headers.files.items():
            template = environment.get_template(f"native/declarations.{extension}.jinja")
            includes = tuple(naming.stem(name) for name in unit.includes)
            files[f"{folder}/{headers.file(unit.name, extension)}"] = template.render({**scope, "plan": plans[extension], "includes": includes}, c_header=f'"{headers.file(unit.name, "h")}"', statics=statics).encode("utf-8")

        return files

    # The plan without the hidden contracts of the static operations.
    @staticmethod
    def public_plan(plan: NativePlan) -> NativePlan:
        return replace(plan, interfaces=tuple(interface for interface in plan.interfaces if not interface.statics_of))

    def render(self, target: str, plan: NativePlan, profile: CsharpProfile | DartProfile | EsmPackage | FlutterProfile | KotlinProfile | ObjcProfile | PythonProfile | WasmProfile | None, manifest: SourceManifest, dependencies: tuple[NativeDependency, ...], environment: Environment) -> dict[str, bytes]:
        if isinstance(profile, FlutterProfile):
            return profile.render(environment, plan)

        if isinstance(profile, EsmPackage):
            environment.globals["notes"] = NoteRenderer(plan.notes, "typescript")
            return profile.render(environment, Compiler.public_plan(plan))

        abi = AbiInventory(plan, (dependency.inventory for dependency in dependencies))
        checked_types = plan.checked_types(frozenset().union(*(dependency.checked_types for dependency in dependencies)))
        external = {native_type.identity: dependency.namespace for dependency in dependencies for item in plan.imports if item.module == dependency.plan.module for native_type in item.types}
        # An instance of a generic record another module defines specializes that module's template in its namespace.
        namespaces = {dependency.plan.module: dependency.namespace for dependency in dependencies}
        specialized = {record.type.identity: namespaces[record.type.generic_module] for record in plan.records if record.type.generic_module in namespaces}
        header = self.native_header(manifest, target)
        c_header = self.include(manifest, target)

        # A base interface of another module is named in its own namespace.
        foreign = {".".join(identity): namespace for identity, namespace in external.items()}
        containers = {name: namespaces[module] for name, module in plan.inherited_containers.items()}
        context = {"plan": plan, "abi": abi, "checked_types": checked_types, "dependencies": dependencies, "external": external, "specialized": specialized, "foreign": foreign, "containers": containers}
        note_style = {"wasm": "typescript"}.get(target, target)
        environment.globals.update(c_notes=NoteRenderer(plan.notes, "c"), notes=NoteRenderer(plan.notes, note_style, plan.availability))
        environment.globals.update(c_scalar=c_scalar, cpp_scalar=cpp_scalar, c_string=c_string, members={(definition.type.c_name, member.value): member.c_name for definition in plan.named_enums for member in definition.members})
        # An app can hold copies of these C headers from several bundles, so every target writes the same ones and their guards agree. Only the Swift importer reads the Swift one, which has a name of its own.
        naming = {"h": manifest.naming["c"].files} | ({"hpp": manifest.naming["cpp"].files} if target == "cpp" else {})
        headers = HeaderUnits(plan, self.config_span(), naming) if target != "swift" else None
        units = headers.units() if headers is not None else ()
        folder = PurePosixPath(header).name
        declared = [unit.name for unit in units if unit.plan is not None]
        context.update(units=[f"{folder}/{naming['h'].stem(name)}" for name in declared], module=plan, guard=plan.guard, includes=())
        files = {f"{header}.h": environment.get_template("native/bindings.h.jinja").render(context).encode("utf-8"), "polyglue-abi.json": abi.document()}

        # The hidden statics contracts exist only in the C header and the C++ statics bridge. Every other template sees the public interfaces.
        statics = tuple(interface for interface in plan.interfaces if interface.statics_of)
        plan = Compiler.public_plan(plan)
        context["plan"] = plan

        declarations: dict[str, bytes] = {}

        if headers is not None:
            environment.filters["cpp_default"] = cpp_default

            for unit in units:
                declarations.update(self.declaration_headers(unit, headers, header, abi, context, environment))

        files.update(declarations)

        if target == "cpp":
            cpp_header = self.native_header(manifest, target, "cpp")
            cpp_units = [f"{folder}/{naming['hpp'].stem(name)}" for name in declared]
            files[f"{cpp_header}.hpp"] = environment.get_template("native/bindings.hpp.jinja").render(context, c_header=c_header, units=cpp_units).encode("utf-8")

            # The C functions that reach the C++ static operations need one definition, so they live in a source file the application compiles.
            if statics:
                files[f"{cpp_header}.cpp"] = environment.get_template("native/statics.cpp.jinja").render(context, statics=statics, c_header=c_header, cpp_header=self.include(manifest, target, "cpp")).encode("utf-8")

        if target == "swift":
            swift_module = swift_module_name(manifest)
            interfaces = (*plan.interfaces, *(interface for dependency in dependencies for interface in dependency.plan.interfaces))
            call_only = frozenset(interface.cpp_name for interface in interfaces if not interface.implementable_in("swift"))
            environment.globals.update(call_only=call_only, descendants=swift_descendants(plan), swift_inherited=swift_inherited, swift_parameters=partial(swift_parameters, words=plan.words), weak_targets=plan.weak_targets)
            # The closure of an imported callback names the types of its signature, which can come from any module its own module reaches.
            reached = NativeDependency.reached(dependencies)
            callbacks = swift_callbacks(plan, *(dependency.plan for dependency in reached))
            external = {identity: dependency.namespace for dependency in reached for identity in dependency.plan.declared_identities}
            closure_types = swift_closure_types(plan, callbacks)
            swift_imports = {dependency.namespace for dependency in dependencies} | {external[item.identity] for item in closure_types if item.identity in external}
            # An imported callback can name the host type of an external type this module never names itself.
            named_adapters = {identity: mapping for source in (*(dependency.plan for dependency in reached), plan) for identity, mapping in source.adapters.items()}
            validate_swift_modules((plan, *(dependency.plan for dependency in reached)), swift_imports, self.config_span())
            environment.globals.update(callbacks=callbacks, swift_closure=lambda invoke: swift_closure(invoke, call_only, external, callbacks, named_adapters))
            environment.filters["swift_parameter"] = swift_parameter
            environment.filters.update(
                swift_default=lambda field, members: swift_default(field, members, lambda native_type: swift_type(native_type, external=external)),
                swift_id=swift_identifier,
                swift_label=swift_label,
                swift_argument=swift_argument,
                swift_call_label=swift_call_label,
                swift_type=lambda native_type, escaping=False, sendable=False: swift_type(native_type, call_only, callbacks, external, escaping, sendable, adapters=named_adapters),
            )
            adapted_types = plan.adapted_types("swift")
            # The module that owns an external type converts it for the modules that import it, so only the owner compiles with the adapter.
            imported_adapters = {identity for dependency in dependencies for identity in dependency.plan.adapters if identity[:-1] == dependency.plan.module}
            converted_adapters = {identity: mapping for identity, mapping in plan.adapters.items() if identity not in imported_adapters}
            # The modules that declare the host types and adapters of the Swift mappings, which the generated file imports.
            adapter_references = [reference for mapping in converted_adapters.values() for reference in mapping.adapter.references]
            host_types = {**plan.adapters, **{item.external: named_adapters[item.external] for item in closure_types if item.external in named_adapters}}
            adapter_imports = sorted({reference for mapping in host_types.values() for reference in mapping.references}.union(adapter_references))
            environment.globals.update(adapted_types=adapted_types, converted_adapters=converted_adapters, external_representations=plan.external_representations, adapter_imports=adapter_imports)
            throwing_types = swift_throwing_types(plan).union(adapted_types, *(swift_throwing_types(dependency.plan) for dependency in dependencies))
            arena_values = swift_arena_values(plan)
            constant_names = swift_constant_names(plan, self.config_span())
            stem = module_file_stem(manifest.name)
            swift_file = f"{plan.files.stem(stem)}.swift"
            # A base interface of another module adopts the derived interfaces of this module first and then asks the Swift module that declares it.
            owners = {interface.c_name: dependency.namespace for dependency in dependencies for interface in dependency.plan.interfaces}
            foreign_bases = [(owners[c_name], ancestor) for c_name, ancestor in sorted({ancestor.c_name: ancestor for interface in plan.interfaces for ancestor in interface.ancestors if ancestor.c_name in owners}.items())]
            files[swift_file] = (
                environment.get_template("swift/bindings.swift.jinja")
                .render(plan=plan, throwing_types=throwing_types, members=plan.enum_member_names, variant_cases=swift_variant_cases(plan), arena_values=arena_values, constant_names=constant_names, swift_module=swift_module, swift_imports=sorted(swift_imports), foreign_bases=foreign_bases)
                .encode("utf-8")
            )
            files["native-abi/module.modulemap"] = environment.get_template("swift/module.modulemap.jinja").render(swift_module=swift_module).encode("utf-8")

            # Swift creates the classes the IDL names in a file the app compiles, because the package cannot name the app's types, and a C file in the package declares them while the app binary loads.
            created = [interface for interface in plan.interfaces if interface.implementation]
            implementations = f"implementations/{plan.files.stem(f'{stem}-implementations')}"

            if created:
                files[f"{implementations}.swift"] = environment.get_template("swift/implementations.swift.jinja").render(plan=plan, interfaces=created, swift_module=swift_module).encode("utf-8")
                files[f"{implementations}.c"] = environment.get_template("swift/implementations.c.jinja").render(plan=plan, interfaces=created, swift_module=swift_module).encode("utf-8")

            # A module without Swift dependencies is one SwiftPM package, so a consumer depends on its folder and imports the module. Only the generated Swift source belongs to the module target.
            # A module with Swift adapters compiles them beside the generated source, against the app's own modules, so the app declares that target itself.
            if not dependencies and not plan.adapters:
                entries = {PurePosixPath(name).parts[0] for name in files} | {"support", MANIFEST}
                excluded = sorted(entries - {swift_file})
                files["Package.swift"] = environment.get_template("swift/package.swift.jinja").render(swift_module=swift_module, excluded=excluded, source=swift_file, implementations=PurePosixPath(implementations).name if created else "").encode("utf-8")

        if profile is not None:
            files.update(profile.render(environment, plan))

        # The Dart Web implementation is generated beside the native one, and the package entry picks one of them through conditional exports.
        if isinstance(profile, DartProfile) and profile.web:
            files.update(DartWebProfile(profile, plan).render(environment, plan))

        components = INTEGRATION_COMPONENTS.get(target)

        # Every bundle that compiles native sources gets one integration file, so a consumer attaches it to its target instead of listing support files.
        if components is not None:
            sources = sorted(name for name in files if name.endswith((".c", ".cpp", ".mm")))
            folders = sorted({Compiler.include_folder(PurePosixPath(name)) for name in files if name.endswith(".h") and name not in declarations} | {""})
            module = "_".join(manifest.name).replace("-", "_")
            binary_source = "support/python/polyglue-binary.cpp" if target == "python" else None
            files["polyglue-integration.cmake"] = environment.get_template("native/integration.cmake.jinja").render(module=module, language=target, components=components, sources=sources, include_dirs=folders, arc=target == "objc", binary=manifest.binary, binary_source=binary_source).encode("utf-8")

        # A Kotlin bundle also carries a Gradle snippet that adds its sources, so a consumer applies one file instead of listing source folders. Bundles from one generator share one support copy.
        if target == "kotlin":
            module = "_".join(manifest.name).replace("-", "_")
            files["polyglue-integration.gradle"] = environment.get_template("kotlin/integration.gradle.jinja").render(module=module, identity=f"polyglue {version('polyglue')} for the app binary {manifest.binary}").encode("utf-8")

        # A C# bundle carries the MSBuild file a project imports, which names the assembly every module of the app compiles into.
        if target == "csharp":
            module = ".".join(manifest.name)
            identity = f"polyglue {version('polyglue')} for the app binary {manifest.binary}"
            files["polyglue-integration.props"] = environment.get_template("csharp/integration.props.jinja").render(module=module, target="".join(plan.words.resolve(part, "PascalCase") for part in manifest.name), identity=identity, assembly=manifest.csharp_assembly).encode("utf-8")

        return files


# Java owns the records, enums, flags and variants of a module that declares both JVM targets, unless its YAML gives them to Kotlin (section 9.5).
def shares_models(manifest: SourceManifest) -> bool:
    return "kotlin" in manifest.targets and manifest.kotlin_model_source == "java"


# The effective names a consumer imports a module with. The C names already carry their prefix, and the WebAssembly bundle is imported by its file.
def public_package(target: str, plan: NativePlan, profile: CsharpProfile | DartProfile | EsmPackage | FlutterProfile | KotlinProfile | ObjcProfile | PythonProfile | WasmProfile | None, manifest: SourceManifest) -> tuple[str, ...]:
    if isinstance(profile, CsharpProfile):
        return (profile.namespace, manifest.csharp_assembly or "")

    if isinstance(profile, ObjcProfile):
        return (profile.module, profile.prefix)

    if isinstance(profile, EsmPackage):
        return (profile.name,)

    if isinstance(profile, DartProfile | FlutterProfile | KotlinProfile | PythonProfile):
        return (profile.package,)

    return {"cpp": (plan.namespace,), "swift": (swift_module_name(manifest),)}.get(target, ())


# A module name can be a word the target language refuses as the name of a package or a module, which only a setting of that target can replace.
def check_default_name(manifest: SourceManifest, plan: NativePlan, target: str, span: SourceSpan) -> None:
    names = {
        "java": ("package", valid_java_package, manifest.java_package or plan.namespace.replace("::", ".")),
        "kotlin": ("package", valid_kotlin_package, kotlin_package(manifest, plan) or plan.namespace.replace("::", ".")),
        "dart": ("package", valid_dart_package, manifest.dart_package or plan.namespace.replace("::", "_")),
        "swift": ("module", valid_swift_module, swift_module_name(manifest)),
    }

    if target not in names:
        return

    setting, valid, name = names[target]

    if not valid(name):
        raise SemanticError("NATIVE_NAME", f"Module {'.'.join(manifest.name)} would generate the {LANGUAGE_NAMES[target]} {setting} {name}, which the language reserves. Set targets.{target}.{setting}", span)


# Java and Kotlin declare different classes for the same interface, a CompletableFuture one and a suspend one, so a module with both needs two packages. The check reads the declared targets, so it does not depend on the target an invocation selects.
def check_jvm_packages(manifest: SourceManifest, plan: NativePlan, span: SourceSpan) -> None:
    if "java" not in manifest.targets or "kotlin" not in manifest.targets:
        return

    java_package = manifest.java_package or plan.namespace.replace("::", ".")

    if kotlin_package(manifest, plan) != java_package:
        return

    raise SemanticError("JVM_PACKAGE_CONFLICT", f"Java and Kotlin bindings would both declare their classes in {java_package}. Leave targets.kotlin.package out to use {java_package}.kotlin, or give it another package", span)


# When a module also declares Java, the Java bindings own the JVM package, so the Kotlin bindings default to its `kotlin` subpackage and both can live in one app.
def kotlin_package(manifest: SourceManifest, plan: NativePlan) -> str | None:
    if manifest.kotlin_package is not None or "java" not in manifest.targets:
        return manifest.kotlin_package

    java_package = manifest.java_package or plan.namespace.replace("::", ".")
    return f"{java_package}.kotlin"
