import json
import re
from hashlib import file_digest, sha256
from pathlib import Path
from tempfile import TemporaryDirectory

from filelock import FileLock, Timeout

from polyglue.compiler_limits import DEFAULT_LIMITS
from polyglue.output_inventory import MANIFEST, OutputInventory
from polyglue.real_path import real_path
from polyglue.semantic_error import SemanticError
from polyglue.source_span import SourceSpan

# A manifest entry is a path and a digest, about 128 bytes, so every declaration the limits allow has room for 32 generated files.
MAX_MANIFEST_BYTES = DEFAULT_LIMITS.max_declarations * 32 * 128
SHA256 = re.compile(r"[a-f0-9]{64}")
# The source folders a build compiles as a whole, with the extension it collects, so a retired file left there would still be compiled. Every other target lists its files or loads them by name.
COMPILED_FOLDERS = {
    "kotlin": (("kotlin/", ".kt"), ("support/kotlin/", ".kt"), ("support/jvm/", ".java")),
    "java": (("java/", ".java"), ("support/java/", ".java"), ("support/jvm/", ".java")),
    "csharp": (("csharp/", ".cs"), ("support/csharp/", ".cs")),
    "swift": (("support/swift/", ".swift"), ("support/core/src/", ".cpp")),
}


def publish_native(output: Path, module: tuple[str, ...], target: str, files: dict[str, bytes], metadata: dict[str, object], *, overwrite_owned: bool, cleanup_retired: bool) -> None:
    root = output.absolute()

    if not root.name or "\x00" in str(root):
        raise output_error("OUTPUT_PATH", root, "Choose a named output directory")

    identity = {"format": 1, "module": list(module), "target": target}
    hashes = {name: sha256(contents).hexdigest() for name, contents in files.items()}
    manifest = dict(identity, files=hashes, **metadata)

    if not valid_inventory(hashes):
        raise output_error("OUTPUT_INVENTORY", root, "The generated output inventory has invalid paths")

    backup = root.with_name(f".{root.name}.polyglue-previous")
    lock_path = root.with_name(f".{root.name.casefold()}.polyglue.lock")

    try:
        resolved = real_path(root)
        if resolved != root or not root.parent.is_dir():
            raise output_error("OUTPUT_PATH", root, "Use an output directory under an existing parent without symlink or traversal components")

        if any((ancestor / MANIFEST).exists() for ancestor in root.parents):
            raise output_error("OUTPUT_PATH", root, "An output bundle cannot be nested in another generated bundle")

        if lock_path.is_symlink():
            raise output_error("OUTPUT_PATH", lock_path, "Output lock cannot be a symlink")

        with FileLock(lock_path, blocking=False, fallback_to_soft=False, preserve_lock_file=True):
            publish(root, backup, identity, manifest, files, overwrite_owned, cleanup_retired)
    except Timeout as error:
        raise output_error("OUTPUT_BUSY", root, "Another process owns the output lock") from error
    except OSError as error:
        raise output_error("OUTPUT_WRITE", root, f"Could not publish output: {error}") from error


def publish(root: Path, backup: Path, identity: dict, manifest: dict, files: dict[str, bytes], overwrite_owned: bool, cleanup_retired: bool) -> None:
    if backup.exists() or backup.is_symlink():
        existing(backup, identity, overwrite_owned=True)

        if root.exists():
            existing(root, identity, overwrite_owned)
            discard(backup)
        else:
            backup.rename(root)

    has_current = root.exists()
    retired: dict[str, str] = {}
    preserved: dict[str, bytes] = {}

    if has_current:
        current, raw, intact = existing(root, identity, overwrite_owned, replaced={name.casefold() for name in files})
        retired, preserved = retire(root, current, files, cleanup_retired)
        check_retired(root, identity["target"], retired, cleanup_retired)
        expected = serialize(dict(manifest, retired=retired))

        if intact and raw == expected:
            return
    else:
        expected = serialize(dict(manifest, retired=retired))

    if len(expected) > MAX_MANIFEST_BYTES:
        raise output_error("OUTPUT_INVENTORY", root, "The generated output inventory exceeds the manifest limit")

    with TemporaryDirectory(prefix=f".{root.name}.polyglue-", dir=root.parent) as staging_dir:
        staged = Path(staging_dir) / "bundle"
        staged.mkdir()

        for name, contents in (files | preserved).items():
            destination = staged / name
            destination.parent.mkdir(parents=True, exist_ok=True)
            destination.write_bytes(contents)

        (staged / MANIFEST).write_bytes(expected)

        if has_current:
            root.rename(backup)

        staged.rename(root)

        if has_current:
            discard(backup)


# A file the previous bundle owned and the new plan no longer emits stays owned as retired. Cleanup deletes it only when its content still matches the recorded hash, so an edited retired file is always preserved. A name that changes only its case is one file on macOS and Windows, so the new file replaces the old one everywhere.
def retire(root: Path, current: dict, files: dict[str, bytes], cleanup: bool) -> tuple[dict[str, str], dict[str, bytes]]:
    owned = current["retired"] | current["files"]
    emitted = {name.casefold() for name in files}
    retired = {}
    preserved = {}

    for name in sorted(name for name in owned if name.casefold() not in emitted):
        path = root / name

        if path.is_symlink() or not path.is_file():
            continue

        contents = path.read_bytes()

        if cleanup and sha256(contents).hexdigest() == owned[name]:
            continue

        retired[name] = owned[name]
        preserved[name] = contents

    return retired, preserved


