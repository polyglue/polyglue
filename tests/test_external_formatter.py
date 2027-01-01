import json
import sys
from pathlib import Path

import pytest

from polyglue.compiler import Compiler
from polyglue.external_formatter import ExternalFormatter
from polyglue.semantic_error import SemanticError
from polyglue.source_span import SourceSpan

SOURCE = "record Value { count: uint32; } interface Store { read(): Value; }"

# The formatter marks every file it receives, so a test can see which files it formatted and with which arguments.
FORMATTER = """
import sys
import time
from pathlib import Path

mode = sys.argv[1]
if mode == "fail":
    print("style violation in bindings", file=sys.stderr)
    sys.exit(3)
if mode == "slow":
    time.sleep(5)
if mode == "bytes":
    sys.stderr.buffer.write(b"bad byte \\xff here")
    sys.exit(4)
if mode == "remove":
    Path(sys.argv[2]).unlink()
    sys.exit(0)
if mode == "style":
    folder = Path(sys.argv[2]).resolve().parent
    mode = next((parent / ".style").read_text(encoding="utf-8") for parent in (folder, *folder.parents) if (parent / ".style").is_file())
for name in sys.argv[2:]:
    path = Path(name)
    path.write_text(path.read_text(encoding="utf-8") + f"// formatted {mode}\\n", encoding="utf-8")
"""


def module(path: Path, mode: str, timeout: int = 60) -> Path:
    path.mkdir(exist_ok=True)
    (path / "demo.idl").write_text(SOURCE, encoding="utf-8")
    (path / "format.py").write_text(FORMATTER, encoding="utf-8")
    command = json.dumps([sys.executable, str(path / "format.py"), mode])
    (path / "module.yaml").write_text(f"module: {{name: demo}}\nsources: [demo.idl]\ntargets:\n  cpp:\n    formatter: {{command: {command}, timeout: {timeout}}}\n", encoding="utf-8")
    return path / "module.yaml"


def test_the_formatter_runs_on_staged_sources_only(tmp_path):
    config = module(tmp_path / "project", "tidy")

    Compiler.from_file(config).generate("cpp", tmp_path / "out")

    assert all((tmp_path / f"out/cpp/demo/{name}.hpp").read_text(encoding="utf-8").endswith("// formatted tidy\n") for name in ("Store", "Value"))
    assert "formatted" not in (tmp_path / "out/polyglue-manifest.json").read_text(encoding="utf-8")


# Every target of a module writes the same files, so the formatter of C runs on the C API and the one of C++ on the C++ API and the bridge.
def test_the_files_of_a_language_use_its_own_formatter(tmp_path):
    config = module(tmp_path / "project", "tidy")
    Compiler.from_file(config).generate("c", tmp_path / "out")
    assert "formatted" not in (tmp_path / "out/c/demo/store.h").read_text(encoding="utf-8")

    command = json.dumps([sys.executable, str(tmp_path / "project/format.py"), "plain"])
    config.write_text(config.read_text(encoding="utf-8") + f"  c:\n    formatter: {{command: {command}}}\n", encoding="utf-8")
    Compiler.from_file(config).generate("c", tmp_path / "out")

    assert (tmp_path / "out/c/demo/store.h").read_text(encoding="utf-8").endswith("// formatted plain\n")
    assert all((tmp_path / "out" / name).read_text(encoding="utf-8").endswith("// formatted tidy\n") for name in ("cpp/demo/Store.hpp", "bridge/common/demo/Store.cpp"))


# A source that no formatter receives would keep a style of its own.
@pytest.mark.parametrize("target", ["c", "objc", "java", "python", "csharp", "swift"])
def test_every_cpp_and_c_source_reaches_a_formatter(tmp_path, target):
    config = module(tmp_path / "project", "tidy")
    command = json.dumps([sys.executable, str(tmp_path / "project/format.py"), "tidy"])
    source = SOURCE + '@swift.implementation("App.SwiftClock")\ninterface Clock { now(): int32; }\n'
    (tmp_path / "project/demo.idl").write_text(source, encoding="utf-8")
    config.write_text(config.read_text(encoding="utf-8") + f"  c:\n    formatter: {{command: {command}}}\n  objc:\n    formatter: {{command: {command}}}\n", encoding="utf-8")
    Compiler.from_file(config).generate(target, tmp_path / "out")
    sources = [path for path in (tmp_path / "out").rglob("*") if path.suffix in {".c", ".cpp", ".h", ".hpp", ".mm"}]

    assert sources and not [path for path in sources if "formatted tidy" not in path.read_text(encoding="utf-8")]


