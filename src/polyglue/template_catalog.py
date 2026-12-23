from functools import cache
from importlib.resources import files
from importlib.resources.abc import Traversable

BUILTIN_NAMESPACE = "builtin/"

# Each template family renders one versioned render model. A family's version changes when a variable, filter or macro its templates rely on changes, so an override written for an older model fails instead of rendering wrong code.
RENDER_MODEL_VERSIONS = {"native": 1, "swift": 1, "objc": 1, "java": 1, "kotlin": 1, "dart": 1, "flutter": 1, "wasm": 1, "javascript": 1, "python": 1, "csharp": 1}


def template_family(template: str) -> str:
    family, separator, _ = template.partition("/")
    return family if separator and family in RENDER_MODEL_VERSIONS else "native"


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
