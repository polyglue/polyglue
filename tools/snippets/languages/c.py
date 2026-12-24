import re

from snippets.languages.c_family import DECLARED, FUNCTION, TYPED, CFamily
from snippets.languages.language import indented
from snippets.syntax import Syntax

RETURNED = re.compile(r"(?m)^(?:    )?return [^;]")


class C(CFamily):
    name = "c"
    target = "c"
    suffix = ".c"
    extension = ".h"
    flags = ("-std=c11", "-Wall", "-Werror", "-Wno-unused", "-Wno-unused-parameter")
    includes = "#include <inttypes.h>\n#include <stdbool.h>\n#include <stdio.h>\n#include <stdlib.h>\n#include <string.h>\n"
    syntax = Syntax(
        imports=re.compile("#include"),
        declarations=re.compile(rf"static\b|#|extern\b|typedef\b|(?:{DECLARED})|(?:{FUNCTION})"),
        bindings=(re.compile(FUNCTION), re.compile(r"(?:extern|static)\b[^(;=]*?(\w+)\s*\("), re.compile(r"typedef\b[^{]*(?:\{[\s\S]*\}\s*|\s)(\w+);"), re.compile(r"#define\s+(\w+)"), re.compile(rf"{DECLARED}\s*\{{"), TYPED),
        prefix=re.compile("//"),
        continuation=re.compile(r"[})]|else\b"),
        imported=lambda code: [],
    )

    # A snippet that returns a value stands for the body of a function with a result, such as main or a provider function.
    def function(self, statements: str) -> str:
        if not RETURNED.search(statements):
            return super().function(statements)

        return f"int polyglue_snippet(void);\n\nint polyglue_snippet(void) {{\n{indented(statements)}    return 0;\n}}\n"
