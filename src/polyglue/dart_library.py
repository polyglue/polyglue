import re
from collections.abc import Mapping
from posixpath import dirname, relpath

from polyglue.dart_type_names import LIBRARIES, MARK, DartTypeNames

# The prefix through which a file reads a type of Dart or of the support when a type of the module has the same name.
PREFIX = "polyglue"
CORE = "dart:core"
OWNERS = {name: library for library, names in LIBRARIES.items() for name in names}
# Text and comments name no library.
SKIPPED = r"(?P<skipped>//[^\n]*|'(?:\\.|[^'\\\n])*'|\"(?:\\.|[^\"\\\n])*\")"
NAMES = re.compile(rf"{SKIPPED}|(?<![\w$.])(?P<name>[A-Za-z_\ua78f][\w$]*)")


# Writes one generated library: its code, after the imports that the names in the code need and no other.
class DartLibrary:
    # The sources give the file of each type of the module, or the library of a type of another package. The modules are the packages PolyGlue generates.
    def __init__(self, path: str, code: str, sources: Mapping[str, str], modules: tuple[str, ...]) -> None:
        self.path = path
        self.code = code
        self.sources = sources
        self.modules = tuple(f"package:{module}/" for module in modules)
        self.used = {match["name"] for match in NAMES.finditer(code) if match["name"] is not None}

    def render(self) -> str:
        own = {name: source for name in self.used if (source := self.sources.get(name)) is not None}
        # The types of the module that hide one of Dart or of the support in this file.
        hiding = {DartTypeNames.public(name) for name in own if name.startswith(MARK)}
        qualified = {name for name in self.used & hiding if name not in self.sources}
        lines = [self.owned(source, {name for name in own if own[name] == source}) for source in set(own.values()) if source != self.path]

        for library in {OWNERS[name] for name in self.used if name in OWNERS and name not in self.sources}:
            lines += DartLibrary.imported(library, self.used & LIBRARIES[library] - self.sources.keys(), hiding, qualified)

        code = DartLibrary.qualify(self.code, qualified) if qualified else self.code
        groups = ["".join(f"{line}\n" for line in sorted(lines) if DartLibrary.group(line) == group) for group in ("dart", "package", "")]
        return DartTypeNames.public("\n".join((*filter(None, groups), code)))

    # Dart imports its own library unless a file imports it itself.
    @staticmethod
    def imported(library: str, used: frozenset[str] | set[str], hiding: set[str], qualified: set[str]) -> list[str]:
        prefixed = [f"import '{library}' as {PREFIX};"] if used & qualified else []

        if library == CORE:
            return [f"import '{library}';", *prefixed] if prefixed else []

        hidden = sorted(LIBRARIES[library] & hiding)
        return [*([f"import '{library}'{f' hide {", ".join(hidden)}' if hidden and not library.startswith('dart:') else ''};"] if used - qualified else []), *prefixed]

    # A file of another module can also have names that this one declares, so the import lists the ones it uses.
    def owned(self, source: str, names: set[str]) -> str:
        shown = f" show {', '.join(sorted(names, key=DartTypeNames.public))}" if source.startswith(self.modules) else ""
        return f"import '{self.uri(source)}'{shown};"

    # A file of the package is imported from its place, and another package by its name.
    def uri(self, source: str) -> str:
        return source if ":" in source else relpath(source, dirname(self.path))

    # Dart code lists its own libraries first, then those of packages and then those of its package.
    @staticmethod
    def group(line: str) -> str:
        scheme, separator, _ = line.split("'")[1].partition(":")
        return scheme if separator else ""

    @staticmethod
    def qualify(code: str, qualified: set[str]) -> str:
        return NAMES.sub(lambda match: f"{PREFIX}.{match['name']}" if match["name"] in qualified else match[0], code)
