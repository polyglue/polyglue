import json
from pathlib import Path


def main() -> None:
    production = {path.as_posix() for path in Path("src/polyglue").rglob("*.py")}
    report = json.loads(Path("coverage.json").read_text(encoding="utf-8"))
    measured = set(report["files"])

    if not production or production != measured:
        raise SystemExit(f"Coverage inventory differs. Missing: {sorted(production - measured)}. Unexpected: {sorted(measured - production)}.")

    if not report["meta"]["branch_coverage"]:
        raise SystemExit("Coverage report has no branch measurement.")

    for path, results in report["files"].items():
        if results["missing_lines"] or results["missing_branches"] or results["excluded_lines"]:
            raise SystemExit(f"Missing or excluded coverage in {path}.")

    totals = report["totals"]
    print(f"Verified {len(production)} production files, {totals['num_statements']} statements and {totals['num_branches']} branches.")


if __name__ == "__main__":
    main()