# Nothing is written before this check, so the previous bundle stays complete until the retired file is gone.
def check_retired(root: Path, target: str, retired: dict[str, str], cleanup: bool) -> None:
    compiled = [name for name in retired if any(name.startswith(folder) and name.endswith(extension) for folder, extension in COMPILED_FOLDERS.get(target, ()))]

    if not compiled:
        return

    action = "It was edited, so move your changes to a file of your own and delete it" if cleanup else "Use --cleanup-retired to delete retired files"
    others = f" and {len(compiled) - 1} more" if len(compiled) > 1 else ""
    raise output_error("OUTPUT_RETIRED", root / compiled[0], f"The IDL no longer produces {compiled[0]}{others}, and the {target} build would still compile it. {action}")


def serialize(manifest: dict) -> bytes:
    return (json.dumps(manifest, indent=2, sort_keys=True) + "\n").encode("utf-8")


def valid_inventory(files: object, *, allow_empty: bool = False) -> bool:
    if not isinstance(files, dict) or (not files and not allow_empty):
        return False

    if any(not isinstance(digest, str) or SHA256.fullmatch(digest) is None for digest in files.values()):
        return False

    return OutputInventory.problem(files) is None


# The manifest of an output that could be reused as it is: valid, owned by this module and target, with every owned file intact, no unowned entry and no pending backup. Anything else returns None, and publication then reports or repairs it under the lock.
def reusable_manifest(output: Path, identity: dict) -> dict | None:
    root = output.absolute()

    if not root.name or not root.exists():
        return None

    backup = root.with_name(f".{root.name}.polyglue-previous")

    if backup.exists() or backup.is_symlink():
        return None

    try:
        current, _, intact = existing(root, identity, overwrite_owned=True)
    except SemanticError:
        return None

    return current if intact else None


def read_manifest(manifest: Path) -> dict | None:
    with manifest.open("rb") as stream:
        raw = stream.read(MAX_MANIFEST_BYTES + 1)

    data = json.loads(raw)

    if len(raw) > MAX_MANIFEST_BYTES or not isinstance(data, dict):
        return None

    data.setdefault("retired", {})

    if not valid_inventory(data.get("files")) or not valid_inventory(data["retired"], allow_empty=True) or set(data["files"]) & set(data["retired"]):
        return None

    return data


# The replaced names are the files the new plan emits, without their case.
def existing(root: Path, identity: dict, overwrite_owned: bool, *, replaced: set[str] | None = None) -> tuple[dict, bytes, bool]:
    manifest = root / MANIFEST

    if root.is_symlink() or manifest.is_symlink() or not manifest.is_file():
        raise output_error("OUTPUT_UNOWNED", root, "Existing output has no PolyGlue ownership manifest")

    try:
        data = read_manifest(manifest)
    except (ValueError, RecursionError) as error:
        raise output_error("OUTPUT_UNOWNED", root, "Output ownership manifest is invalid") from error

    if data is None:
        raise output_error("OUTPUT_UNOWNED", root, "Output ownership inventory is invalid")

    if any(data.get(key) != value for key, value in identity.items()):
        raise output_error("OUTPUT_UNOWNED", root, "Existing output belongs to another module, target or format")

    files = data["files"]
    names = set(files) | set(data["retired"])
    directories = {directory.as_posix() for name in names for directory in Path(name).parents}
    allowed = names | directories | {MANIFEST}

    for directory in sorted(directories):
        path = root / directory

        if path.is_symlink() or (path.exists() and not path.is_dir()):
            raise output_error("OUTPUT_PATH", path, "Output directories must be real directories")

        if path.exists() and any(not owned_entry(root, entry, allowed) for entry in path.iterdir()):
            raise output_error("OUTPUT_UNOWNED", root, "The output bundle contains unowned entries")

    intact = True

    for name in sorted(names):
        path = root / name

        if path.is_symlink() or (path.exists() and not path.is_file()):
            raise output_error("OUTPUT_PATH", path, "An owned file must be a regular file")

    for name, digest in files.items():
        path = root / name

        if not path.exists():
            intact = False
            continue

        with path.open("rb") as stream:
            current = file_digest(stream, "sha256").hexdigest()

        if current == digest:
            continue

        # An edited file that the new plan no longer emits becomes retired and is preserved, so only a file the plan replaces needs authorization.
        if (replaced is None or name.casefold() in replaced) and not overwrite_owned:
            raise output_error("OUTPUT_MODIFIED", path, "Owned file was edited. Use --overwrite-owned to replace it")

        intact = False

    # A retired file that the new plan emits again is replaced like any other, so an edit needs the same authorization.
    for name in sorted(name for name in data["retired"] if name.casefold() in (replaced or set())):
        path = root / name

        if path.exists() and sha256(path.read_bytes()).hexdigest() != data["retired"][name] and not overwrite_owned:
            raise output_error("OUTPUT_MODIFIED", path, "Retired file was edited. Use --overwrite-owned to replace it")

    return data, manifest.read_bytes(), intact


# A file system that ignores case can report an owned entry with the case of an older name, so such an entry is owned only when both names reach the same file.
def owned_entry(root: Path, entry: Path, allowed: set[str]) -> bool:
    name = entry.relative_to(root).as_posix()
    return name in allowed or any(owned.casefold() == name.casefold() and (root / owned).exists() and entry.samefile(root / owned) for owned in allowed)


def discard(root: Path) -> None:
    with TemporaryDirectory(prefix=".polyglue-cleanup-", dir=root.parent) as cleanup:
        root.rename(Path(cleanup) / "previous")


def output_error(code: str, path: Path, message: str) -> SemanticError:
    return SemanticError(code, message, SourceSpan(path.as_posix(), 1, 1, 1, 1, 0, 0))
