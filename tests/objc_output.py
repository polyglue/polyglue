from pathlib import Path

from generated_files import body

from polyglue.compiler import Compiler


# Generates one module for Objective-C and gives the text of each file below the objc folder, without its header.
def objc_output(root: Path, source: str, settings: str = "") -> dict[str, str]:
    root.mkdir(exist_ok=True)
    (root / "module.yaml").write_text(f"module: {{name: demo}}\nsources: [demo.idl]\n{settings}", encoding="utf-8")
    (root / "demo.idl").write_text(source, encoding="utf-8")
    return objc_files(root / "module.yaml", root / "out")


def objc_files(config: Path, output: Path) -> dict[str, str]:
    files = Compiler.from_file(config).generate("objc", output)
    return {name.removeprefix("objc/"): body((output / name).read_text(encoding="utf-8")) for name in files if name.startswith("objc/")}


# Every Objective-C file of a bundle as one text, for a test that looks for a declaration wherever it is.
def objc_text(bundle: Path) -> str:
    return "\n".join(path.read_text(encoding="utf-8") for path in sorted((bundle / "objc").rglob("*.*")))
