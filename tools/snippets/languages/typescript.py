from typing import ClassVar

from snippets.languages.ecmascript import Ecmascript


class TypeScript(Ecmascript):
    name = "ts"
    suffix = ".mts"
    options: ClassVar[dict[str, bool]] = {}

    def variable(self, name: str, kind: str) -> str:
        return f"declare const {name}: {kind};\n"
