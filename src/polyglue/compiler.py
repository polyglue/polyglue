from collections.abc import Container
from functools import cached_property
from importlib.metadata import version
from os.path import relpath
from pathlib import Path, PurePosixPath

from jinja2 import Environment, PackageLoader, StrictUndefined, TemplateError, TemplateNotFound, TemplateSyntaxError

from polyglue.csharp_profile import CsharpProfile
from polyglue.dart_implementations import DartImplementations
from polyglue.dart_profile import DartProfile
from polyglue.file_header import FileHeader
from polyglue.formatting import Formatting
from polyglue.generated_bundle import GeneratedBundle
from polyglue.generation_inputs import GenerationInputs
from polyglue.generic_instance import GenericInstance
from polyglue.implementation_validation import LANGUAGE_NAMES
from polyglue.instance_naming import InstanceNaming
from polyglue.invocation import Invocation
from polyglue.java_profile import JavaProfile
from polyglue.jni_bundle import JniBundle
from polyglue.jvm_profile import JvmProfile
from polyglue.kotlin_profile import KotlinProfile
from polyglue.language_names import valid_dart_package, valid_java_package, valid_kotlin_package, valid_swift_module
from polyglue.native_bundle import NativeBundle
from polyglue.native_contract import module_abi
from polyglue.native_lowering import lower_native
from polyglue.native_module import NativeModule, NativeModules
from polyglue.native_names import camel_from_snake, module_file_stem, module_folder, valid_cpp_namespace
from polyglue.native_plan import NativePlan
from polyglue.note_renderer import NoteRenderer
from polyglue.objc_profile import ObjcProfile
from polyglue.output_error import output_error
from polyglue.output_inventory import OutputInventory
from polyglue.planning_environment import PlanningEnvironment
from polyglue.project_manifest import ProjectManifest
from polyglue.public_api import NAMED_ARGUMENTS, PublicApi
from polyglue.publication import Publication
from polyglue.python_profile import PythonProfile
from polyglue.real_path import real_path
from polyglue.semantic_error import SemanticError
from polyglue.source_analysis import SourceAnalysis
from polyglue.source_config import check_formatting, load_source_config, valid_python_package
from polyglue.source_manifest import SourceManifest
from polyglue.source_span import SourceSpan
from polyglue.source_warning import SourceWarning
from polyglue.support_folder import SupportFolder
from polyglue.support_resources import load_shared_support
from polyglue.swift_module import SwiftModule
from polyglue.swift_profile import SwiftProfile
from polyglue.template_catalog import BUILTIN_NAMESPACE
from polyglue.template_loader import TemplateLoader
from polyglue.wasm_profile import WasmProfile

# The support files that name the app binary, for the languages whose support opens it, and the description of the Dart package. An app with Kotlin or Java loads its library itself.
BINARY_FILES = {
    "csharp": {"csharp/Internal/Binary.cs": "csharp-binary.cs.jinja"},
    "dart": {"dart/lib/src/polyglue_binary.dart": "dart-binary.dart.jinja", "dart/pubspec.yaml": "dart-pubspec.yaml.jinja"},
    "python": {"python/polyglue_support/binary.py": "python-binary.py.jinja", "python/polyglue-binary.cpp": "python-binary.cpp.jinja"},
    "wasm": {"wasm/polyglue-binary.mjs": "wasm-binary.mjs.jinja"},
}

# The folders of a module, one for each language and one for the C++ code that connects them.
LANGUAGE_FOLDERS = ("bridge", "c", "cpp", "csharp", "dart", "java", "js", "kotlin", "objc", "python", "swift")

# What one bundle is rendered from: its plan, the place errors name, the language profile, the configuration, the imported modules and the analysis.
type PreparedBundle = tuple[NativePlan, SourceSpan, CsharpProfile | DartProfile | JvmProfile | ObjcProfile | PythonProfile | SwiftProfile | WasmProfile | None, SourceManifest, SourceAnalysis]

# What an operation of a template expression can raise besides the errors of the template engine.
TEMPLATE_EXPRESSION_ERRORS = (ArithmeticError, AttributeError, LookupError, RecursionError, TypeError, ValueError)


