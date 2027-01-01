from pathlib import Path

from generated_files import body

from polyglue.compiler import Compiler


# Generates one module for Swift and gives the text of each file below the swift folder, without its header.
def swift_output(root: Path, source: str, settings: str = "") -> dict[str, str]:
    (root / "module.yaml").write_text(f"module: {{name: demo}}\nsources: [demo.idl]\n{settings}", encoding="utf-8")
    (root / "demo.idl").write_text(source, encoding="utf-8")
    return swift_files(root / "module.yaml", root / "out")


def swift_files(config: Path, output: Path) -> dict[str, str]:
    files = Compiler.from_file(config).generate("swift", output)
    return {name.removeprefix("swift/"): body((output / name).read_text(encoding="utf-8")) for name in files if name.startswith(("swift/", "c/module."))}


# Every Swift file of a bundle as one text, for a test that looks for a declaration wherever it is.
def swift_text(bundle: Path) -> str:
    return "\n".join(path.read_text(encoding="utf-8") for path in sorted((bundle / "swift").rglob("*.swift")))
