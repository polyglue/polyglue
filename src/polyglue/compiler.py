from dataclasses import replace
from importlib.metadata import version
from pathlib import Path

from jinja2 import Environment, StrictUndefined, TemplateError, TemplateNotFound, TemplateSyntaxError

from polyglue.abi_inventory import AbiInventory
from polyglue.dart_profile import DartProfile
from polyglue.generated_output import publish_native
from polyglue.kotlin_profile import KotlinProfile
from polyglue.native_constants import c_scalar, c_string, cpp_scalar
from polyglue.native_defaults import cpp_default, swift_default
from polyglue.native_dependency import NativeDependency
from polyglue.native_lowering import lower_native
from polyglue.native_names import camel_from_snake, valid_cpp_namespace
from polyglue.native_plan import NativePlan
from polyglue.objc_profile import ObjcProfile
from polyglue.semantic_error import SemanticError
from polyglue.source_config import load_source_config
from polyglue.source_manifest import SourceManifest
from polyglue.source_span import SourceSpan
from polyglue.support_resources import load_native_support
from polyglue.swift_profile import swift_identifier, swift_throwing_types, swift_type, validate_swift, validate_swift_interfaces
from polyglue.template_loader import TemplateLoader
from polyglue.wasm_profile import WasmProfile


class Compiler:
    def __init__(self, config: Path) -> None:
        self.config = config

    @classmethod
    def from_file(cls, config: str | Path) -> Compiler:
        return cls(Path(config))

    def modules(self) -> tuple[tuple[str, ...], ...]:
        _, _, selected = load_source_config(self.config)
        return selected

    def validate(self, target: str, module: tuple[str, ...] | None = None) -> NativePlan:
        plan, _, _, _, _ = self.prepare(target, module)
        return plan

    def declared_targets(self, module: tuple[str, ...] | None = None) -> tuple[str, ...]:
        _, manifests, selected = load_source_config(self.config)
        return manifests[self.select(selected, module)].targets

    def prepare_output(self, target: str, module: tuple[str, ...] | None = None) -> Path:
        _, manifests, selected = load_source_config(self.config)
        manifest = manifests[self.select(selected, module)]
        root = manifest.path.parent
        output = root.joinpath(*manifest.output(target).split("/"))
        current = root

        for part in output.relative_to(root).parts[:-1]:
            current = current / part

            if current.is_symlink() or (current.exists() and not current.is_dir()):
                raise SemanticError("OUTPUT_PATH", f"Configured output path component is not a plain directory: {current}", self.config_span())

            current.mkdir(exist_ok=True)

        return output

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

    def prepare(self, target: str, module: tuple[str, ...] | None) -> tuple[NativePlan, SourceSpan, DartProfile | KotlinProfile | ObjcProfile | WasmProfile | None, SourceManifest, tuple[NativeDependency, ...]]:
        span = self.config_span()

        if target not in {"c", "cpp", "dart", "swift", "kotlin", "objc", "wasm"}:
            raise SemanticError("TARGET_UNSUPPORTED", f"Generation is not implemented for target: {target}", span)

        analysis, manifests, selected = load_source_config(self.config)
        manifest = manifests[self.select(selected, module)]
        c_prefixes = {name: dependency.c_prefix for name, dependency in manifests.items()}
        naming = {name: dependency.cpp_naming for name, dependency in manifests.items()} if target == "cpp" else None
        plan = lower_native(analysis, span, target, manifest.name, c_prefixes, naming)

        if plan.imports and target not in {"c", "cpp"}:
            imported = ", ".join(".".join(item.module) for item in plan.imports)
            raise SemanticError("NATIVE_UNSUPPORTED", f"Generated {target} references to declarations of another module are not implemented. The module refers to: {imported}", span)

        cache: dict[tuple[str, ...], NativeDependency] = {}

        # A dependency is generated separately, so an importing module includes its header through the dependency's own include prefix.
        def dependency(name: tuple[str, ...]) -> NativeDependency:
            if name in cache:
                return cache[name]

            prefix = manifests[name].include_prefixes.get(target)

            if prefix is None:
                raise SemanticError("NATIVE_IMPORT", f"Set targets.{target}.include_prefix in module {'.'.join(name)} so importing modules can include its {target} header", span)

            dependency_plan = lower_native(analysis, span, target, name, c_prefixes, naming)
            nested = tuple(dependency(item.module) for item in dependency_plan.imports)
            inventory = AbiInventory(dependency_plan, (item.inventory for item in nested))
            checked = dependency_plan.checked_types(frozenset().union(*(item.checked_types for item in nested)))
            cache[name] = NativeDependency(dependency_plan, f"{prefix}/{name[-1].replace('_', '-')}", manifests[name].cpp_namespace or dependency_plan.namespace, inventory, checked)
            return cache[name]

        dependencies = tuple(dependency(item.module) for item in plan.imports)

        if target == "cpp":
            namespace = manifest.cpp_namespace or plan.namespace

            if not valid_cpp_namespace(namespace):
                raise SemanticError("NATIVE_NAME", f"Invalid derived C++ namespace: {namespace}. Set targets.cpp.namespace to choose a public namespace.", span)

            plan = replace(plan, namespace=namespace)

        if target == "swift":
            validate_swift(plan, span)
            validate_swift_interfaces(plan, span)

        profile = None

        if target == "dart":
            profile = DartProfile(plan, span, package=manifest.dart_package)

        if target == "kotlin":
            profile = KotlinProfile(plan, span, package=manifest.kotlin_package)

        if target == "objc":
            profile = ObjcProfile(plan, span, module=manifest.objc_module, prefix=manifest.objc_prefix)

        if target == "wasm":
            profile = WasmProfile(plan, span)

        return plan, span, profile, manifest, dependencies

    def generate(self, target: str, output: Path, *, module: tuple[str, ...] | None = None, overwrite_owned: bool = False) -> tuple[str, ...]:
        plan, span, profile, manifest, dependencies = self.prepare(target, module)
        loader = TemplateLoader(manifest.templates.get(target), span)
        environment = Environment(loader=loader, undefined=StrictUndefined, keep_trailing_newline=True, trim_blocks=True, lstrip_blocks=True)
        environment.filters["camel"] = camel_from_snake

        try:
            files = self.render(target, plan, profile, manifest, dependencies, environment)
        except TemplateNotFound as error:
            raise SemanticError("TEMPLATE_MISSING", f"Template {error.name} was not found in targets.{target}.templates or, when inherited, in the built-in catalog", span) from error
        except TemplateSyntaxError as error:
            raise SemanticError("TEMPLATE_SYNTAX", f"Template {error.name} line {error.lineno}: {error.message}", span) from error
        except TemplateError as error:
            raise SemanticError("TEMPLATE_RENDER", f"Template rendering failed: {error.message}", span) from error
        except RecursionError as error:
            raise SemanticError("TEMPLATE_RECURSION", "Template inclusion is recursive", span) from error

        bundle = files | load_native_support(span, target=target)
        publish_native(output, plan.module, target, version("polyglue"), bundle, overwrite_owned=overwrite_owned, templates=loader.selected)
        return tuple(files)

    def render(self, target: str, plan: NativePlan, profile: DartProfile | KotlinProfile | ObjcProfile | WasmProfile | None, manifest: SourceManifest, dependencies: tuple[NativeDependency, ...], environment: Environment) -> dict[str, bytes]:
        abi = AbiInventory(plan, (dependency.inventory for dependency in dependencies))
        checked_types = plan.checked_types(frozenset().union(*(dependency.checked_types for dependency in dependencies)))
        external = {native_type.identity: dependency.namespace for dependency in dependencies for item in plan.imports if item.module == dependency.plan.module for native_type in item.types}
        include_prefix = manifest.include_prefixes.get(target)
        header = "polyglue-native"
        c_header = '"polyglue-native.h"'

        # An include prefix publishes the module's umbrella headers under include/<prefix>.
        if include_prefix is not None:
            stem = manifest.name[-1].replace("_", "-")
            header = f"include/{include_prefix}/{stem}"
            c_header = f"<{include_prefix}/{stem}.h>"

        context = {"plan": plan, "abi": abi, "checked_types": checked_types, "dependencies": dependencies, "external": external}
        environment.globals.update(c_scalar=c_scalar, cpp_scalar=cpp_scalar, c_string=c_string, members={(definition.type.c_name, member.value): member.c_name for definition in plan.enums for member in definition.members})
        files = {f"{header}.h": environment.get_template("native/bindings.h.jinja").render(context).encode("utf-8"), "polyglue-abi.json": abi.document()}

        # The hidden statics contracts exist only in the C header and the C++ statics bridge. Every other template sees the public interfaces.
        statics = tuple(interface for interface in plan.interfaces if interface.statics_of)
        plan = replace(plan, interfaces=tuple(interface for interface in plan.interfaces if not interface.statics_of))
        context["plan"] = plan

        if target == "cpp":
            environment.filters["cpp_default"] = cpp_default
            files[f"{header}.hpp"] = environment.get_template("native/bindings.hpp.jinja").render(context, c_header=c_header, statics=statics).encode("utf-8")

            # The C functions that reach the C++ static operations need one definition, so they live in a source file the application compiles.
            if statics:
                files[f"{header}.cpp"] = environment.get_template("native/statics.cpp.jinja").render(context, statics=statics, c_header=c_header, cpp_header=c_header.replace('.h"', '.hpp"').replace(".h>", ".hpp>")).encode("utf-8")

        if target == "swift":
            call_only = frozenset(interface.cpp_name for interface in plan.interfaces if not interface.implementable_in("swift"))
            environment.globals["call_only"] = call_only
            environment.filters.update(swift_default=swift_default, swift_id=swift_identifier, swift_type=lambda native_type: swift_type(native_type, call_only))
            throwing_types = swift_throwing_types(plan)
            error_enums = {result.result_arguments[1].c_name for result in plan.results}
            files["polyglue-native.swift"] = environment.get_template("swift/bindings.swift.jinja").render(plan=plan, throwing_types=throwing_types, error_enums=error_enums, members=plan.enum_member_names).encode("utf-8")
            files["native-abi/module.modulemap"] = environment.get_template("swift/module.modulemap.jinja").render().encode("utf-8")

        if profile is not None:
            files.update(profile.render(environment, plan))

        return files
