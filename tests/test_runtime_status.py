import re
from pathlib import Path

from native_headers import read_header

SUPPORT = Path(__file__).resolve().parents[1] / "support"


def defined_statuses() -> list[str]:
    header = read_header(SUPPORT / "c/include/polyglue/abi.h")
    c = header[header.index("#define POLYGLUE_OK 0u") :]
    block = c[: c.index("#define POLYGLUE_STATUS_LAST")]
    values = {int(value): name for name, value in re.findall(r"#define POLYGLUE_([A-Z_]+) (\d+)u", block)}
    last = int(re.search(r"#define POLYGLUE_STATUS_LAST (\d+)u", c).group(1))
    assert sorted(values) == list(range(last + 1))
    return [values[index] for index in range(last + 1)]


def pascal(name: str) -> str:
    return "".join(part.capitalize() for part in name.split("_"))


def camel(name: str) -> str:
    head = pascal(name)
    return head[:1].lower() + head[1:]


def test_every_target_names_the_complete_status_set_in_abi_order():
    expected = defined_statuses()
    tables = {
        "status.cpp": ("core/src/status.cpp", r"\{\n(.*?)\n\};", r"\"([A-Z_]+)\"", expected),
        "C++": ("c/include/polyglue/abi.h", r"enum Status : uint32_t \{\n(.*?)\n    \};", r"(\w+) = \d+", [pascal(name) for name in expected]),
        "Objective-C": ("objc/include/polyglue/objc-status.h", r"\{\n(.*?)\n\}", r"PolyGlueStatus(\w+) = \d+", [pascal(name) for name in expected]),
        "Swift": ("swift/PolyGlueStatus.swift", r"\{\n(.*?)\n\}", r"case (\w+) = \d+", [camel(name) for name in expected]),
        "C#": ("csharp/runtime/PolyGlueStatus.cs", r"\{\n(.*?)\n\}", r"(\w+) = \d+,", [pascal(name) for name in expected]),
        "Java and Kotlin": ("jvm/polyglue/support/PolyGlueStatus.java", r"\{\n(.*?);", r"(\w+)\(\d+\)", [pascal(name) for name in expected]),
        "Dart": ("dart/runtime/polyglue_status.dart", r"\{\n(.*?);", r"(\w+)", [camel(name) for name in expected]),
        "Python": ("python/runtime/polyglue_support/status.py", r"class PolyGlueStatus\(IntEnum\):\n(.*?)\n\n", r"(\w+) = \d+", list(expected)),
        "JavaScript": ("wasm/polyglue-status.mjs", r"Object\.freeze\(\{(.*?)\}\)", r"(\w+: \"\w+\")", [f'{pascal(name)}: "{camel(name)}"' for name in expected]),
    }

    assert len(expected) == 31
    assert {"NOT_READY", "CLOSED_ATTACHMENT", "WRONG_EXECUTOR", "DEADLINE_EXCEEDED", "MISSING_BINARY"} <= set(expected)

    for label, (path, pattern, entry, names) in tables.items():
        source = (SUPPORT / path).read_text(encoding="utf-8")
        table = re.search(pattern, source, re.DOTALL).group(1)
        assert re.findall(entry, table) == names, label

    for path, entry in (("swift/PolyGlueStatus.swift", r"case \w+ = (\d+)"), ("c/include/polyglue/abi.h", r"        [A-Z]\w+ = (\d+),")):
        source = (SUPPORT / path).read_text(encoding="utf-8")
        assert [int(code) for code in re.findall(entry, source)] == list(range(len(expected))), path
