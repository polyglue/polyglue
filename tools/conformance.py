import argparse
import json
from collections import Counter
from collections.abc import Iterable
from dataclasses import dataclass
from pathlib import Path

STAGES = ("planned", "implemented", "compiled", "executed")
DISPOSITIONS = ("passed", "failed", "blocked", "unsupported")
RESULT_KEYS = {"case", "usage", "consumer", "provider", "platform", "runtime", "stage", "disposition", "revision", "fixture", "abi_profile", "log", "reason"}
REQUIRED_RESULT_KEYS = RESULT_KEYS - {"reason"}


@dataclass(frozen=True, slots=True, order=True)
class RequiredResult:
    case: str
    usage: str
    consumer: str
    provider: str
    platform: str


@dataclass(frozen=True, slots=True)
class ExcludedCase:
    """A case that cannot exist on some platforms, for every provider or only for the named ones."""

    case: str
    platforms: tuple[str, ...]
    providers: tuple[str, ...]
    reason: str

    @classmethod
    def read(cls, item: dict) -> "ExcludedCase":
        return cls(item["case"], tuple(item["platforms"]), tuple(item.get("providers", ())), item["reason"])

    def matches(self, case: str, provider: str, platform: str) -> bool:
        return case == self.case and platform in self.platforms and (not self.providers or provider in self.providers)

    def reject_unknown(self, cases: set[str], hosts: dict[str, list[str]]) -> None:
        known_providers = all(provider in hosts.get(platform, []) for provider in self.providers for platform in self.platforms)

        if self.case not in cases or not self.platforms or not set(self.platforms) <= hosts.keys() or not known_providers:
            raise ValueError(f"Excluded case is not in the profile: {self}")

        if not self.reason:
            raise ValueError("Every excluded case needs a technical reason")


def derive_inventory(profile: dict) -> dict:
    if profile.get("format") != 1:
        raise ValueError("Unsupported conformance profile format")

    excluded = {(item["consumer"], item["provider"], item["platform"]): item["reason"] for item in profile["excluded_pairs"]}

    if any(not reason for reason in excluded.values()):
        raise ValueError("Every excluded pair needs a technical reason")

    cases = []

    for category in profile["categories"]:
        for type_name, values in category["types"].items():
            cases.extend({"id": f"{category['name']}.{type_name}.{value}", "usages": sorted(category["usages"])} for value in values)

    pairs = []

    for platform in profile["platforms"]:
        hosts = platform["hosts"]

        for consumer in hosts:
            for provider in hosts:
                if consumer != provider and (consumer, provider, platform["name"]) not in excluded:
                    pairs.append({"consumer": consumer, "provider": provider, "platform": platform["name"], "runtime": platform["runtime"]})

    unused = set(excluded) - {(pair["consumer"], pair["provider"], pair["platform"]) for pair in all_pairs(profile)}

    if unused:
        raise ValueError(f"Excluded pairs are not in the profile: {sorted(unused)}")

    identifiers = [case["id"] for case in cases]

    if len(set(identifiers)) != len(identifiers):
        raise ValueError("Duplicate conformance case identifiers")

    hosts = {platform["name"]: platform["hosts"] for platform in profile["platforms"]}

    for item in profile["excluded_cases"]:
        ExcludedCase.read(item).reject_unknown(set(identifiers), hosts)

    exclusions = [{"consumer": consumer, "provider": provider, "platform": platform, "reason": reason} for (consumer, provider, platform), reason in sorted(excluded.items())]
    return {"format": 1, "cases": sorted(cases, key=lambda case: case["id"]), "pairs": sorted(pairs, key=lambda pair: (pair["platform"], pair["consumer"], pair["provider"])), "excluded_pairs": exclusions, "excluded_cases": sorted(profile["excluded_cases"], key=lambda item: item["case"])}


def required_results(inventory: dict) -> dict[RequiredResult, str]:
    required = {}
    excluded = [ExcludedCase.read(item) for item in inventory["excluded_cases"]]

    for case in inventory["cases"]:
        for pair in inventory["pairs"]:
            if any(item.matches(case["id"], pair["provider"], pair["platform"]) for item in excluded):
                continue

            for usage in case["usages"]:
                required[RequiredResult(case["id"], usage, pair["consumer"], pair["provider"], pair["platform"])] = pair["runtime"]

    return required


