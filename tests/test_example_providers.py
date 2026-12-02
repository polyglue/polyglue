import re
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
SOURCES = sorted(path for folder in ("examples", "tests") for pattern in ("*.c", "*.cpp", "*.mm") for path in (ROOT / folder).rglob(pattern))
# Only generated tables are checked. A table type that the source defines itself belongs to a test of the C core.
TABLE = re.compile(r"\b([a-z]\w*_table)\s+[\w:]+\s*=\s*\{\s*\{POLYGLUE_ABI_VERSION,\s*sizeof\(\w+\)\},\s*([^;]*)\};")


def provider_entries(source: str) -> list[str]:
    entries = []

    for match in TABLE.finditer(source):
        if re.search(rf"\}}\s*{match.group(1)};", source):
            continue

        entries.extend(name.strip() for name in match.group(2).split(",") if re.fullmatch(r"\s*[A-Za-z_]\w*\s*", name) and name.strip() not in {"NULL", "nullptr"})

    return entries


def test_every_hand_written_provider_entry_accepts_error_details():
    checked = 0

    for path in SOURCES:
        source = path.read_text(encoding="utf-8", errors="replace")
        headers = [path.with_suffix(suffix) for suffix in (".h", ".hpp")]
        declarations = source + "".join(header.read_text(encoding="utf-8") for header in headers if header.is_file())

        for name in provider_entries(source):
            signature = re.search(rf"\b(?:\w+::)?{name}\(([^)]*)\)", declarations)
            assert signature is not None, (path, name)

            # An async entry reports its failure through its completion, so only synchronous entries take error details.
            if "polyglue_token completion" in signature.group(1):
                continue

            assert "polyglue_error_details" in signature.group(1), (path.relative_to(ROOT).as_posix(), name)
            checked += 1

    assert checked > 50


def test_no_example_declares_a_function_with_a_literal_argument():
    declaration = re.compile(r'^extern "C" [^(;]*\([^)]*\bnullptr\);$', re.MULTILINE)
    corrupted = [path.relative_to(ROOT).as_posix() for path in SOURCES if declaration.search(path.read_text(encoding="utf-8", errors="replace"))]

    assert corrupted == []
