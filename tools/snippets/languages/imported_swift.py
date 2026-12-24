from pathlib import Path

from snippets.generated_module import GeneratedModule
from snippets.languages.language import pascal
from snippets.languages.swift import Swift
from snippets.project import Project


class ImportedSwift(Swift):
    """Swift code that imports the Clang modules of the Objective-C bindings."""

    name = "swift-objc"
    target = "objc"

    def module(self, module: GeneratedModule) -> str:
        return module.settings.get("module", pascal(module.name))

    def compiler(self, project: Project, work: Path) -> list[str | Path]:
        # Every bundle holds the same support headers, and Clang accepts their modules only once.
        support = [module.output / folder for module in project.modules[:1] for folder in ("support/objc/include", "support/c/include")]
        folders = [module.output / folder for module in project.modules for folder in ("objc", "include")] + support
        return ["swiftc", "-swift-version", "6", "-suppress-warnings", "-module-cache-path", work / "cache", *(flag for folder in folders for flag in ("-I", folder, "-Xcc", f"-I{folder}"))]

    # Swift imports the headers directly, so no module compiles first.
    def build(self, project: Project, work: Path) -> None:
        return
