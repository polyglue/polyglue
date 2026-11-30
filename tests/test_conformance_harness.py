import importlib.util
import json
from pathlib import Path

import pytest

_ROOT = Path(__file__).resolve().parents[1]
_SPEC = importlib.util.spec_from_file_location("conformance_harness", _ROOT / "tools" / "conformance.py")
assert _SPEC is not None and _SPEC.loader is not None
harness = importlib.util.module_from_spec(_SPEC)
_SPEC.loader.exec_module(harness)

_PROFILE = {"format": 1, "platforms": [{"name": "linux", "runtime": "native", "hosts": ["c", "kotlin"]}], "excluded_pairs": [], "categories": [{"name": "scalars", "usages": ["round-trip"], "types": {"int8": ["minimum"], "bool": ["true"]}}]}


def results(inventory: dict, revision: str = "abc") -> list[dict]:
    complete = []

    for item, runtime in sorted(harness.required_results(inventory).items()):
        complete.append({"case": item.case, "usage": item.usage, "consumer": item.consumer, "provider": item.provider, "platform": item.platform, "runtime": runtime, "stage": "executed", "disposition": "passed", "revision": revision, "fixture": "scalars.idl", "abi_profile": "p64", "log": "logs/run.txt"})

    return complete


def test_checked_in_inventory_is_derived_from_the_profile():
    profile = json.loads((_ROOT / "conformance/profile.json").read_text(encoding="utf-8"))
    inventory = harness.derive_inventory(profile)
    pairs = {(pair["consumer"], pair["provider"], pair["platform"]) for pair in inventory["pairs"]}

    assert (_ROOT / "conformance/inventory.json").read_text(encoding="utf-8") == json.dumps(inventory, indent=2) + "\n"
    assert {"scalars.int64.minimum", "callbacks.callback.one-shot", "streams.stream.backpressure"} <= {case["id"] for case in inventory["cases"]}
    assert {("kotlin", "swift", "macos"), ("swift", "kotlin", "macos"), ("javascript", "cpp", "node")} <= pairs
    assert not any(consumer == provider for consumer, provider, _ in pairs)
    assert ("swift", "kotlin", "linux") not in pairs


def test_complete_evidence_passes_and_records_stages_and_dispositions():
    inventory = harness.derive_inventory(_PROFILE)
    evidence = results(inventory)
    evidence[0] |= {"stage": "compiled", "disposition": "unsupported", "reason": "The host has no 8-bit integer type"}

    problems, summary = harness.verify(inventory, evidence, "abc")

    assert not problems
    assert summary == {("executed", "passed"): 3, ("compiled", "unsupported"): 1}


@pytest.mark.parametrize(
    ("change", "message"),
    [
        (lambda evidence: evidence.pop(), "missing result"),
        (lambda evidence: evidence.append(dict(evidence[0])), "duplicate result"),
        (lambda evidence: evidence[0].update(stage="skipped"), "skipped or unknown stage"),
        (lambda evidence: evidence[0].update(disposition="skipped"), "skipped or unknown stage"),
        (lambda evidence: evidence[0].update(revision="old"), "belongs to revision old"),
        (lambda evidence: evidence[0].update(runtime="emulator"), "does not match native"),
        (lambda evidence: evidence[0].update(stage="compiled"), "passed without execution"),
        (lambda evidence: evidence[0].update(disposition="unsupported"), "without a technical reason"),
        (lambda evidence: evidence[0].update(disposition="failed"), ": failed"),
        (lambda evidence: evidence[0].update(disposition="blocked"), ": blocked"),
        (lambda evidence: evidence[0].update(case="scalars.int8.maximum"), "not in the inventory"),
        (lambda evidence: evidence[0].pop("log"), "missing keys ['log']"),
        (lambda evidence: evidence[0].update(note="extra"), "unknown keys ['note']"),
    ],
)
def test_incomplete_or_invalid_evidence_fails(change, message):
    inventory = harness.derive_inventory(_PROFILE)
    evidence = results(inventory)
    change(evidence)

    problems, _ = harness.verify(inventory, evidence, "abc")

    assert any(message in problem for problem in problems)


@pytest.mark.parametrize(
    ("profile", "message"),
    [
        (_PROFILE | {"format": 2}, "Unsupported conformance profile format"),
        (_PROFILE | {"excluded_pairs": [{"consumer": "c", "provider": "kotlin", "platform": "linux", "reason": ""}]}, "needs a technical reason"),
        (_PROFILE | {"excluded_pairs": [{"consumer": "c", "provider": "swift", "platform": "linux", "reason": "No Swift on Linux"}]}, "not in the profile"),
        (_PROFILE | {"categories": _PROFILE["categories"] * 2}, "Duplicate conformance case identifiers"),
    ],
)
def test_invalid_profiles_are_rejected(profile, message):
    with pytest.raises(ValueError, match=message):
        harness.derive_inventory(profile)


def test_excluded_pairs_need_a_reason_and_leave_the_inventory():
    profile = _PROFILE | {"excluded_pairs": [{"consumer": "c", "provider": "kotlin", "platform": "linux", "reason": "The fixture host cannot load a JVM"}]}
    inventory = harness.derive_inventory(profile)

    assert [(pair["consumer"], pair["provider"]) for pair in inventory["pairs"]] == [("kotlin", "c")]
    assert inventory["excluded_pairs"][0]["reason"] == "The fixture host cannot load a JVM"


def test_command_line_checks_the_inventory_and_verifies_result_files(tmp_path, capsys):
    profile = tmp_path / "profile.json"
    inventory = tmp_path / "inventory.json"
    evidence = tmp_path / "results.json"
    profile.write_text(json.dumps(_PROFILE), encoding="utf-8")

    assert harness.main(["inventory", "--profile", str(profile), "--output", str(inventory), "--check"]) == 1
    assert harness.main(["inventory", "--profile", str(profile), "--output", str(inventory)]) == 0
    assert harness.main(["inventory", "--profile", str(profile), "--output", str(inventory), "--check"]) == 0

    complete = results(harness.derive_inventory(_PROFILE))
    evidence.write_text(json.dumps(complete), encoding="utf-8")
    assert harness.main(["verify", "--inventory", str(inventory), "--revision", "abc", str(evidence)]) == 0
    assert "Conformance passed." in capsys.readouterr().out

    evidence.write_text(json.dumps(complete[1:]), encoding="utf-8")
    assert harness.main(["verify", "--inventory", str(inventory), "--revision", "abc", str(evidence)]) == 1
    assert "Conformance failed with 1 problems." in capsys.readouterr().out
