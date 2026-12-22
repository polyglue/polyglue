import re
from pathlib import Path

CORE = Path(__file__).resolve().parents[1] / "support/core/src"

# The standard library of GCC or of MSVC allocates while it default-constructs these types, so a noexcept constructor that holds one terminates the process when that allocation fails.
ALLOCATING_MEMBERS = re.compile(r"^\s+(std::(deque|condition_variable_any|list|map|set|unordered_map|unordered_set)|CancellationObserver::Queue)\b[^;(]*;", re.MULTILINE)


def test_core_classes_with_allocating_members_have_no_noexcept_constructor():
    offenders = []

    for header in sorted(CORE.glob("*.hpp")):
        source = header.read_text(encoding="utf-8")

        for match in re.finditer(r"\bclass (\w+)\b[^;{]*\{", source):
            name = match.group(1)
            body = source[match.end() : source.find("\n};", match.end())]

            if ALLOCATING_MEMBERS.search(body) and re.search(rf"\b{name}\([^)]*\)\s*noexcept\b", body):
                offenders.append(f"{header.name}: {name}")

    assert offenders == []