def test_the_formatter_identity_is_part_of_the_fingerprint(tmp_path):
    config = module(tmp_path / "project", "tidy")
    Compiler.from_file(config).generate("cpp", tmp_path / "out")
    first = json.loads((tmp_path / "out/polyglue-manifest.json").read_text(encoding="utf-8"))["bundles"]["demo"]["cpp"]["input_fingerprint"]

    Compiler.from_file(config).generate("cpp", tmp_path / "out")
    again = json.loads((tmp_path / "out/polyglue-manifest.json").read_text(encoding="utf-8"))["bundles"]["demo"]["cpp"]["input_fingerprint"]
    config = module(tmp_path / "project", "neat")
    Compiler.from_file(config).generate("cpp", tmp_path / "out")
    changed = json.loads((tmp_path / "out/polyglue-manifest.json").read_text(encoding="utf-8"))["bundles"]["demo"]["cpp"]["input_fingerprint"]

    assert again == first
    assert changed != first
    assert (tmp_path / "out/cpp/demo/Store.hpp").read_text(encoding="utf-8").endswith("// formatted neat\n")


@pytest.mark.parametrize(
    ("mode", "timeout", "code", "message"),
    [("fail", 60, "FORMATTER_FAILED", "exited with 3: style violation in bindings"), ("slow", 1, "FORMATTER_FAILED", "did not finish within 1 seconds"), ("bytes", 60, "FORMATTER_FAILED", "exited with 4: bad byte"), ("remove", 60, "FORMATTER_FAILED", "removed bridge/common/demo/")],
)
def test_a_failing_or_slow_formatter_publishes_nothing(tmp_path, mode, timeout, code, message):
    config = module(tmp_path / "project", mode, timeout)

    with pytest.raises(SemanticError) as raised:
        Compiler.from_file(config).generate("cpp", tmp_path / "out")

    assert raised.value.code == code
    assert message in str(raised.value)
    assert not (tmp_path / "out").exists()


def test_a_missing_formatter_fails_before_rendering(tmp_path):
    config = module(tmp_path / "project", "tidy")
    config.write_text(config.read_text(encoding="utf-8").replace(json.dumps(sys.executable), json.dumps(str(tmp_path / "missing-formatter"))), encoding="utf-8")

    with pytest.raises(SemanticError) as raised:
        Compiler.from_file(config).generate("cpp", tmp_path / "out")

    assert raised.value.code == "FORMATTER_MISSING"
    assert not (tmp_path / "out").exists()


@pytest.mark.parametrize(
    ("formatter", "message"),
    [("{command: []}", "command must be a nonempty list of nonempty strings"), ("{command: 'clang-format -i'}", "command must be a nonempty list"), ("{command: [clang-format], timeout: 0}", "timeout must be an integer number of seconds from 1 to 600"), ("{command: [clang-format], shell: true}", "shell")],
)
def test_formatter_settings_are_validated(tmp_path, formatter, message):
    path = tmp_path / "project"
    path.mkdir()
    (path / "demo.idl").write_text(SOURCE, encoding="utf-8")
    (path / "module.yaml").write_text(f"module: {{name: demo}}\nsources: [demo.idl]\ntargets:\n  cpp:\n    formatter: {formatter}\n", encoding="utf-8")

    with pytest.raises(SemanticError) as raised:
        Compiler.from_file(path / "module.yaml").generate("cpp", tmp_path / "out")

    assert message in str(raised.value)


def test_a_formatter_that_cannot_start_or_has_no_sources_is_handled(tmp_path):
    broken = tmp_path / "broken-formatter"
    broken.write_bytes(b"\x00\x01 not a program")
    broken.chmod(0o755)
    span = SourceSpan("module.yaml", 1, 1, 1, 1, 0, 0)
    formatter = ExternalFormatter((str(broken),), 5, tmp_path)

    assert formatter.format("cpp", {"module.modulemap": b"{}"}, span) == {"module.modulemap": b"{}"}

    with pytest.raises(SemanticError) as raised:
        formatter.format("cpp", {"demo.hpp": b"int x;\n"}, span)

    assert raised.value.code == "FORMATTER_MISSING"
    assert "could not start" in str(raised.value)

    missing = ExternalFormatter((sys.executable,), 5, tmp_path / "missing")

    with pytest.raises(SemanticError) as raised:
        missing.format("cpp", {"demo.hpp": b"int x;\n"}, span)

    assert raised.value.code == "OUTPUT_WRITE"


def test_a_formatter_of_the_module_reads_the_style_beside_the_module(tmp_path, monkeypatch):
    config = module(tmp_path / "project", "style")
    script = tmp_path / "project/tools/format"
    script.parent.mkdir()
    script.write_text(f'#!/bin/sh\nexec {sys.executable} "{tmp_path / "project/format.py"}" "$@"\n', encoding="utf-8")
    script.chmod(0o755)
    config.write_text("module: {name: demo}\nsources: [demo.idl]\ntargets:\n  cpp:\n    formatter: {command: [tools/format, style]}\n", encoding="utf-8")
    monkeypatch.chdir(tmp_path)

    for style in ("first", "second"):
        (tmp_path / "project/.style").write_text(style, encoding="utf-8")
        Compiler.from_file(config).generate("cpp", tmp_path / "out")
        assert (tmp_path / "out/cpp/demo/Store.hpp").read_text(encoding="utf-8").endswith(f"// formatted {style}\n")

    assert not list((tmp_path / "project").glob("polyglue-format-*"))
