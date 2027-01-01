from collections.abc import Iterator
from contextlib import contextmanager
from pathlib import Path

from filelock import FileLock, Timeout

from polyglue.output_error import output_error

LOCK = ".polyglue.lock"


# One run at a time writes the generated code or the support of a project.
@contextmanager
def output_lock(root: Path) -> Iterator[None]:
    path = root / LOCK

    if path.is_symlink():
        raise output_error("OUTPUT_PATH", path, "The output lock cannot be a symlink")

    try:
        with FileLock(path, blocking=False, fallback_to_soft=False, preserve_lock_file=True):
            yield
    except Timeout as error:
        raise output_error("OUTPUT_BUSY", root, "Another process owns the output lock") from error
    except OSError as error:
        raise output_error("OUTPUT_WRITE", root, f"Could not write the output: {error}") from error
