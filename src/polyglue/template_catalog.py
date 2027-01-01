from functools import cache
from importlib.resources import files
from importlib.resources.abc import Traversable

BUILTIN_NAMESPACE = "builtin/"

# Each template family renders one versioned render model. A family's version changes when a variable, filter, macro or generated header its templates rely on changes, so an override written for an older model fails instead of rendering wrong code.
RENDER_MODEL_VERSIONS = {"c": 1, "cpp": 1, "bridge": 2, "c-bridge": 2, "wire": 2, "swift": 3, "objc": 4, "java": 4, "jni": 2, "kotlin": 5, "dart": 4, "wasm": 3, "python": 3, "csharp": 4}


def template_family(template: str) -> str:
    return template.partition("/")[0]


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