class Compiler:
    def __init__(self, config: Path) -> None:
        self.config = config
        self.plans: dict[tuple[str, tuple[str, ...]], NativePlan] = {}

    # One command reads and analyzes the project once, so every module and target sees the same files and none is parsed again.
    @cached_property
    def project(self) -> tuple[SourceAnalysis, dict[tuple[str, ...], SourceManifest], tuple[tuple[str, ...], ...]]:
        return load_source_config(self.config)

    # The plan of a module in one language, which the module and every module that imports it read.
    def lowered(self, language: str, name: tuple[str, ...]) -> NativePlan:
        plan = self.plans.get((language, name))

        if plan is None:
            analysis, manifests, _ = self.project
            c_prefixes = {module: manifest.c_prefix for module, manifest in manifests.items()}
            naming = {module: manifest.naming[language] for module, manifest in manifests.items()} if language != "c" else None
            plan = lower_native(analysis, self.config_span(), language, name, c_prefixes, naming, dart_web=manifests[name].dart_web)
            self.plans[language, name] = plan

        return plan

    @classmethod
    def from_file(cls, config: str | Path) -> "Compiler":
        return cls(Path(config))

    def modules(self) -> tuple[tuple[str, ...], ...]:
        _, _, selected = self.project
        return selected

    # The warnings of the chosen modules, sorted by location and code.
    def warnings(self, modules: tuple[tuple[str, ...], ...]) -> tuple[SourceWarning, ...]:
        analysis, _, _ = self.project
        return tuple(warning for warning in analysis.warnings if warning.module in modules)

    # Validation plans the complete output inventory without loading or rendering templates, so unportable paths fail before anything is written.
    def validate(self, target: str, module: tuple[str, ...] | None = None) -> NativePlan:
        plan, span, profile, manifest, _ = self.prepare(target, module)
        problem = OutputInventory.problem(self.render(target, plan, profile, manifest, {language: PlanningEnvironment() for language in Compiler.template_languages(target)}))

        if problem is not None:
            raise SemanticError("OUTPUT_INVENTORY", problem, span)

        return plan

    def declared_targets(self, module: tuple[str, ...] | None = None) -> tuple[str, ...]:
        _, manifests, selected = self.project
        return manifests[self.select(selected, module)].targets

    # Creates the folders above the support folder, which is then written as a whole.
    def create_parents(self, root: Path, path: str) -> Path:
        output = root.joinpath(*path.split("/"))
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

    # Each module has a folder of its own, which its targets can share, so the code of two modules never mixes, also where the file system ignores case.
    def check_outputs(self, modules: tuple[tuple[str, ...], ...]) -> None:
        _, manifests, _ = self.project
        owners: dict[tuple[str, ...], tuple[str, ...]] = {}

        for manifest, target in ((manifests[module], target) for module in modules for target in manifests[module].targets):
            folder = manifest.folder(target)
            parts = Compiler.folded(folder)
            nested = next((module for other, module in owners.items() if other != parts and (other[: len(parts)] == parts or parts[: len(other)] == other)), None)
            conflict = nested or owners.get(parts, manifest.name)

            if nested is not None or conflict != manifest.name:
                raise manifest.document.error("OUTPUT_PATH", f"The {target} output of module {'.'.join(manifest.name)} shares its folder with module {'.'.join(conflict)}: {folder}", f"targets.{target}.output")

            owners[parts] = manifest.name

        support = Compiler.folded(self.support_folder())

        for folder, module in owners.items():
            if folder[: len(support)] == support or any(support[: len(folder) + 1] == (*folder, language) for language in LANGUAGE_FOLDERS):
                raise SemanticError("OUTPUT_PATH", f"The support folder shares its place with the code of module {'.'.join(module)}: {self.support_folder()}. Set project.support to a folder of its own.", self.config_span())

    @staticmethod
    def folded(folder: Path) -> tuple[str, ...]:
        return tuple(part.casefold() for part in folder.parts)

    def support_folder(self) -> Path:
        invocation = self.invocation()
        return real_path(invocation.root.joinpath(*invocation.support_output.split("/")))

    def invocation(self) -> Invocation:
        _, manifests, _ = self.project
        return next(iter(manifests.values())).invocation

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

    # The support of every target the project declares, with the files that name its app binary.
    @cached_property
    def shared_support(self) -> tuple[dict[str, bytes], tuple[str, ...]]:
        _, manifests, _ = self.project
        targets = tuple(sorted({target for manifest in manifests.values() for target in manifest.targets}))

        if not targets:
            raise SemanticError("TARGET_REQUIRED", "Declare targets in at least one module YAML, because the support folder holds what they need", self.config_span())

        binary = next(iter(manifests.values())).binary
        environment = Environment(loader=PackageLoader("polyglue", "support_templates"), undefined=StrictUndefined, keep_trailing_newline=True, trim_blocks=True, lstrip_blocks=True)
        # Dart Web loads the binary through the JavaScript of the support.
        needed = {*targets, "wasm"} if any(manifest.dart_web for manifest in manifests.values()) else {*targets}
        files = load_shared_support(self.config_span(), frozenset(needed))

        for target in sorted(needed):
            for name, template in BINARY_FILES.get(target, {}).items():
                files[name] = environment.get_template(template).render(binary=binary, support=self.support_folder().name, version=version("polyglue")).encode("utf-8")

        return files, targets

    # Writes the one support folder of the project in place of an older one.
    def copy_support(self) -> tuple[Path, tuple[str, ...]]:
        files, targets = self.shared_support
        self.check_outputs(self.modules())
        invocation = self.invocation()
        _, manifests, _ = self.project
        output = self.create_parents(invocation.root, invocation.support_output)
        metadata = {"generator_version": version("polyglue"), "binary": next(iter(manifests.values())).binary, "targets": list(targets), "sha256": GenerationInputs.support_identity(files)}
        SupportFolder(invocation.root.absolute(), output.absolute()).replace(files, metadata)
        return output, tuple(files)

    # The generated code compiles against the support of the same version, so an older or missing copy stops the run before a file changes.
    def check_support(self, jobs: tuple[tuple[tuple[str, ...], tuple[str, ...]], ...]) -> None:
        folder = self.support_folder()
        manifest = SupportFolder.manifest(folder)
        command = f"Run polyglue support --config {self.config.as_posix()}"
        files, declared = self.shared_support
        missing = sorted({target for _, targets in jobs for target in targets} - set(declared))

        if missing:
            raise SemanticError("SUPPORT_FOLDER", f"The support folder holds only what the declared targets need, and no module declares {', '.join(missing)}. Add targets.{missing[0]} to the module YAML. {command}.", self.config_span())

        if manifest is None:
            raise SemanticError("SUPPORT_FOLDER", f"The generated code needs the support library in {folder}. {command}.", self.config_span())

        if manifest.get("sha256") != GenerationInputs.support_identity(files):
            raise SemanticError("SUPPORT_FOLDER", f"The support library in {folder} is from PolyGlue {manifest.get('generator_version')} or from other targets or another app binary, and this is PolyGlue {version('polyglue')}. {command}.", self.config_span())

    # The generated JavaScript and Dart import the classes the IDL names from one library the module YAML names, so a named class without that library cannot be created.
    @staticmethod
    def check_implementations(plan: NativePlan, span: SourceSpan, target: str, library: str | DartImplementations | None) -> None:
        named = [interface.cpp_name for interface in plan.interfaces if interface.implementation]

        if named and library is None:
            raise SemanticError("IMPLEMENTATION_LIBRARY", f"{', '.join(named)} {'names' if len(named) == 1 else 'name'} a {'JavaScript' if target == 'wasm' else 'Dart'} implementation, so set targets.{target}.implementations to the library that defines it", span)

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

    # The bridge knows one adapter for each type of the app, so two external types never share the C++ type.
    @staticmethod
    def check_host_types(analysis: SourceAnalysis, reachable: Container[tuple[str, ...]]) -> None:
        owners: dict[str | None, tuple[str, ...]] = {}

        for identity, external in sorted(analysis.external_types.items()):
            mapping = external.targets.get("cpp")

            if identity[:-1] not in reachable or mapping is None or mapping.adapter is None:
                continue

            first = owners.setdefault(mapping.type, identity)

            if first != identity:
                raise external.document.error("NATIVE_NAME_COLLISION", f"External types {'.'.join(first)} and {'.'.join(identity)} are the same C++ type {mapping.type}. Give each one a C++ type of its own", "targets.cpp.type")

    # Two instances of a generic record that differ only in an external type are one C++ type where C++ uses the representation, and the C API cannot convert it to two structs.
    @staticmethod
    def check_cpp_instances(analysis: SourceAnalysis, reachable: Container[tuple[str, ...]]) -> None:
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

    def prepare(self, target: str, module: tuple[str, ...] | None, output: Path | None = None) -> PreparedBundle:
        span = self.config_span()

        if target not in {"c", "cpp", "dart", "swift", "java", "kotlin", "objc", "wasm", "python", "csharp"}:
            raise SemanticError("TARGET_UNSUPPORTED", f"Generation is not implemented for target: {target}", span)

        analysis, manifests, selected = self.project
        manifest = manifests[self.select(selected, module)]
        # The YAML is checked for its declared targets, and --target can choose another one.
        check_formatting(manifest.document, target, manifest.formatting[target])
        unmapped = [external for external in manifest.external_types if target not in external.targets]

        if unmapped:
            raise unmapped[0].document.error("EXTERNAL_TYPE_TARGET", f"External type {unmapped[0].name} has no mapping for the target {target}. Add targets.{target} to {unmapped[0].descriptor}.", "targets")

        self.check_external_uses(analysis, manifest, target)

        plan = self.lowered(target, manifest.name)

        check_default_name(manifest, plan, target, span)

        # The headers of a module are in a folder named after it, which would mix with the headers of the support library or the system, or with the internal code.
        if manifest.name[0].casefold() in {"internal", "polyglue", "sys"}:
            raise SemanticError("NATIVE_NAME", f"Module {'.'.join(manifest.name)} writes its headers to the folder {manifest.name[0]}, which holds other code. Rename the module.", span)

        self.check_adapted_types(analysis, plan, target)

        # The plans of the modules this one reaches, each after the modules it imports.
        plans: dict[tuple[str, ...], NativePlan] = {}

        def reach(name: tuple[str, ...]) -> None:
            if name in plans:
                return

            reached = self.lowered(target, name)

            for item in reached.imports:
                reach(item.module)

            plans[name] = reached

        for item in plan.imports:
            reach(item.module)

        profile = None

        if target == "swift":
            swift_modules: dict[tuple[str, ...], SwiftModule] = {}

            for name, reached in plans.items():
                swift_modules[name] = SwiftModule(swift_module_name(manifests[name]), InstanceNaming.plan(reached), {used.module: swift_modules[used.module] for used in reached.imports})

            profile = SwiftProfile(SwiftModule(swift_module_name(manifest), InstanceNaming.plan(plan), {used.module: swift_modules[used.module] for used in plan.imports}), span)

        if target == "dart":
            packages: dict[tuple[str, ...], DartProfile] = {}
            folders = {name: manifests[name].folder(target) for name in plans}

            for name, reached in plans.items():
                packages[name] = DartProfile(reached, span, package=manifests[name].dart_package, imports=dict(packages), integer_profile=manifests[name].dart_integer_profile)

            folder = real_path(output if output is not None else manifest.folder(target))
            located = {packages[item.module].package: Path(relpath(folders[item.module] / "dart", folder / "dart")).as_posix() for item in plan.imports}

            support = Path(relpath(self.support_folder() / "dart", folder / "dart")).as_posix()
            Compiler.check_implementations(plan, span, "dart", manifest.dart_implementations)
            Compiler.check_dart_adapters(plan, span, manifest.dart_implementations)
            profile = DartProfile(
                plan,
                span,
                package=manifest.dart_package,
                imports=packages,
                dependencies=located,
                support=support,
                version=manifest.version,
                integer_profile=manifest.dart_integer_profile,
                implementations=manifest.dart_implementations,
                implementations_path=Path(relpath(manifest.dart_implementations.root, folder / "dart")).as_posix() if manifest.dart_implementations is not None else "",
            )

        if target in ("java", "kotlin"):
            check_jvm_packages(manifest, plan, span)
            profile = self.jvm_profiles(target, plan, tuple(plans), manifests, manifest, span)

        if target == "objc":
            objc_imports: dict[tuple[str, ...], ObjcProfile] = {}

            # Every dependency is generated on its own, so its profile names the same Objective-C types and module its bundle declares.
            for name, reached in plans.items():
                objc_imports[name] = ObjcProfile(reached, span, module=manifests[name].objc_module, prefix=manifests[name].objc_prefix, imports=dict(objc_imports), swift_names=manifests[name].objc_swift_names, cancellable=manifests[name].objc_cancellable, naming=manifests[name].naming["objc"])

            profile = ObjcProfile(plan, span, module=manifest.objc_module, prefix=manifest.objc_prefix, imports=objc_imports, swift_names=manifest.objc_swift_names, cancellable=manifest.objc_cancellable, naming=manifest.naming["objc"])

        if target == "csharp":
            namespaces: dict[tuple[str, ...], CsharpProfile] = {}

            # The module that describes an external type converts it, and a module can import nothing else of it.
            for identity in plan.adapters:
                if identity[:-1] != plan.module:
                    reach(identity[:-1])

            # A dependency keeps its own namespace, where the importing module finds its declarations and the code that reads them.
            for name, reached in plans.items():
                namespaces[name] = CsharpProfile(reached, span, namespace=manifests[name].csharp_namespace, imports=dict(namespaces))

            profile = CsharpProfile(plan, span, namespace=manifest.csharp_namespace, imports=namespaces)

        if target == "wasm":
            Compiler.check_implementations(plan, span, "wasm", manifest.wasm_implementations)
            folder = real_path(output if output is not None else manifest.folder(target))
            support = Path(relpath(self.support_folder() / "wasm", folder / "js")).as_posix()
            # The scripts of a module import those of another one by their relative path, unless its YAML gives it another place.
            specifiers = {item.module: manifests[item.module].wasm_module or self.script_path(manifests[item.module], folder / "js") for item in plan.imports}
            folders = {identity[:-1]: Path(relpath(manifests[identity[:-1]].folder("wasm") / "js", folder / "js")).as_posix() for identity in plan.adapters if identity[:-1] != plan.module}
            profile = WasmProfile(plan, span, specifiers=specifiers, folders=folders, implementations=manifest.wasm_implementations, support=support)

        if target == "python":
            packages: dict[tuple[str, ...], PythonProfile] = {}

            # A dependency keeps its own Python package, so the importing package refers to its declarations there.
            for name, reached in plans.items():
                packages[name] = PythonProfile(reached, span, package=manifests[name].python_package, imports=dict(packages))

            profile = PythonProfile(plan, span, package=manifest.python_package, imports=packages)

        return plan, span, profile, manifest, analysis

    # The generated JavaScript of a module as another script imports it, whose path starts with a dot.
    @staticmethod
    def script_path(manifest: SourceManifest, folder: Path) -> str:
        script = Path(relpath(manifest.folder("wasm") / "js" / f"{manifest.naming['wasm'].files.stem(module_file_stem(manifest.name))}.mjs", folder)).as_posix()
        return script if script.startswith("../") else f"./{script}"

    # The folder of the manifest of a run: the folder of the YAML, or the one the command line chooses, which then holds the code of one module.
    def output_root(self, output: Path | None) -> Path:
        if output is None:
            return self.invocation().root.absolute()

        folder = output.absolute()

        if not folder.name or "\x00" in str(folder) or not folder.parent.is_dir():
            raise output_error("OUTPUT_PATH", folder, "Choose a named output folder under an existing parent")

        # The generated code names the support by a relative path, which Windows has only on one drive.
        if real_path(folder) != folder or (folder.exists() and not folder.is_dir()) or folder.anchor.casefold() != self.config.absolute().anchor.casefold():
            raise output_error("OUTPUT_PATH", folder, "Use an output folder on the drive of the project, without symlink or traversal components")

        return folder

    # The configured folder as the YAML names it, so publication finds a symlink on the way instead of following it.
    def output_folder(self, target: str, module: tuple[str, ...]) -> Path:
        _, manifests, _ = self.project
        return manifests[module].output_root(target).absolute().joinpath(*manifests[module].output(target).split("/"))

    # The folders of the modules the configuration loads. A project can list a module that is outside its own folder.
    def module_folders(self) -> tuple[Path, ...]:
        _, manifests, _ = self.project
        return tuple({manifest.output_root(target).absolute(): None for manifest in manifests.values() for target in manifest.targets})

    # Writes the code of one module for one target to a folder of its own, with its manifest.
    def generate(self, target: str, output: Path, *, module: tuple[str, ...] | None = None, overwrite_owned: bool = False) -> tuple[str, ...]:
        folder = self.output_root(output)
        manifest = ProjectManifest(folder)
        bundle = self.generated_bundle(target, module, folder, manifest)
        Publication.publish(folder, (bundle,), overwrite_owned=overwrite_owned)
        return Compiler.bundle_files(bundle, manifest)

    @staticmethod
    def bundle_files(bundle: GeneratedBundle, manifest: ProjectManifest) -> tuple[str, ...]:
        return tuple(bundle.files if bundle.files is not None else manifest.bundles[".".join(bundle.module), bundle.target]["files"])

    # Renders one bundle, or reuses it when the manifest records the same input fingerprint and its files are intact. Template lookup is resolved again, so a changed or newly added override invalidates it. A formatter reads configuration files of its own, so its output is always made again, and publication leaves identical files alone.
    def generated_bundle(self, target: str, module: tuple[str, ...] | None, folder: Path, manifest: ProjectManifest) -> GeneratedBundle:
        prepared = self.prepare(target, module, folder)
        plan, span, _, source, analysis = prepared
        formatters = {language: formatter.identity(span) for language in Compiler.template_languages(target) if (formatter := source.formatters.get(language)) is not None}
        support = Path(relpath(self.support_folder(), real_path(folder))).as_posix()
        inputs = GenerationInputs.collect(source, analysis, target, version("polyglue"), support, formatters)
        record = manifest.intact(plan.module, target, folder) if not formatters else None

        if record is not None and self.reusable(target, source, span, inputs, record):
            return GeneratedBundle(plan.module, target, folder)

        files, metadata = self.bundle(target, prepared, inputs)
        return GeneratedBundle(plan.module, target, folder, files, metadata)

    # The rendered files of one bundle and what its manifest records.
    def bundle(self, target: str, prepared: PreparedBundle, inputs: GenerationInputs) -> tuple[dict[str, bytes], dict[str, object]]:
        plan, span, profile, manifest, analysis = prepared
        loaders = {language: TemplateLoader(manifest.templates.get(language), span) for language in Compiler.template_languages(target)}
        environments = {language: self.environment(loader) for language, loader in loaders.items()}

        try:
            files = self.render(target, plan, profile, manifest, environments)
        except TemplateNotFound as error:
            places = " or ".join(f"targets.{language}.templates" for language in loaders)
            raise SemanticError("TEMPLATE_MISSING", f"Template {error.name} was not found in {places} or, when inherited, in the built-in catalog", span) from error
        except TemplateSyntaxError as error:
            raise SemanticError("TEMPLATE_SYNTAX", f"Template {error.name} line {error.lineno}: {error.message}", span) from error
        except TemplateError as error:
            raise SemanticError("TEMPLATE_RENDER", f"Template rendering failed: {error.message}", span) from error
        except SemanticError:
            raise
        except TEMPLATE_EXPRESSION_ERRORS as error:
            # An expression of a custom template fails with the error of its operation. Without a custom template the generator itself is wrong, and its error stays as it is.
            custom = sorted(template["source"] for loader in loaders.values() for template in loader.selected.values() if not template["source"].startswith(BUILTIN_NAMESPACE))

            if not custom:
                raise

            raise SemanticError("TEMPLATE_RENDER", f"Template rendering failed with the custom templates {', '.join(custom)}: {type(error).__name__}: {error}", span) from error

        styled: dict[str, bytes] = {}

        for language in loaders:
            header = manifest.file_headers.get(language, FileHeader())
            lines = header.lines(".".join(plan.module), inputs.generator_version, manifest.sources)
            formatting = manifest.formatting.get(language, Formatting())
            formatter = manifest.formatters.get(language)
            own = {name: contents for name, contents in files.items() if Compiler.file_language(name, target) == language}
            own = {name: formatting.apply(name, header.apply(name, contents, lines), span) for name, contents in own.items()}
            # An explicitly configured formatter runs before publication, so its failure leaves the published output unchanged.
            styled |= formatter.format(language, own, span) if formatter is not None and own else own

        files = styled
        templates = Compiler.selected_templates(loaders)
        # The manifest records each instance the module owns with its arguments, its C name and every specialize name with its visibility.
        c_names = {record.type.instance: record.type.c_name for record in plan.records if record.type.instance}
        specializations = {name: {alias: "public" if public else "private" for alias, instance, public in plan.specializations if instance == name} for name in c_names}
        owners = {name: {"definition": ".".join(instance.definition), "owner": ".".join(instance.owner), "arguments": list(instance.argument_names), "c_name": c_names[name], "specializations": specializations[name]} for name, instance in sorted(analysis.instances.items()) if instance.owner == plan.module}
        metadata = {
            "generator_version": inputs.generator_version,
            "declared_targets": list(manifest.targets),
            "input_fingerprint": inputs.fingerprint(templates),
            "templates": templates,
            "public_api": PublicApi.digest(plan, target, public_package(target, plan, profile, manifest), manifest.naming[target].labels if target in NAMED_ARGUMENTS else ""),
            "abi": module_abi(plan).hex(),
            "generic_owners": owners,
            "capabilities": PublicApi.capabilities(plan),
            "external_types": {external.name: external.manifest_entry() for external in manifest.external_types},
        }
        return files, metadata

    # The languages whose settings a bundle follows. Every target of a module writes the same C++ and C files, so those follow the settings of C++ and C.
    @staticmethod
    def template_languages(target: str) -> tuple[str, ...]:
        return tuple(dict.fromkeys(("c", "cpp", target)))

    # The C++ code behind Python follows C++, and the C file that Swift needs for its implementations follows C.
    @staticmethod
    def file_language(name: str, target: str) -> str:
        path = PurePosixPath(name)

        if path.suffix == ".c":
            return "c"

        return "cpp" if path.parts[:2] == ("python", "internal") else {"c": "c", "cpp": "cpp", "bridge": "cpp"}.get(path.parts[0], target)

    @staticmethod
    def environment(loader: TemplateLoader) -> Environment:
        environment = Environment(loader=loader, undefined=StrictUndefined, keep_trailing_newline=True, trim_blocks=True, lstrip_blocks=True)
        environment.filters["camel"] = camel_from_snake
        return environment

    # The templates a bundle used, by the language whose settings choose them.
    @staticmethod
    def selected_templates(loaders: dict[str, TemplateLoader]) -> dict[str, dict[str, dict[str, str]]]:
        return {language: dict(sorted(loader.selected.items())) for language, loader in loaders.items()}

    def reusable(self, target: str, manifest: SourceManifest, span: SourceSpan, inputs: GenerationInputs, current: dict) -> bool:
        recorded = current.get("templates")

        if not isinstance(recorded, dict) or current.get("input_fingerprint") is None:
            return False

        loaders = {language: TemplateLoader(manifest.templates.get(language), span) for language in Compiler.template_languages(target)}

        try:
            for language, loader in loaders.items():
                environment = Environment(loader=loader)

                for template in recorded.get(language, {}):
                    loader.get_source(environment, template)
        except (TemplateNotFound, TemplateSyntaxError):
            return False

        return inputs.fingerprint(Compiler.selected_templates(loaders)) == current["input_fingerprint"]

    # Java and Kotlin share one set of model classes when Java owns them, so both profiles of a module are built and validated together, each from the plan of its own target. Generating either target then checks the same names and erasures, and Kotlin names the classes the Java bundle declares, also for a dependency whose models Java owns.
    def jvm_profiles(self, target: str, plan: NativePlan, names: tuple[tuple[str, ...], ...], manifests: dict[tuple[str, ...], SourceManifest], manifest: SourceManifest, span: SourceSpan) -> JvmProfile:
        # Every dependency is generated on its own, so its profile allocates the same names its bundle declares. The names come in dependency order, before the modules that import them.
        uses_java = target == "java" or "java" in manifest.targets
        uses_kotlin = target == "kotlin" or "kotlin" in manifest.targets
        java_profiles: dict[tuple[str, ...], JavaProfile] = {}

        for name in names:
            if target == "java" or "java" in manifests[name].targets:
                java_profiles[name] = JavaProfile(self.lowered("java", name), span, package=manifests[name].java_package, imports=dict(java_profiles))

        java = JavaProfile(self.lowered("java", manifest.name), span, package=manifest.java_package, imports=java_profiles, parcelable="java" in manifest.parcelable) if uses_java else None
        kotlin = None

        if uses_kotlin:
            kotlin_imports: dict[tuple[str, ...], KotlinProfile] = {}

            for name in names:
                dependency_plan = self.lowered("kotlin", name)
                models = java_profiles.get(name) if shares_models(manifests[name]) else None
                kotlin_imports[name] = KotlinProfile(dependency_plan, span, package=kotlin_package(manifests[name], dependency_plan), imports=dict(kotlin_imports), models=models)

            kotlin = KotlinProfile(self.lowered("kotlin", manifest.name), span, package=kotlin_package(manifest, plan), imports=kotlin_imports, models=java if shares_models(manifest) else None, parcelable="kotlin" in manifest.parcelable)

        profile = java if target == "java" else kotlin
        assert profile is not None
        return profile

    # The modules of a build as their C++ API, their bridge and their C API see them. Every language reaches a module through its C++ types, so their names never depend on the target.
    def native_modules(self, name: tuple[str, ...]) -> NativeModules:
        _, manifests, _ = self.project
        modules: dict[tuple[str, ...], NativeModule] = {}
        pending = [name]

        while pending:
            module = pending.pop()

            if module in modules:
                continue

            manifest = manifests[module]
            plan = self.lowered("cpp", module)
            modules[module] = NativeModule(plan, manifest.cpp_namespace or plan.namespace, module_folder(module), manifest.naming["c"].files, manifest.naming["cpp"].files)
            pending.extend(item.module for item in plan.imports)

        return NativeModules(modules)

    # The C++ API and the bridge of the module, and its C API for the languages that use it or when the app implements an interface in C.
    def render_native(self, target: str, manifest: SourceManifest, environments: dict[str, Environment]) -> dict[str, bytes]:
        modules = self.native_modules(manifest.name)
        module = modules.owner(manifest.name)

        if not valid_cpp_namespace(module.namespace):
            raise SemanticError("NATIVE_NAME", f"Invalid derived C++ namespace: {module.namespace}. Set targets.cpp.namespace to choose a public namespace.", self.config_span())

        module.check_files(self.config_span())
        analysis, _, _ = self.project
        languages = ("c",) if target in {"c", "swift"} or any("c" in interface.implementations for interface in module.plan.interfaces) else ()
        shared = ("wire",) if target in {"dart", "csharp", "wasm"} else ()
        Compiler.check_host_types(analysis, modules.modules)

        if languages:
            Compiler.check_cpp_instances(analysis, modules.modules)

        return NativeBundle(module, modules, environments).render((*languages, *shared))

    def render(self, target: str, plan: NativePlan, profile: CsharpProfile | DartProfile | JvmProfile | ObjcProfile | PythonProfile | SwiftProfile | WasmProfile | None, manifest: SourceManifest, environments: dict[str, Environment]) -> dict[str, bytes]:
        files = self.render_native(target, manifest, environments)

        if target in {"c", "cpp"}:
            return files

        environment = environments[target]
        environment.globals.update(notes=NoteRenderer(plan.notes, {"wasm": "typescript"}.get(target, target), plan.availability))

        assert profile is not None
        files.update(profile.render(environment))

        if isinstance(profile, JvmProfile):
            files.update(JniBundle(environment.globals["bundle"], profile).render(environment))

        return files


