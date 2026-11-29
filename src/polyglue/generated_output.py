import json
from hashlib import file_digest, sha256
from pathlib import Path
from tempfile import TemporaryDirectory

from filelock import FileLock, Timeout

from polyglue.semantic_error import SemanticError
from polyglue.source_span import SourceSpan

_MANIFEST = "polyglue-manifest.json"


def publish_native(output: Path, module: tuple[str, ...], target: str, generator_version: str, files: dict[str, bytes], *, overwrite_owned: bool) -> None:
    root = output.absolute()

    if not root.name or "\x00" in str(root):
        raise _error("OUTPUT_PATH", root, "Choose a named output directory")

    identity = {"format": 1, "module": list(module), "target": target}
    hashes = {name: sha256(contents).hexdigest() for name, contents in files.items()}
    manifest = dict(identity, generator_version=generator_version, files=hashes)
    expected = (json.dumps(manifest, indent=2, sort_keys=True) + "\n").encode("utf-8")
    backup = root.with_name(f".{root.name}.polyglue-previous")
    lock_path = root.with_name(f".{root.name.casefold()}.polyglue.lock")

    try:
        resolved = root.resolve()
        if resolved != root or not root.parent.is_dir():
            raise _error("OUTPUT_PATH", root, "Use an output directory under an existing parent without symlink or traversal components")

        if any((ancestor / _MANIFEST).exists() for ancestor in root.parents):
            raise _error("OUTPUT_PATH", root, "An output bundle cannot be nested in another generated bundle")

        if lock_path.is_symlink():
            raise _error("OUTPUT_PATH", lock_path, "Output lock cannot be a symlink")

        with FileLock(lock_path, blocking=False, fallback_to_soft=False, preserve_lock_file=True):
            _publish(root, backup, identity, expected, files, overwrite_owned)
    except Timeout as error:
        raise _error("OUTPUT_BUSY", root, "Another process owns the output lock") from error
    except OSError as error:
        raise _error("OUTPUT_WRITE", root, f"Could not publish output: {error}") from error


def _publish(root: Path, backup: Path, identity: dict, expected: bytes, files: dict[str, bytes], overwrite_owned: bool) -> None:
    names = set(files)

    if backup.exists() or backup.is_symlink():
        _existing(backup, identity, names, overwrite_owned=True)

        if root.exists():
            _existing(root, identity, names, overwrite_owned)
            _discard(backup)
        else:
            backup.rename(root)

    has_current = root.exists()

    if has_current:
        actual = _existing(root, identity, names, overwrite_owned)

        if actual == expected:
            return

    with TemporaryDirectory(prefix=f".{root.name}.polyglue-", dir=root.parent) as staging_dir:
        staged = Path(staging_dir) / "bundle"
        staged.mkdir()

        for name, contents in files.items():
            destination = staged / name
            destination.parent.mkdir(parents=True, exist_ok=True)
            destination.write_bytes(contents)

        (staged / _MANIFEST).write_bytes(expected)

        if has_current:
            root.rename(backup)

        staged.rename(root)

        if has_current:
            _discard(backup)


def _existing(root: Path, identity: dict, names: set[str], overwrite_owned: bool) -> bytes | None:
    manifest = root / _MANIFEST

    if root.is_symlink() or not manifest.is_file(follow_symlinks=False):
        raise _error("OUTPUT_UNOWNED", root, "Existing output has no PolyGlue ownership manifest")

    with manifest.open("rb") as stream:
        raw = stream.read(65_537)

    try:
        data = json.loads(raw)
    except (ValueError, RecursionError) as error:
        raise _error("OUTPUT_UNOWNED", root, "Output ownership manifest is invalid") from error

    if len(raw) > 65_536 or not isinstance(data, dict) or any(data.get(key) != value for key, value in identity.items()):
        raise _error("OUTPUT_UNOWNED", root, "Existing output belongs to another module, target or format")

    files = data.get("files")

    if not isinstance(files, dict) or files.keys() != names:
        raise _error("OUTPUT_UNOWNED", root, "Output ownership inventory is invalid")

    directories = {directory.as_posix() for name in names for directory in Path(name).parents}
    allowed = names | directories | {_MANIFEST}

    for directory in sorted(directories):
        path = root / directory

        if path.is_symlink() or (path.exists() and not path.is_dir()):
            raise _error("OUTPUT_PATH", path, "Output directories must be real directories")

        if path.exists() and any(entry.relative_to(root).as_posix() not in allowed for entry in path.iterdir()):
            raise _error("OUTPUT_UNOWNED", root, "The output bundle contains unowned entries")

    changed = False

    for name, digest in files.items():
        path = root / name

        if path.is_symlink() or (path.exists() and not path.is_file()):
            raise _error("OUTPUT_PATH", path, "An owned file must be a regular file")

        if not path.exists():
            changed = True
            continue

        with path.open("rb") as stream:
            current = file_digest(stream, "sha256").hexdigest()

        if current != digest:
            if not overwrite_owned:
                raise _error("OUTPUT_MODIFIED", path, "Owned file was edited. Use --overwrite-owned to replace it")

            changed = True

    return None if changed else raw


def _discard(root: Path) -> None:
    with TemporaryDirectory(prefix=".polyglue-cleanup-", dir=root.parent) as cleanup:
        root.rename(Path(cleanup) / "previous")


def _error(code: str, path: Path, message: str) -> SemanticError:
    return SemanticError(code, message, SourceSpan(path.as_posix(), 1, 1, 1, 1, 0, 0))
