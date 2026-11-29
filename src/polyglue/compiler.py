from dataclasses import replace
from importlib.metadata import version
from pathlib import Path

from jinja2 import Environment, PackageLoader, StrictUndefined

from polyglue.dart_profile import DartProfile
from polyglue.generated_output import publish_native
from polyglue.kotlin_profile import KotlinProfile
from polyglue.native_defaults import cpp_default, swift_default
from polyglue.native_lowering import lower_native
from polyglue.native_names import valid_cpp_namespace
from polyglue.native_plan import NativePlan
from polyglue.objc_profile import ObjcProfile
from polyglue.semantic_error import SemanticError
from polyglue.source_config import load_source_config
from polyglue.source_span import SourceSpan
from polyglue.support_resources import load_native_support
from polyglue.swift_profile import swift_identifier, swift_throwing_types, swift_type, validate_swift
from polyglue.wasm_profile import WasmProfile


class Compiler:
    def __init__(self, config: Path) -> None:
        self.config = config

    @classmethod
    def from_file(cls, config: str | Path) -> Compiler:
        return cls(Path(config))

    def validate(self, target: str) -> NativePlan:
        plan, _, _ = self._prepare(target)
        return plan

    def _prepare(self, target: str) -> tuple[NativePlan, SourceSpan, DartProfile | KotlinProfile | ObjcProfile | WasmProfile | None]:
        span = SourceSpan(self.config.as_posix(), 1, 1, 1, 1, 0, 0)

        if target not in {"c", "cpp", "dart", "swift", "kotlin", "objc", "wasm"}:
            raise SemanticError("TARGET_UNSUPPORTED", f"Generation is not implemented for target: {target}", span)

        analysis, manifests = load_source_config(self.config)
        plan = lower_native(analysis, span, target)

        manifest = manifests[plan.module]

        if target == "cpp":
            namespace = manifest.cpp_namespace or plan.namespace

            if not valid_cpp_namespace(namespace):
                raise SemanticError("NATIVE_NAME", f"Invalid derived C++ namespace: {namespace}. Set targets.cpp.namespace to choose a public namespace.", span)

            plan = replace(plan, namespace=namespace)

        if target == "swift":
            validate_swift(plan, span)

        profile = None

        if target == "dart":
            profile = DartProfile(plan, span)

        if target == "kotlin":
            profile = KotlinProfile(plan, span, package=manifest.kotlin_package)

        if target == "objc":
            profile = ObjcProfile(plan, span, module=manifest.objc_module, prefix=manifest.objc_prefix)

        if target == "wasm":
            profile = WasmProfile(plan, span)

        return plan, span, profile

    def generate(self, target: str, output: Path, *, overwrite_owned: bool = False) -> tuple[str, ...]:
        plan, span, profile = self._prepare(target)
        environment = Environment(loader=PackageLoader("polyglue", "templates"), undefined=StrictUndefined, keep_trailing_newline=True, trim_blocks=True, lstrip_blocks=True)
        files = {"polyglue-native.h": environment.get_template("native/bindings.h.jinja").render(plan=plan).encode("utf-8")}

        if target == "cpp":
            environment.filters["cpp_default"] = cpp_default
            files["polyglue-native.hpp"] = environment.get_template("native/bindings.hpp.jinja").render(plan=plan).encode("utf-8")

        if target == "swift":
            environment.filters.update(swift_default=swift_default, swift_id=swift_identifier, swift_type=swift_type)
            throwing_types = swift_throwing_types(plan)
            error_enums = {result.result_arguments[1].c_name for result in plan.results}
            members = {(definition.type.c_name, member.value): member.cpp_name for definition in plan.enums for member in definition.members}
            files["polyglue-native.swift"] = environment.get_template("swift/bindings.swift.jinja").render(plan=plan, throwing_types=throwing_types, error_enums=error_enums, members=members).encode("utf-8")
            files["native-abi/module.modulemap"] = environment.get_template("swift/module.modulemap.jinja").render().encode("utf-8")

        if profile is not None:
            files.update(profile.render(environment, plan))

        bundle = files | load_native_support(span, target=target)
        publish_native(output, plan.module, target, version("polyglue"), bundle, overwrite_owned=overwrite_owned)
        return tuple(files)
