from pathlib import Path

from generated_files import body

from polyglue.compiler import Compiler


# Generates the Dart package of one module and returns its files below lib, without the header comment.
def dart_files(root: Path, source: str, settings: str = "{}") -> dict[str, str]:
    config = root / "module.yaml"
    config.write_text(f"module: {{name: demo}}\nsources: [main.idl]\ntargets:\n  dart: {settings}\n", encoding="utf-8")
    (root / "main.idl").write_text(source, encoding="utf-8")
    Compiler.from_file(config).generate("dart", root / "out")
    folder = root / "out/dart/lib"
    return {path.relative_to(folder).as_posix(): body(path.read_text(encoding="utf-8")) for path in sorted(folder.rglob("*.dart"))}
