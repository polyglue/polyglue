import re
from pathlib import Path

from snippets.generated_module import GeneratedModule
from snippets.languages.c_family import DECLARED, FUNCTION, TYPED, CFamily
from snippets.languages.language import interface, pascal
from snippets.syntax import Syntax
from snippets.unit import Unit

PARAMETER = re.compile(r":\((?:[^()]|\((?:[^()]|\([^()]*\))*\))*\)\w+")


class Objc(CFamily):
    name = "objc"
    target = "objc"
    suffix = ".m"
    flags = ("-fobjc-arc", "-Wall", "-Wextra", "-Werror", "-Wno-unused", "-Wno-unused-parameter", "-Wno-protocol", "-Wundeclared-selector")
    includes = "#import <Foundation/Foundation.h>\n"
    syntax = Syntax(
        imports=re.compile("[#@]import"),
        declarations=re.compile(rf"@(?:interface|implementation|protocol|class)\b|static\b|typedef\b|#|(?:{DECLARED})|(?:{FUNCTION})"),
        bindings=(re.compile(r"[-+] \([^{:]*\)(\w+)"), re.compile(r"@(?:interface|protocol|class)\s+(\w+)"), re.compile(FUNCTION), TYPED),
        methods=re.compile(r"\s*(?://.*\n)*[-+] \("),
        prefix=re.compile("//"),
        continuation=re.compile(r"[})]|else\b|@end\b"),
        opening=re.compile(r"^@(?:interface|implementation|protocol)\b(?!.*;)"),
        closing=re.compile(r"^@end\b"),
        imported=lambda code: [],
    )

    def header(self, module: GeneratedModule) -> str:
        headers = "".join(f'#import "{path.name}"\n' for path in sorted((module.output / "objc").glob("*.h")))
        return f"{headers}#import <polyglue/objc/service-registry.h>\n"

    # The class holds only the shown method, so the selector itself proves that the protocol declares it.
    def wrapped(self, unit: Unit, modules: list[GeneratedModule]) -> str:
        text = ""

        for number, chunk in enumerate(unit.methods()):
            module, name = interface(unit, modules, re.sub("With(?:Error|Completion|Result)$", "", next(iter(chunk.names))))
            protocol = module.settings.get("prefix", pascal(module.name)) + name
            signature = chunk.text.split("{\n", 1)[0]
            labels = re.findall(r"(\w+):", PARAMETER.sub(":", signature)) or [next(iter(chunk.names))]
            selector = "".join(f"{label}:" for label in labels) if ":" in signature else labels[0]
            text += f"SEL polyglueSelector{number}(void);\n\nSEL polyglueSelector{number}(void) {{\n    return @selector({selector});\n}}\n\n@interface Methods{number} : NSObject <{protocol}>\n@end\n\n@implementation Methods{number}\n\n{chunk.text}\n@end\n"

        return text

    def folders(self, module: GeneratedModule) -> list[Path]:
        return [module.output / "objc", module.support / "objc/include", *module.hosts]