@dataclass(frozen=True, slots=True)
class Scope:
    """The part of the inventory a run must prove. A category is a name such as named-types or one of its types such as named-types.enum. An empty selection means everything."""

    categories: frozenset[str] = frozenset()
    hosts: frozenset[str] = frozenset()
    platforms: frozenset[str] = frozenset()

    def select(self, required: dict[RequiredResult, str]) -> dict[RequiredResult, str]:
        self.reject_unknown("category", self.categories, {name for item in required for name in self.categories_of(item)})
        self.reject_unknown("host", self.hosts, {host for item in required for host in (item.consumer, item.provider)})
        self.reject_unknown("platform", self.platforms, {item.platform for item in required})
        return {item: runtime for item, runtime in required.items() if self.includes(item)}

    def includes(self, item: RequiredResult) -> bool:
        in_category = not self.categories or not self.categories.isdisjoint(self.categories_of(item))
        in_hosts = not self.hosts or {item.consumer, item.provider} <= self.hosts
        in_platform = not self.platforms or item.platform in self.platforms
        return in_category and in_hosts and in_platform

    @staticmethod
    def categories_of(item: RequiredResult) -> tuple[str, str]:
        category, type_name, _ = item.case.split(".")
        return category, f"{category}.{type_name}"

    @staticmethod
    def reject_unknown(label: str, selected: frozenset[str], known: set[str]) -> None:
        unknown = sorted(selected - known)

        if unknown:
            raise ValueError(f"Unknown {label} in the scope: {unknown}")


def collect(inventory: dict, lines: Iterable[str], platform: str, revision: str, fixture: str, abi_profile: str, log: str) -> list[dict]:
    """Turn the passed cases a program wrote, one "case usage consumer provider" line each, into results."""
    runtimes = {pair["platform"]: pair["runtime"] for pair in inventory["pairs"]}

    if platform not in runtimes:
        raise ValueError(f"Unknown platform: {platform}")

    results = []

    for line in lines:
        case, usage, consumer, provider = line.split()
        results.append({"case": case, "usage": usage, "consumer": consumer, "provider": provider, "platform": platform, "runtime": runtimes[platform], "stage": "executed", "disposition": "passed", "revision": revision, "fixture": fixture, "abi_profile": abi_profile, "log": log})

    return results


def verify(inventory: dict, results: Iterable[dict], revision: str, scope: Scope | None = None) -> tuple[list[str], Counter]:
    required = (scope or Scope()).select(required_results(inventory))
    seen: set[RequiredResult] = set()
    problems = []
    summary: Counter = Counter()

    for index, result in enumerate(results):
        label = f"result {index}"
        missing_keys = sorted(REQUIRED_RESULT_KEYS - result.keys())
        unknown_keys = sorted(result.keys() - RESULT_KEYS)

        if missing_keys or unknown_keys:
            problems.append(f"{label}: missing keys {missing_keys}, unknown keys {unknown_keys}")
            continue

        key = RequiredResult(result["case"], result["usage"], result["consumer"], result["provider"], result["platform"])
        label = f"{key.case} {key.usage} {key.consumer}->{key.provider} on {key.platform}"

        if key not in required:
            problems.append(f"{label}: not in the inventory")
            continue

        if key in seen:
            problems.append(f"{label}: duplicate result")
            continue

        seen.add(key)
        stage = result["stage"]
        disposition = result["disposition"]
        summary[(stage, disposition)] += 1

        if stage not in STAGES or disposition not in DISPOSITIONS:
            problems.append(f"{label}: skipped or unknown stage {stage!r} and disposition {disposition!r}")
        elif result["revision"] != revision:
            problems.append(f"{label}: evidence belongs to revision {result['revision']}")
        elif result["runtime"] != required[key]:
            problems.append(f"{label}: runtime {result['runtime']} does not match {required[key]}")
        elif disposition == "passed" and stage != "executed":
            problems.append(f"{label}: passed without execution at stage {stage}")
        elif disposition == "unsupported" and not result.get("reason"):
            problems.append(f"{label}: unsupported without a technical reason")
        elif disposition in {"failed", "blocked"}:
            problems.append(f"{label}: {disposition}")

    missing = sorted(set(required) - seen)
    problems.extend(f"{item.case} {item.usage} {item.consumer}->{item.provider} on {item.platform}: missing result" for item in missing)
    return problems, summary


