import re
from pathlib import Path

_SUPPORT = Path(__file__).resolve().parents[1] / "support"


def _defined_statuses() -> list[str]:
    header = (_SUPPORT / "c/include/polyglue/abi.h").read_text(encoding="utf-8")
    block = header[header.index("#define POLYGLUE_OK") : header.index("#define POLYGLUE_STATUS_LAST")]
    values = {int(value): name for name, value in re.findall(r"#define POLYGLUE_([A-Z_]+) (\d+)u", block)}
    last = int(re.search(r"#define POLYGLUE_STATUS_LAST (\d+)u", header).group(1))
    assert sorted(values) == list(range(last + 1))
    return [values[index] for index in range(last + 1)]


def test_every_target_names_the_complete_status_set_in_abi_order():
    expected = _defined_statuses()
    tables = {"status.cpp": ("core/src/status.cpp", r"\{\n(.*?)\n\};"), "Kotlin": ("kotlin/PolyGlueRuntimeError.kt", r"listOf\((.*?)\)"), "Dart": ("dart/runtime/polyglue_error.dart", r"_names = \[(.*?)\];"), "JavaScript": ("wasm/polyglue-error.mjs", r"Object\.freeze\(\[(.*?)\]\)")}

    assert len(expected) == 34
    assert {"NOT_READY", "CLOSED_ATTACHMENT", "WRONG_EXECUTOR", "DEADLINE_EXCEEDED"} <= set(expected)

    for label, (path, pattern) in tables.items():
        source = (_SUPPORT / path).read_text(encoding="utf-8")
        table = re.search(pattern, source, re.DOTALL).group(1)
        assert re.findall(r"[\"']([A-Z_]+)[\"']", table) == expected, label
