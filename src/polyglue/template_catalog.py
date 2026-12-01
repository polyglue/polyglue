from functools import cache
from importlib.resources import files
from importlib.resources.abc import Traversable

BUILTIN_NAMESPACE = "builtin/"


@cache
def builtin_template_ids() -> frozenset[str]:
    root = files("polyglue") / "templates"
    return frozenset(template_ids(root, ""))


def template_ids(directory: Traversable, prefix: str) -> list[str]:
    ids = []

    for entry in directory.iterdir():
        if entry.is_dir():
            ids.extend(template_ids(entry, f"{prefix}{entry.name}/"))
            continue

        ids.append(f"{prefix}{entry.name}")

    return ids
