from importlib.metadata import version
from pathlib import Path

from jinja2 import Environment, PackageLoader, StrictUndefined

from polyglue.generated_output import publish_native
from polyglue.native_lowering import lower_native
from polyglue.native_plan import NativePlan
from polyglue.semantic_error import SemanticError
from polyglue.source_config import analyze_source_config
from polyglue.source_span import SourceSpan
from polyglue.support_resources import load_native_support


class Compiler:
    def __init__(self, config: Path) -> None:
        self.config = config

    @classmethod
    def from_file(cls, config: str | Path) -> Compiler:
        return cls(Path(config))

    def validate(self, target: str) -> NativePlan:
        span = SourceSpan(self.config.as_posix(), 1, 1, 1, 1, 0, 0)

        if target not in {"c", "cpp"}:
            raise SemanticError("TARGET_UNSUPPORTED", f"Generation is not implemented for target: {target}", span)

        return lower_native(analyze_source_config(self.config), span)

    def generate(self, target: str, output: Path, *, overwrite_owned: bool = False) -> tuple[str, ...]:
        plan = self.validate(target)
        environment = Environment(loader=PackageLoader("polyglue", "templates/native"), undefined=StrictUndefined, keep_trailing_newline=True, trim_blocks=True, lstrip_blocks=True)
        files = {"polyglue-native.h": environment.get_template("bindings.h.jinja").render(plan=plan).encode("utf-8")}

        if target == "cpp":
            files["polyglue-native.hpp"] = environment.get_template("bindings.hpp.jinja").render(plan=plan).encode("utf-8")

        span = SourceSpan(self.config.as_posix(), 1, 1, 1, 1, 0, 0)
        bundle = files | load_native_support(span)
        publish_native(output, plan.module, target, version("polyglue"), bundle, overwrite_owned=overwrite_owned)
        return tuple(files)
