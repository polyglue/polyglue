from pathlib import Path

from snippets.generated_module import GeneratedModule
from snippets.languages.language import pascal
from snippets.languages.swift import Swift
from snippets.project import Project


class ImportedSwift(Swift):
    """Swift code that imports the Clang modules of the Objective-C bindings."""

    name = "swift-objc"
    target = "objc"
    support = "PolyGlueObjC"

    def module(self, module: GeneratedModule) -> str:
        return module.settings.get("module", pascal(module.name))

    def compiler(self, project: Project, work: Path) -> list[str | Path]:
        folders = [module.output / "objc" for module in project.modules] + [module.support / "objc/include" for module in project.modules[:1]]
        return ["swiftc", "-swift-version", "6", "-suppress-warnings", "-module-cache-path", work / "cache", *(flag for folder in folders for flag in ("-I", folder))]

    # Swift imports the headers directly, so no module compiles first.
    def build(self, project: Project, work: Path) -> None:
        return
