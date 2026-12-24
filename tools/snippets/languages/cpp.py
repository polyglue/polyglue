import re
from pathlib import Path

from snippets.generated_module import GeneratedModule
from snippets.languages.c_family import DECLARED, FUNCTION, TYPED, CFamily
from snippets.languages.language import hyphenated, indented, interface
from snippets.syntax import Syntax
from snippets.unit import Unit

HEADERS = ["atomic", "chrono", "condition_variable", "cstdint", "functional", "iostream", "map", "memory", "mutex", "optional", "set", "span", "string", "string_view", "thread", "utility", "variant", "vector"]


class Cpp(CFamily):
    name = "cpp"
    target = "cpp"
    suffix = ".cpp"
    extension = ".hpp"
    flags = ("-std=c++20", "-Wall", "-Wextra", "-Werror", "-Wno-unused", "-Wno-unused-parameter")
    includes = "".join(f"#include <{header}>\n" for header in HEADERS)
    syntax = Syntax(
        imports=re.compile("#include"),
        declarations=re.compile(rf"#|extern\b|template\b|using\b|(?:{DECLARED})|(?:{FUNCTION})"),
        bindings=(re.compile(r"namespace\b()"), re.compile(FUNCTION), re.compile(DECLARED), re.compile(r"using\s+(?:[\w:]+::)?(\w+)\s*[=;]"), TYPED),
        prefix=re.compile(r"//|template\b.*>$"),
        continuation=re.compile(r"[})]|else\b|(?:public|private|protected):"),
        methods=re.compile(r"\s*(?://.*\n)*(?![ \t]*(?:class|struct)\b)[^\n;]*\)[^\n;{=]*\boverride\b"),
        imported=lambda code: [],
    )

    def __init__(self, compiler: str, root: Path) -> None:
        super().__init__(compiler)
        # Native code that starts Dart calls includes the headers of the Dart support.
        self.hosted = root / "support/dart/include"

    def folders(self, module: GeneratedModule) -> list[Path]:
        return [*super().folders(module), self.hosted]

    def wrapped(self, unit: Unit, modules: list[GeneratedModule]) -> str:
        text = ""

        for number, chunk in enumerate(unit.methods()):
            module, name = interface(unit, modules, next(iter(chunk.names)))
            # An interface with async operations is implemented through its nested provider class.
            header = (module.output / module.name.replace(".", "-") / f"{hyphenated(name)}.hpp").read_text(encoding="utf-8")
            base = f"{name}{'::Provider' if 'class Provider' in header else ''}"
            # The implementation lives in the namespace of its module, as the examples of the guides do.
            namespace = module.settings.get("namespace", module.name.replace(".", "::"))
            text += f"namespace {namespace} {{\nclass Methods{number} : public {base} {{\n   public:\n{indented(chunk.text)}}};\n}}\n"

        return text

    def header(self, module: GeneratedModule) -> str:
        return super().header(module) + "#include <polyglue/service-registry.hpp>\n"
