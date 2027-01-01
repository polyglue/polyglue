import json
from base64 import urlsafe_b64encode
from hashlib import sha256
from importlib.metadata import Distribution, distribution
from pathlib import Path, PurePosixPath

from polyglue.semantic_error import SemanticError
from polyglue.source_span import SourceSpan

COMPONENT_TARGETS = {"csharp": {"csharp"}, "dart": {"dart"}, "java": {"java"}, "jni": {"java", "kotlin"}, "jvm": {"java", "kotlin"}, "kotlin": {"kotlin"}, "objc": {"objc"}, "python": {"python"}, "swift": {"swift"}, "wasm": {"wasm"}, "wire": {"csharp", "dart", "wasm"}}
MAX_RESOURCE_BYTES = 16 * 1024 * 1024
# A file of the support that nothing else in an installed package has, which leads to its folder.
ANCHOR = "cmake/polyglue.cmake"
# The files that tools leave in a checkout.
LOCAL_NAMES = {".DS_Store", ".dart_tool", "__pycache__", "pubspec.lock"}
CHECKOUT_SUPPORT = Path(__file__).resolve().parents[2] / "support"


# The place of a support file in the support folder of an app, which holds each component once.
def support_folder_name(relative: PurePosixPath) -> str:
    component = relative.parts[0]

    if component == "python" and relative.parts[1] == "runtime":
        return PurePosixPath("python", *relative.parts[2:]).as_posix()

    return relative.as_posix()


# The part of the support a file belongs to: its folder, or for a CMake file of one language, that language.
def support_component(relative: PurePosixPath) -> str:
    return relative.stem if relative.parts[0] == "cmake" else relative.parts[0]


# The support of several targets in one folder.
def load_shared_support(span: SourceSpan, targets: frozenset[str]) -> dict[str, bytes]:
    return {support_folder_name(relative): contents for relative, contents in support_sources(span).items() if COMPONENT_TARGETS.get(support_component(relative), targets) & targets}


def support_sources(span: SourceSpan) -> dict[PurePosixPath, bytes]:
    package = distribution("polyglue")
    return checkout_support(CHECKOUT_SUPPORT, span) if is_editable(package) else installed_support(package, span)


# An editable install runs the templates of the checkout, while its installed support is a copy from the day of the install.
def is_editable(package: Distribution) -> bool:
    origin = package.read_text("direct_url.json")
    return origin is not None and json.loads(origin).get("dir_info", {}).get("editable", False)


# Reads the support of the checkout the generator runs from, without what Python and Dart leave beside its sources, which no wheel carries.
def checkout_support(root: Path, span: SourceSpan) -> dict[PurePosixPath, bytes]:
    if not (root / ANCHOR).is_file():
        raise SemanticError("SUPPORT_RESOURCES", "The checkout of an editable install must contain the native support root", span)

    support = {}

    for source in sorted(root.rglob("*")):
        relative = PurePosixPath(source.relative_to(root).as_posix())

        if LOCAL_NAMES.intersection(relative.parts):
            continue

        if source.is_symlink():
            raise SemanticError("SUPPORT_RESOURCES", f"Support resource escapes its checkout: {relative}", span)

        if source.is_file():
            support[relative] = read_resource(source, MAX_RESOURCE_BYTES, relative, span)

    return support


def installed_support(package: Distribution, span: SourceSpan) -> dict[PurePosixPath, bytes]:
    entries = tuple(package.files or ())
    anchors = [entry for entry in entries if entry.as_posix().endswith(f"/{ANCHOR}")]

    if len(anchors) != 1:
        raise SemanticError("SUPPORT_RESOURCES", "The installed package must contain one native support root", span)

    base = anchors[0].parent.parent
    installed_root = Path(package.locate_file(base)).resolve()
    support = {}

    for entry in sorted(entries):
        if not entry.is_relative_to(base):
            continue

        relative = PurePosixPath(entry.relative_to(base))

        # pip compiles the Python sources it installs and records the bytecode without a size or a hash. It is not part of the support.
        if "__pycache__" in relative.parts:
            continue

        source = Path(package.locate_file(entry))

        if ".." in relative.parts or source.is_symlink() or not source.resolve().is_relative_to(installed_root):
            raise SemanticError("SUPPORT_RESOURCES", f"Support resource escapes its installed root: {relative}", span)

        size = entry.size

        if size is None or not 0 <= size <= MAX_RESOURCE_BYTES:
            raise SemanticError("SUPPORT_RESOURCES", f"Installed support resource has an invalid size: {relative}", span)

        contents = read_resource(source, size, relative, span)
        encoded = urlsafe_b64encode(sha256(contents).digest()).decode("ascii").rstrip("=")
        expected = entry.hash

        if len(contents) != size or expected is None or expected.mode != "sha256" or expected.value != encoded:
            raise SemanticError("SUPPORT_RESOURCES", f"Installed support resource hash mismatch: {relative}", span)

        support[relative] = contents

    return support


# Reads at most one byte over the limit, so a file that grew is found without loading all of it.
def read_resource(source: Path, limit: int, relative: PurePosixPath, span: SourceSpan) -> bytes:
    try:
        with source.open("rb") as stream:
            contents = stream.read(limit + 1)
    except OSError as error:
        raise SemanticError("SUPPORT_RESOURCES", f"Could not read support resource: {relative}", span) from error

    if len(contents) > limit:
        raise SemanticError("SUPPORT_RESOURCES", f"Support resource is larger than expected: {relative}", span)

    return contents
