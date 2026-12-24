from dataclasses import dataclass

from jinja2 import Environment

from polyglue.native_names import module_file_stem
from polyglue.native_plan import NativePlan
from polyglue.wasm_profile import WasmProfile


# An npm package with the JavaScript of one module, the support modules it imports and, for TypeScript, its declarations. The WebAssembly bundle of the module then holds only native sources.
@dataclass(frozen=True, slots=True)
class EsmPackage:
    name: str
    version: str | None
    wasm: WasmProfile
    declarations: bool
    # The packages of the modules this one imports, with the versions it was generated from. The app installs one copy of each, so every package uses the same classes.
    peers: dict[str, str]

    def render(self, environment: Environment, plan: NativePlan) -> dict[str, bytes]:
        document = environment.get_template("javascript/package.json.jinja").render(profile=self, stem=plan.files.stem(module_file_stem(plan.module)))
        return {"package.json": document.encode("utf-8")} | self.wasm.render_scripts(environment, plan, declarations=self.declarations)

    # The part of an ESM specifier that names a package, or nothing for a relative path.
    @staticmethod
    def package_of(specifier: str) -> str | None:
        if specifier.startswith("."):
            return None

        segments = specifier.split("/")
        return "/".join(segments[: 2 if specifier.startswith("@") else 1])
