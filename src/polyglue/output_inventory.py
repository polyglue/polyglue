import re
from collections.abc import Iterable

MANIFEST = "polyglue-manifest.json"
# The longest file name every supported file system accepts. A component holds only ASCII, so its characters are its bytes.
MAX_COMPONENT_LENGTH = 255
OUTPUT_COMPONENT = re.compile(r"[A-Za-z0-9_-][A-Za-z0-9_.+-]*")
RESERVED_DEVICE_NAMES = frozenset({"CON", "PRN", "AUX", "NUL", *(f"COM{digit}" for digit in range(1, 10)), *(f"LPT{digit}" for digit in range(1, 10))})


class OutputInventory:
    # Every planned path must be portable: plain relative components, no reserved Windows name and no two paths that differ only by case.
    @staticmethod
    def problem(names: Iterable[str]) -> str | None:
        seen = {MANIFEST: MANIFEST}

        for name in names:
            invalid = next((part for part in name.split("/") if OUTPUT_COMPONENT.fullmatch(part) is None), None)

            if invalid is not None:
                return f"Output path {name} has the invalid component {invalid!r}"

            reserved = next((part for part in name.split("/") if OutputInventory.reserved(part)), None)

            if reserved is not None:
                return f"Output path {name} uses the reserved file name {reserved}"

            oversized = next((part for part in name.split("/") if len(part) > MAX_COMPONENT_LENGTH), None)

            if oversized is not None:
                return f"The file name {oversized} is longer than {MAX_COMPONENT_LENGTH} characters. Give the declaration a shorter name or put a part of the type in a record"

            folded = name.casefold()

            if folded in seen:
                return f"Output paths {seen[folded]} and {name} differ only by case"

            seen[folded] = name

        return None

    # Windows reserves its device names whatever the extension, and a name ending in a dot or space cannot be created. A component already holds only letters, digits, underscores, dots and hyphens.
    @staticmethod
    def reserved(component: str) -> bool:
        if component.endswith((".", " ")):
            return True

        return component.partition(".")[0].upper() in RESERVED_DEVICE_NAMES
