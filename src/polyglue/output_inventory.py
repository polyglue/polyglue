import re
from collections.abc import Iterable
from ntpath import isreserved

MANIFEST = "polyglue-manifest.json"
OUTPUT_COMPONENT = re.compile(r"[A-Za-z0-9_-][A-Za-z0-9_.-]*")


class OutputInventory:
    # Every planned path must be portable: plain relative components, no reserved Windows name and no two paths that differ only by case.
    @staticmethod
    def problem(names: Iterable[str]) -> str | None:
        seen = {MANIFEST: MANIFEST}

        for name in names:
            invalid = next((part for part in name.split("/") if OUTPUT_COMPONENT.fullmatch(part) is None), None)

            if invalid is not None:
                return f"Output path {name} has the invalid component {invalid!r}"

            reserved = next((part for part in name.split("/") if isreserved(part)), None)

            if reserved is not None:
                return f"Output path {name} uses the reserved file name {reserved}"

            folded = name.casefold()

            if folded in seen:
                return f"Output paths {seen[folded]} and {name} differ only by case"

            seen[folded] = name

        return None
