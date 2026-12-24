import importlib.util
import json
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
SPEC = importlib.util.spec_from_file_location("evidence_report", ROOT / "tools" / "evidence-report.py")
assert SPEC is not None and SPEC.loader is not None
report = importlib.util.module_from_spec(SPEC)
SPEC.loader.exec_module(report)


def record(job, kinds, revision="abc123", **results):
    return {"revision": revision, "job": job, "kinds": kinds, "runner": {"os": "Linux", "arch": "X64"}, "sanitizers": [], "cases": [], "copy_counts": [], **results}


class RecordedRuns(report.GitHubRuns):
    """Answers the gh commands of one revision from recorded values."""

    def __init__(self, runs, jobs=(), records=()):
        self.runs = runs
        self.jobs = jobs
        self.recorded = records

    def gh(self, *arguments):
        if arguments[1] == "list":
            assert arguments[arguments.index("--commit") + 1] == "abc123"
            return json.dumps(self.runs.get(arguments[arguments.index("--workflow") + 1], []))

        if arguments[1] == "view":
            return json.dumps({"jobs": self.jobs})

        for index, document in enumerate(self.recorded):
            path = Path(arguments[arguments.index("--dir") + 1]) / f"evidence-{index}" / "build/evidence/evidence.json"
            path.parent.mkdir(parents=True)
            path.write_text(json.dumps(document), encoding="utf-8")

        return ""


def workflows(tmp_path, *names):
    for name in names:
        (tmp_path / f"{name.lower()}.yml").write_text(f"name: {name}\non:\n  push:\n    branches: [main]\n", encoding="utf-8")

    (tmp_path / "manual.yml").write_text("name: Manual\non:\n  workflow_dispatch:\n", encoding="utf-8")
    return ["--revision", "abc123", "--workflows", str(tmp_path)]


def passed_run():
    return [{"databaseId": 7, "status": "completed", "conclusion": "success"}]


def test_report_lists_each_kind_apart_and_passes_with_every_record(tmp_path, capsys):
    jobs = [{"conclusion": "success"}, {"conclusion": "success"}, {"conclusion": "skipped"}]
    runs = RecordedRuns({"WASM": passed_run()}, jobs, [record("android", ["emulator"]), record("test", ["host", "browser"])])

    assert report.main(workflows(tmp_path, "WASM"), runs) == 0

    output = capsys.readouterr().out
    assert "host: 1\n  WASM · test · Linux X64\n" in output
    assert "emulator: 1\n  WASM · android · Linux X64\n" in output
    assert "browser: 1\n  WASM · test · Linux X64\n" in output
    assert "device: no evidence\n" in output
    assert "sanitizers: no evidence\nconformance cases: no evidence\ncopy counts: no evidence\n" in output
    assert "Every workflow passed on abc123." in output


def test_report_prints_the_sanitizers_cases_and_copy_counts_of_every_job(tmp_path, capsys):
    count = {"platform": "linux", "consumer": "swift", "provider": "cpp", "shared": 0, "explicit": 1}
    records = [record("pairs", ["host"], cases=["a.b.c", "a.b.d"], copy_counts=[count, {**count, "consumer": "c"}]), record("sanitizers", ["host"], sanitizers=["address", "undefined"], cases=["a.b.c"])]
    runs = RecordedRuns({"Interop": passed_run()}, [{"conclusion": "success"}] * 2, records)

    assert report.main(workflows(tmp_path, "Interop"), runs) == 0

    output = capsys.readouterr().out
    assert "sanitizers: 1\n  Interop · sanitizers · address, undefined\n" in output
    assert "conformance cases: 2\n  Interop · pairs · Linux · 2 cases\n  Interop · sanitizers · Linux · 1 cases\n" in output
    assert "copy counts: 2\n  linux · 2 pairs · 0 copies when shared, 1 when copied\n" in output


def test_report_fails_without_a_passed_run_of_every_pushed_workflow(tmp_path, capsys):
    runs = RecordedRuns({"Apple": [{"databaseId": 1, "status": "completed", "conclusion": "cancelled"}], "CXX": [{"databaseId": 2, "status": "queued", "conclusion": ""}]})

    assert report.main(workflows(tmp_path, "Apple", "CXX", "Dart"), runs) == 1

    output = capsys.readouterr().out
    assert output.endswith("Missing evidence:\n  Apple: cancelled\n  CXX: queued\n  Dart: no run\n")


def test_report_fails_for_a_missing_record_and_another_revision(tmp_path, capsys):
    runs = RecordedRuns({"Java": passed_run()}, [{"conclusion": "success"}, {"conclusion": "success"}], [record("desktop", ["host"], "def456")])

    assert report.main(workflows(tmp_path, "Java"), runs) == 1

    output = capsys.readouterr().out
    assert "  Java: the record of job desktop belongs to revision def456\n" in output
    assert "  Java: 2 jobs ran and 1 recorded evidence\n" in output
