import re
from collections.abc import Collection

# The packages every file of a language imports by itself.
DEFAULT_PACKAGES = {"java": frozenset({"java.lang"}), "kotlin": frozenset({"java.lang", "kotlin", "kotlin.annotation", "kotlin.collections", "kotlin.comparisons", "kotlin.io", "kotlin.jvm", "kotlin.ranges", "kotlin.sequences", "kotlin.text"})}
QUALIFIED_NAME = re.compile(r"[\w$]+(?:\.[\w$]+)+")


# The names one Kotlin or Java file uses. A type is written with its plain name and imported, and keeps its package only where another type of the file has the same name.
class JvmFile:
    def __init__(self, language: str, package: str, declared: Collection[str], nested: Collection[str] = ()) -> None:
        self.language = language
        self.package = package
        # The types of the package, which a file sees without an import.
        self.declared = frozenset(declared)
        # The types inside the declaration of the file, which hide any other type with their name.
        self.nested = frozenset(nested)
        self.imported: dict[str, str] = {}
        # Whether the file names an array of unsigned numbers, which Kotlin still calls experimental.
        self.unsigned_arrays = False

    @property
    def imports(self) -> tuple[str, ...]:
        return tuple(sorted(f"{package}.{name}" for name, package in self.imported.items()))

    def name(self, qualified: str) -> str:
        package, _, name = qualified.rpartition(".")

        if not package:
            return qualified

        if name in self.nested or (package != self.package and (name in self.declared or self.imported.get(name, package) != package)):
            return qualified

        if package != self.package and package not in DEFAULT_PACKAGES[self.language]:
            self.imported[name] = package

        return name

    # A type the app writes itself, whose type arguments are names too.
    def spelled(self, written: str) -> str:
        return QUALIFIED_NAME.sub(lambda match: self.name(match[0]), written)