# Java owns the records, enums, flags and variants of a module that declares both JVM targets, unless its YAML gives them to Kotlin.
def shares_models(manifest: SourceManifest) -> bool:
    return "kotlin" in manifest.targets and manifest.kotlin_model_source == "java"


# The effective names a consumer imports a module with. The C names already carry their prefix, and the WebAssembly bundle is imported by its file.
def public_package(target: str, plan: NativePlan, profile: CsharpProfile | DartProfile | JvmProfile | ObjcProfile | PythonProfile | SwiftProfile | WasmProfile | None, manifest: SourceManifest) -> tuple[str, ...]:
    if isinstance(profile, CsharpProfile):
        return (profile.namespace,)

    if isinstance(profile, ObjcProfile):
        return (profile.module, profile.prefix)

    if isinstance(profile, DartProfile | JvmProfile | PythonProfile):
        return (profile.package,)

    return {"cpp": (plan.namespace,), "swift": (swift_module_name(manifest),)}.get(target, ())


# A module name can be a word the target language refuses as the name of a package or a module, which only a setting of that target can replace.
def check_default_name(manifest: SourceManifest, plan: NativePlan, target: str, span: SourceSpan) -> None:
    names = {
        "java": ("package", valid_java_package, manifest.java_package or plan.namespace.replace("::", ".")),
        "kotlin": ("package", valid_kotlin_package, kotlin_package(manifest, plan) or plan.namespace.replace("::", ".")),
        "dart": ("package", valid_dart_package, manifest.dart_package or plan.namespace.replace("::", "_")),
        "python": ("package", valid_python_package, manifest.python_package or plan.namespace.replace("::", "_")),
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


def swift_module_name(manifest: SourceManifest) -> str:
    return manifest.swift_module or "".join(manifest.naming["swift"].words.resolve(part, "PascalCase") for part in manifest.name)
