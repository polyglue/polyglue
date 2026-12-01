import json
import re
from hashlib import file_digest, sha256
from ntpath import isreserved
from pathlib import Path
from tempfile import TemporaryDirectory

from filelock import FileLock, Timeout

from polyglue.semantic_error import SemanticError
from polyglue.source_span import SourceSpan

MANIFEST = "polyglue-manifest.json"
MAX_MANIFEST_BYTES = 65_536
OUTPUT_COMPONENT = re.compile(r"[A-Za-z0-9_-][A-Za-z0-9_.-]*")
SHA256 = re.compile(r"[a-f0-9]{64}")


def publish_native(output: Path, module: tuple[str, ...], target: str, generator_version: str, files: dict[str, bytes], *, overwrite_owned: bool, templates: dict[str, dict[str, str]]) -> None:
    root = output.absolute()

    if not root.name or "\x00" in str(root):
        raise output_error("OUTPUT_PATH", root, "Choose a named output directory")

    identity = {"format": 1, "module": list(module), "target": target}
    hashes = {name: sha256(contents).hexdigest() for name, contents in files.items()}

    # Every template the render loaded, built-in or custom and including partials, is recorded with its source and content hash, so any template change is visible in the manifest.
    manifest = dict(identity, generator_version=generator_version, files=hashes, templates=templates)
    expected = (json.dumps(manifest, indent=2, sort_keys=True) + "\n").encode("utf-8")

    if not valid_inventory(hashes) or len(expected) > MAX_MANIFEST_BYTES:
        raise output_error("OUTPUT_INVENTORY", root, "The generated output inventory has invalid paths or exceeds the manifest limit")

    backup = root.with_name(f".{root.name}.polyglue-previous")
    lock_path = root.with_name(f".{root.name.casefold()}.polyglue.lock")

    try:
        resolved = root.resolve()
        if resolved != root or not root.parent.is_dir():
            raise output_error("OUTPUT_PATH", root, "Use an output directory under an existing parent without symlink or traversal components")

        if any((ancestor / MANIFEST).exists() for ancestor in root.parents):
            raise output_error("OUTPUT_PATH", root, "An output bundle cannot be nested in another generated bundle")

        if lock_path.is_symlink():
            raise output_error("OUTPUT_PATH", lock_path, "Output lock cannot be a symlink")

        with FileLock(lock_path, blocking=False, fallback_to_soft=False, preserve_lock_file=True):
            publish(root, backup, identity, expected, files, overwrite_owned)
    except Timeout as error:
        raise output_error("OUTPUT_BUSY", root, "Another process owns the output lock") from error
    except OSError as error:
        raise output_error("OUTPUT_WRITE", root, f"Could not publish output: {error}") from error


def publish(root: Path, backup: Path, identity: dict, expected: bytes, files: dict[str, bytes], overwrite_owned: bool) -> None:
    if backup.exists() or backup.is_symlink():
        existing(backup, identity, overwrite_owned=True)

        if root.exists():
            existing(root, identity, overwrite_owned)
            discard(backup)
        else:
            backup.rename(root)

    has_current = root.exists()

    if has_current:
        actual = existing(root, identity, overwrite_owned)

        if actual == expected:
            return

    with TemporaryDirectory(prefix=f".{root.name}.polyglue-", dir=root.parent) as staging_dir:
        staged = Path(staging_dir) / "bundle"
        staged.mkdir()

        for name, contents in files.items():
            destination = staged / name
            destination.parent.mkdir(parents=True, exist_ok=True)
            destination.write_bytes(contents)

        (staged / MANIFEST).write_bytes(expected)

        if has_current:
            root.rename(backup)

        staged.rename(root)

        if has_current:
            discard(backup)


def valid_inventory(files: object) -> bool:
    if not isinstance(files, dict) or not files:
        return False

    seen = {MANIFEST}

    for name, digest in files.items():
        if not isinstance(digest, str) or SHA256.fullmatch(digest) is None:
            return False

        folded = name.casefold()

        if folded in seen or any(OUTPUT_COMPONENT.fullmatch(part) is None or isreserved(part) for part in name.split("/")):
            return False

        seen.add(folded)

    return True


def existing(root: Path, identity: dict, overwrite_owned: bool) -> bytes | None:
    manifest = root / MANIFEST

    if root.is_symlink() or not manifest.is_file(follow_symlinks=False):
        raise output_error("OUTPUT_UNOWNED", root, "Existing output has no PolyGlue ownership manifest")

    with manifest.open("rb") as stream:
        raw = stream.read(MAX_MANIFEST_BYTES + 1)

    try:
        data = json.loads(raw)
    except (ValueError, RecursionError) as error:
        raise output_error("OUTPUT_UNOWNED", root, "Output ownership manifest is invalid") from error

    if len(raw) > MAX_MANIFEST_BYTES or not isinstance(data, dict) or any(data.get(key) != value for key, value in identity.items()):
        raise output_error("OUTPUT_UNOWNED", root, "Existing output belongs to another module, target or format")

    files = data.get("files")

    if not valid_inventory(files):
        raise output_error("OUTPUT_UNOWNED", root, "Output ownership inventory is invalid")

    names = set(files)
    directories = {directory.as_posix() for name in names for directory in Path(name).parents}
    allowed = names | directories | {MANIFEST}

    for directory in sorted(directories):
        path = root / directory

        if path.is_symlink() or (path.exists() and not path.is_dir()):
            raise output_error("OUTPUT_PATH", path, "Output directories must be real directories")

        if path.exists() and any(entry.relative_to(root).as_posix() not in allowed for entry in path.iterdir()):
            raise output_error("OUTPUT_UNOWNED", root, "The output bundle contains unowned entries")

    changed = False

    for name, digest in files.items():
        path = root / name

        if path.is_symlink() or (path.exists() and not path.is_file()):
            raise output_error("OUTPUT_PATH", path, "An owned file must be a regular file")

        if not path.exists():
            changed = True
            continue

        with path.open("rb") as stream:
            current = file_digest(stream, "sha256").hexdigest()

        if current != digest:
            if not overwrite_owned:
                raise output_error("OUTPUT_MODIFIED", path, "Owned file was edited. Use --overwrite-owned to replace it")

            changed = True

    return None if changed else raw


def discard(root: Path) -> None:
    with TemporaryDirectory(prefix=".polyglue-cleanup-", dir=root.parent) as cleanup:
        root.rename(Path(cleanup) / "previous")


def output_error(code: str, path: Path, message: str) -> SemanticError:
    return SemanticError(code, message, SourceSpan(path.as_posix(), 1, 1, 1, 1, 0, 0))
