from base64 import urlsafe_b64encode
from hashlib import sha256
from importlib.metadata import distribution
from pathlib import Path, PurePosixPath

from polyglue.semantic_error import SemanticError
from polyglue.source_span import SourceSpan

COMPONENT_TARGETS = {"csharp": {"csharp"}, "dart": {"dart"}, "java": {"java"}, "jni": {"java", "kotlin"}, "kotlin": {"kotlin"}, "kotlin-async": {"kotlin"}, "objc": {"objc"}, "python": {"python"}, "swift": {"swift"}, "wasm": {"wasm"}}


def load_native_support(span: SourceSpan, *, target: str = "c") -> dict[str, bytes]:
    package = distribution("polyglue")
    entries = tuple(package.files or ())
    anchors = [entry for entry in entries if entry.name == "CMakeLists.txt"]

    if len(anchors) != 1:
        raise SemanticError("SUPPORT_RESOURCES", "The installed package must contain one native support root", span)

    base = anchors[0].parent
    installed_root = Path(package.locate_file(base)).resolve()
    resources = {}

    for entry in sorted(entries):
        if not entry.is_relative_to(base):
            continue

        relative = entry.relative_to(base)

        component = relative.parts[0]

        if component in COMPONENT_TARGETS and target not in COMPONENT_TARGETS[component]:
            continue

        source = Path(package.locate_file(entry))

        if ".." in relative.parts or source.is_symlink() or not source.resolve().is_relative_to(installed_root):
            raise SemanticError("SUPPORT_RESOURCES", f"Support resource escapes its installed root: {relative}", span)

        size = entry.size

        if size is None or not 0 <= size <= 16 * 1024 * 1024:
            raise SemanticError("SUPPORT_RESOURCES", f"Installed support resource has an invalid size: {relative}", span)

        try:
            with source.open("rb") as stream:
                contents = stream.read(size + 1)
        except OSError as error:
            raise SemanticError("SUPPORT_RESOURCES", f"Could not read installed support resource: {relative}", span) from error

        encoded = urlsafe_b64encode(sha256(contents).digest()).decode("ascii").rstrip("=")
        expected = entry.hash

        if len(contents) != size or expected is None or expected.mode != "sha256" or expected.value != encoded:
            raise SemanticError("SUPPORT_RESOURCES", f"Installed support resource hash mismatch: {relative}", span)

        # The Dart runtime is its own package, so every generated module package and the modules that import it share one copy of its classes.
        name = f"dart-support/lib/{relative.name}" if component == "dart" and relative.suffix == ".dart" else f"support/{relative.as_posix()}"

        # The Python runtime is an importable package next to the generated package, so both are found on one import path.
        if component == "python" and relative.parts[1] == "runtime":
            name = PurePosixPath("python", *relative.parts[2:]).as_posix()
        resources[name] = contents

    return resources
