from typing import ClassVar

from snippets.languages.ecmascript import Ecmascript


class JavaScript(Ecmascript):
    name = "js"
    suffix = ".mjs"
    # A JavaScript snippet has no type annotations, so its own parameters may stay untyped while every generated call is checked.
    options: ClassVar[dict[str, bool]] = {"allowJs": True, "checkJs": True, "noImplicitAny": False, "strictNullChecks": True}

    def variable(self, name: str, kind: str) -> str:
        return f"const {name} = /** @type {{{kind}}} */ (/** @type {{unknown}} */ (null));\n"
