import importlib.util
import json
from pathlib import Path

import pytest

ROOT = Path(__file__).resolve().parents[1]
SPEC = importlib.util.spec_from_file_location("conformance_harness", ROOT / "tools" / "conformance.py")
assert SPEC is not None and SPEC.loader is not None
harness = importlib.util.module_from_spec(SPEC)
SPEC.loader.exec_module(harness)

PROFILE = {"format": 1, "platforms": [{"name": "linux", "runtime": "native", "hosts": ["c", "kotlin"]}], "excluded_pairs": [], "excluded_cases": [], "categories": [{"name": "scalars", "usages": ["round-trip"], "types": {"int8": ["minimum"], "bool": ["true"]}}]}


def results(inventory: dict, revision: str = "abc") -> list[dict]:
    complete = []

    for item, runtime in sorted(harness.required_results(inventory).items()):
        complete.append({"case": item.case, "usage": item.usage, "consumer": item.consumer, "provider": item.provider, "platform": item.platform, "runtime": runtime, "stage": "executed", "disposition": "passed", "revision": revision, "fixture": "scalars.idl", "abi_profile": "p64", "log": "logs/run.txt"})

    return complete


def test_checked_in_inventory_is_derived_from_the_profile():
    profile = json.loads((ROOT / "conformance/profile.json").read_text(encoding="utf-8"))
    inventory = harness.derive_inventory(profile)
    pairs = {(pair["consumer"], pair["provider"], pair["platform"]) for pair in inventory["pairs"]}

    assert (ROOT / "conformance/inventory.json").read_text(encoding="utf-8") == json.dumps(inventory, indent=2) + "\n"
    assert {"scalars.int64.minimum", "callbacks.callback.one-shot", "streams.stream.backpressure"} <= {case["id"] for case in inventory["cases"]}
    assert {("kotlin", "swift", "macos"), ("swift", "kotlin", "macos"), ("javascript", "cpp", "node")} <= pairs
    assert not any(consumer == provider for consumer, provider, _ in pairs)
    assert ("swift", "kotlin", "linux") not in pairs


def test_complete_evidence_passes_and_records_stages_and_dispositions():
    inventory = harness.derive_inventory(PROFILE)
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
    inventory = harness.derive_inventory(PROFILE)
    evidence = results(inventory)
    change(evidence)

    problems, _ = harness.verify(inventory, evidence, "abc")

    assert any(message in problem for problem in problems)


@pytest.mark.parametrize(
    ("profile", "message"),
    [
        (PROFILE | {"format": 2}, "Unsupported conformance profile format"),
        (PROFILE | {"excluded_pairs": [{"consumer": "c", "provider": "kotlin", "platform": "linux", "reason": ""}]}, "needs a technical reason"),
        (PROFILE | {"excluded_pairs": [{"consumer": "c", "provider": "swift", "platform": "linux", "reason": "No Swift on Linux"}]}, "not in the profile"),
        (PROFILE | {"categories": PROFILE["categories"] * 2}, "Duplicate conformance case identifiers"),
        (PROFILE | {"excluded_cases": [{"case": "scalars.bool.true", "platforms": ["linux"], "reason": ""}]}, "Every excluded case needs a technical reason"),
        (PROFILE | {"excluded_cases": [{"case": "scalars.bool.false", "platforms": ["linux"], "reason": "No bool"}]}, "Excluded case is not in the profile"),
        (PROFILE | {"excluded_cases": [{"case": "scalars.bool.true", "platforms": [], "reason": "No bool"}]}, "Excluded case is not in the profile"),
        (PROFILE | {"excluded_cases": [{"case": "scalars.bool.true", "platforms": ["beos"], "reason": "No bool"}]}, "Excluded case is not in the profile"),
        (PROFILE | {"excluded_cases": [{"case": "scalars.bool.true", "platforms": ["linux"], "providers": ["swift"], "reason": "No bool"}]}, "Excluded case is not in the profile"),
    ],
)
def test_invalid_profiles_are_rejected(profile, message):
    with pytest.raises(ValueError, match=message):
        harness.derive_inventory(profile)


def test_excluded_pairs_need_a_reason_and_leave_the_inventory():
    profile = PROFILE | {"excluded_pairs": [{"consumer": "c", "provider": "kotlin", "platform": "linux", "reason": "The fixture host cannot load a JVM"}]}
    inventory = harness.derive_inventory(profile)

    assert [(pair["consumer"], pair["provider"]) for pair in inventory["pairs"]] == [("kotlin", "c")]
    assert inventory["excluded_pairs"][0]["reason"] == "The fixture host cannot load a JVM"


