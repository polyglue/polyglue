from os.path import realpath
from pathlib import Path


# Follows every symlink of a path that may not exist. Python 3.12 raises an error from Path.resolve for a symlink loop, which later versions return like any missing path.
def real_path(path: Path) -> Path:
    return Path(realpath(path))
