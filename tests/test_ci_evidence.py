import argparse
import hashlib
import importlib.util
import json
import sys
from pathlib import Path

import pytest

ROOT = Path(__file__).resolve().parents[1]
SPEC = importlib.util.spec_from_file_location("ci_evidence", ROOT / "tools" / "ci-evidence.py")
assert SPEC is not None and SPEC.loader is not None
evidence = importlib.util.module_from_spec(SPEC)
SPEC.loader.exec_module(evidence)


def test_evidence_records_the_revision_runner_toolchains_manifests_and_reports(tmp_path, monkeypatch):
    manifests = [tmp_path / folder / "polyglue-manifest.json" for folder in ("build/variant", "conformance/pairs", "examples/accounts")]

    for manifest in manifests:
        manifest.parent.mkdir(parents=True)
        manifest.write_text(f'{{"bundles": {{"{manifest.parent.name}": {{}}}}}}\n', encoding="utf-8")

    report = tmp_path / "build/consumer/junit.xml"
    report.parent.mkdir(parents=True)
    report.write_text("<testsuite/>\n", encoding="utf-8")
    cache = tmp_path / "build/consumer/CMakeCache.txt"
    cache.write_text("CMAKE_CXX_FLAGS:STRING=-g -fsanitize=address,undefined -fno-omit-frame-pointer\nCMAKE_C_FLAGS:STRING=-fsanitize=address\nOTHER:STRING=-fsanitize=memory\n", encoding="utf-8")
    results = tmp_path / "build/results/linux.json"
    results.parent.mkdir()
    pair = {"platform": "linux", "consumer": "swift", "provider": "cpp"}
    collected = [{"case": "buffers.data-ref.copy-count", "disposition": "passed", **pair}, {"case": "async.async.error", "disposition": "passed", **pair}, {"case": "async.async.cancellation", "disposition": "failed", **pair}]
    results.write_text(json.dumps(collected), encoding="utf-8")
    monkeypatch.setenv("GITHUB_SHA", "abc123")
    monkeypatch.setenv("GITHUB_WORKFLOW", "CXX")
    monkeypatch.setenv("GITHUB_JOB", "test")
    monkeypatch.setenv("RUNNER_OS", "Linux")
    monkeypatch.setenv("RUNNER_ARCH", "X64")
    tools = {"python": f"{sys.executable} --version", "failing": f"{sys.executable} -c 'import sys; print(\"broken\"); sys.exit(3)'", "missing": "polyglue-missing-tool --version"}

    path = evidence.EvidenceRecorder(tmp_path, ("host", "browser"), tools).record(tmp_path / "build/evidence")
    document = json.loads(path.read_text(encoding="utf-8"))

    assert document["revision"] == "abc123"
    assert (document["workflow"], document["job"], document["runner"]) == ("CXX", "test", {"os": "Linux", "arch": "X64"})
    assert document["kinds"] == ["host", "browser"]
    assert document["toolchains"]["python"].startswith("Python 3.")
    assert document["toolchains"]["failing"] == "failed with exit 3: broken"
    assert document["toolchains"]["missing"].startswith("unavailable: ")
    assert document["manifests"] == [{"path": manifest.relative_to(tmp_path).as_posix(), "sha256": hashlib.sha256(manifest.read_bytes()).hexdigest()} for manifest in manifests]
    assert document["reports"] == ["build/consumer/junit.xml"]
    assert document["sanitizers"] == ["address", "undefined"]
    assert document["cases"] == ["async.async.error", "buffers.data-ref.copy-count"]
    assert document["copy_counts"] == [{**pair, "shared": 0, "explicit": 1}]


def test_evidence_without_ci_variables_reads_the_checkout_revision(tmp_path, monkeypatch):
    monkeypatch.delenv("GITHUB_SHA", raising=False)

    document = json.loads(evidence.EvidenceRecorder(ROOT, ("build-only",), {}).record(tmp_path).read_text(encoding="utf-8"))

    assert len(document["revision"]) == 40
    assert document["kinds"] == ["build-only"]


def test_tool_probes_need_a_name_and_a_command():
    assert evidence.parse_tool("cmake=cmake --version") == ("cmake", "cmake --version")

    for value in ("cmake", "=cmake --version", "cmake="):
        with pytest.raises(argparse.ArgumentTypeError):
            evidence.parse_tool(value)


def test_command_line_deduplicates_kinds_and_writes_the_document(tmp_path, monkeypatch, capsys):
    monkeypatch.chdir(tmp_path)
    monkeypatch.setenv("GITHUB_SHA", "def456")
    monkeypatch.setattr(sys, "argv", ["ci-evidence.py", "--kind", "simulator", "--kind", "simulator", "--kind", "host", "--output", "out"])

    evidence.main()

    document = json.loads((tmp_path / "out/evidence.json").read_text(encoding="utf-8"))
    assert document["kinds"] == ["simulator", "host"]
    assert document["manifests"] == [] and document["reports"] == []
    assert document["sanitizers"] == [] and document["cases"] == [] and document["copy_counts"] == []
    assert capsys.readouterr().out.strip() == "out/evidence.json"