@pytest.mark.parametrize(("providers", "remaining"), [({}, set()), ({"providers": ["c"]}, {"kotlin"})])
def test_excluded_cases_leave_the_required_results_of_their_platform_and_providers(providers, remaining):
    platforms = [*PROFILE["platforms"], {"name": "macos", "runtime": "native", "hosts": ["c", "kotlin"]}]
    exclusion = {"case": "scalars.bool.true", "platforms": ["linux"], "reason": "The fixture platform has no bool"} | providers
    required = harness.required_results(harness.derive_inventory(PROFILE | {"platforms": platforms, "excluded_cases": [exclusion]}))

    assert {item.provider for item in required if item.case == "scalars.bool.true" and item.platform == "linux"} == remaining
    assert {item.provider for item in required if item.case == "scalars.bool.true" and item.platform == "macos"} == {"c", "kotlin"}
    assert {item.provider for item in required if item.case == "scalars.int8.minimum"} == {"c", "kotlin"}


def test_command_line_checks_the_inventory_and_verifies_result_files(tmp_path, capsys):
    profile = tmp_path / "profile.json"
    inventory = tmp_path / "inventory.json"
    evidence = tmp_path / "results.json"
    profile.write_text(json.dumps(PROFILE), encoding="utf-8")

    assert harness.main(["inventory", "--profile", str(profile), "--output", str(inventory), "--check"]) == 1
    assert harness.main(["inventory", "--profile", str(profile), "--output", str(inventory)]) == 0
    assert harness.main(["inventory", "--profile", str(profile), "--output", str(inventory), "--check"]) == 0

    complete = results(harness.derive_inventory(PROFILE))
    evidence.write_text(json.dumps(complete), encoding="utf-8")
    assert harness.main(["verify", "--inventory", str(inventory), "--revision", "abc", str(evidence)]) == 0
    assert "Conformance passed." in capsys.readouterr().out

    evidence.write_text(json.dumps(complete[1:]), encoding="utf-8")
    assert harness.main(["verify", "--inventory", str(inventory), "--revision", "abc", str(evidence)]) == 1
    assert "Conformance failed with 1 problems." in capsys.readouterr().out


def test_scope_requires_only_the_selected_part_and_rejects_the_rest():
    inventory = harness.derive_inventory(PROFILE | {"platforms": [{"name": "linux", "runtime": "native", "hosts": ["c", "java", "kotlin"]}]})
    evidence = results(inventory)
    scope = harness.Scope(hosts=frozenset({"c", "kotlin"}))
    selected = [result for result in evidence if "java" not in (result["consumer"], result["provider"])]

    assert harness.verify(inventory, selected, "abc", scope)[0] == []
    assert any("missing result" in problem for problem in harness.verify(inventory, selected[1:], "abc", scope)[0])
    assert any("not in the inventory" in problem for problem in harness.verify(inventory, evidence, "abc", scope)[0])


def test_scope_selects_one_type_of_a_category():
    required = harness.required_results(harness.derive_inventory(PROFILE))

    assert {item.case for item in harness.Scope(categories=frozenset({"scalars.bool"})).select(required)} == {"scalars.bool.true"}


@pytest.mark.parametrize("scope", [{"categories": frozenset({"scalar"})}, {"categories": frozenset({"scalars.text"})}, {"hosts": frozenset({"cobol"})}, {"platforms": frozenset({"beos"})}])
def test_scope_with_an_unknown_name_never_selects_nothing(scope):
    with pytest.raises(ValueError, match="Unknown"):
        harness.verify(harness.derive_inventory(PROFILE), [], "abc", harness.Scope(**scope))


def test_collected_cases_of_a_run_verify_as_executed_results(tmp_path, capsys):
    inventory = harness.derive_inventory(PROFILE)
    inventory_path = tmp_path / "inventory.json"
    inventory_path.write_text(harness.render(inventory), encoding="utf-8")
    passed = tmp_path / "passed.txt"
    passed.write_text("".join(f"{item.case} {item.usage} {item.consumer} {item.provider}\n" for item in harness.required_results(inventory)), encoding="utf-8")
    output = tmp_path / "results.json"

    assert harness.main(["collect", "--inventory", str(inventory_path), "--platform", "linux", "--revision", "abc", "--fixture", "pairs.idl", "--abi-profile", "p64", "--output", str(output), str(passed)]) == 0
    assert harness.main(["verify", "--inventory", str(inventory_path), "--revision", "abc", "--category", "scalars", str(output)]) == 0
    assert "This scope requires 4 of the 4 results of the inventory." in capsys.readouterr().out

    with pytest.raises(ValueError, match="Unknown platform: beos"):
        harness.collect(inventory, [], "beos", "abc", "pairs.idl", "p64", "passed.txt")
