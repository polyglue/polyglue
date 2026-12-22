import re
from collections import Counter
from pathlib import Path


# The text of a native header with every header of its module that it includes put in its place, so a test reads the module's whole C or C++ API.
def read_header(path: Path) -> str:
    def included(match: re.Match[str]) -> str:
        return (path.parent / match[1]).read_text(encoding="utf-8")

    return re.sub(rf'^#include "({re.escape(path.stem)}/[^"]+{re.escape(path.suffix)})"$', included, path.read_text(encoding="utf-8"), flags=re.MULTILINE)


# What a native header declares, without the order, guards and includes that differ between one header per module and one per declaration.
def header_declarations(path: Path) -> Counter[str]:
    lines = [line.strip() for line in read_header(path).splitlines()]
    declared = [line for line in lines if line and not re.match(r'#(?:include|ifndef|ifdef|if|elif|else|endif|error|undef)\b|#define \w+_(?:H|HPP|ALIGNOF|STATIC_ASSERT|ZERO)\b|extern "C"|[}]$|// Generated|/\* (?:Generated|Records that list)', line)]
    return Counter(declared)