def all_pairs(profile: dict) -> Iterable[dict]:
    for platform in profile["platforms"]:
        for consumer in platform["hosts"]:
            for provider in platform["hosts"]:
                if consumer != provider:
                    yield {"consumer": consumer, "provider": provider, "platform": platform["name"]}


def read_json(path: Path) -> dict | list:
    return json.loads(path.read_text(encoding="utf-8"))


def render(inventory: dict) -> str:
    return json.dumps(inventory, indent=2) + "\n"


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser(description="PolyGlue conformance inventory and evidence harness")
    commands = parser.add_subparsers(dest="command", required=True)
    inventory_command = commands.add_parser("inventory", help="Derive the checked-in case inventory from the profile")
    inventory_command.add_argument("--profile", type=Path, default=Path("conformance/profile.json"))
    inventory_command.add_argument("--output", type=Path, default=Path("conformance/inventory.json"))
    inventory_command.add_argument("--check", action="store_true", help="Fail when the checked-in inventory is stale")
    verify_command = commands.add_parser("verify", help="Check results against the inventory for one revision")
    verify_command.add_argument("--inventory", type=Path, default=Path("conformance/inventory.json"))
    verify_command.add_argument("--revision", required=True)
    verify_command.add_argument("results", type=Path, nargs="+", help="JSON files, each holding a list of results")
    verify_command.add_argument("--category", action="append", default=[], help="Require only this category, or one type of it such as named-types.enum. Repeat for more.")
    verify_command.add_argument("--host", action="append", default=[], help="Require only pairs of these hosts. Repeat for more.")
    verify_command.add_argument("--platform", action="append", default=[], help="Require only this platform. Repeat for more.")
    collect_command = commands.add_parser("collect", help="Turn the passed cases of one run into results")
    collect_command.add_argument("--inventory", type=Path, default=Path("conformance/inventory.json"))
    collect_command.add_argument("--platform", required=True)
    collect_command.add_argument("--revision", required=True)
    collect_command.add_argument("--fixture", required=True, help="The IDL that defines the operations of the run.")
    collect_command.add_argument("--abi-profile", required=True, help="Pointer width and byte order, such as 64-bit-little-endian.")
    collect_command.add_argument("--output", type=Path, required=True)
    collect_command.add_argument("passed", type=Path, help="File with one passed case per line")
    options = parser.parse_args(argv)

    if options.command == "inventory":
        expected = render(derive_inventory(read_json(options.profile)))

        if options.check:
            current = options.output.read_text(encoding="utf-8") if options.output.is_file() else ""

            if current != expected:
                print(f"{options.output} is stale. Run the inventory command.")
                return 1

            print(f"{options.output} is current.")
            return 0

        options.output.write_text(expected, encoding="utf-8")
        print(f"Wrote {options.output}.")
        return 0

    inventory = read_json(options.inventory)

    if options.command == "collect":
        lines = options.passed.read_text(encoding="utf-8").splitlines()
        collected = collect(inventory, lines, options.platform, options.revision, options.fixture, options.abi_profile, options.passed.name)
        options.output.write_text(json.dumps(collected, indent=2) + "\n", encoding="utf-8")
        print(f"Collected {len(collected)} results.")
        return 0

    scope = Scope(frozenset(options.category), frozenset(options.host), frozenset(options.platform))
    results = [result for path in options.results for result in read_json(path)]
    problems, summary = verify(inventory, results, options.revision, scope)
    everything = required_results(inventory)
    print(f"This scope requires {len(scope.select(everything))} of the {len(everything)} results of the inventory.")

    for (stage, disposition), count in sorted(summary.items()):
        print(f"{stage} {disposition}: {count}")

    for problem in problems[:200]:
        print(problem)

    if problems:
        print(f"Conformance failed with {len(problems)} problems.")
        return 1

    print("Conformance passed.")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
