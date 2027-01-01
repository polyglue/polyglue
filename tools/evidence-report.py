"""Report the CI evidence of one revision, with every evidence kind, sanitizer, conformance case and copy count apart, and fail when a workflow or a job has no passed result."""

import argparse
import json
import subprocess
import tempfile
from collections import Counter
from dataclasses import dataclass
from pathlib import Path

import yaml

KINDS = ("host", "simulator", "emulator", "browser", "device", "build-only")


@dataclass(frozen=True, slots=True)
class WorkflowEvidence:
    name: str
    state: str
    jobs: int
    records: tuple[dict, ...]

    def problems(self, revision: str) -> list[str]:
        if self.state != "success":
            return [f"{self.name}: {self.state}"]

        problems = [f"{self.name}: the record of job {record['job']} belongs to revision {record['revision']}" for record in self.records if record["revision"] != revision]

        if len(self.records) != self.jobs:
            problems.append(f"{self.name}: {self.jobs} jobs ran and {len(self.records)} recorded evidence")

        return problems


class GitHubRuns:
    """Reads the runs of a revision with the gh command, which holds the credentials."""

    def workflow(self, name: str, revision: str) -> WorkflowEvidence:
        runs = json.loads(self.gh("run", "list", "--workflow", name, "--commit", revision, "--event", "push", "--limit", "1", "--json", "databaseId,status,conclusion"))

        if not runs:
            return WorkflowEvidence(name, "no run", 0, ())

        run = runs[0]
        state = run["conclusion"] if run["status"] == "completed" else run["status"]

        if state != "success":
            return WorkflowEvidence(name, state, 0, ())

        identifier = str(run["databaseId"])
        jobs = json.loads(self.gh("run", "view", identifier, "--json", "jobs"))["jobs"]
        executed = [job for job in jobs if job["conclusion"] != "skipped"]
        return WorkflowEvidence(name, state, len(executed), self.records(identifier))

    def records(self, identifier: str) -> tuple[dict, ...]:
        with tempfile.TemporaryDirectory() as directory:
            self.gh("run", "download", identifier, "--pattern", "evidence-*", "--dir", directory)
            return tuple(json.loads(path.read_text(encoding="utf-8")) for path in sorted(Path(directory).rglob("evidence.json")))

    def gh(self, *arguments: str) -> str:
        return subprocess.run(["gh", *arguments], capture_output=True, text=True, check=True, timeout=300).stdout


def pushed_workflows(directory: Path) -> list[str]:
    names = []

    for path in sorted(directory.glob("*.yml")):
        # YAML 1.1 reads the key on as a boolean, so the base loader keeps every scalar as text.
        document = yaml.load(path.read_text(encoding="utf-8"), Loader=yaml.BaseLoader)

        if "push" in document["on"]:
            names.append(document["name"])

    return names


def render(workflows: list[WorkflowEvidence]) -> str:
    lines = []

    for kind in KINDS:
        rows = [f"  {workflow.name} · {record['job']} · {record['runner']['os']} {record['runner']['arch']}" for workflow in workflows for record in workflow.records if kind in record["kinds"]]
        lines.append(f"{kind}: {len(rows) or 'no evidence'}")
        lines.extend(rows)

    records = [(f"  {workflow.name} · {record['job']}", record) for workflow in workflows for record in workflow.records]
    sanitized = [f"{label} · {', '.join(record['sanitizers'])}" for label, record in records if record["sanitizers"]]
    cases = {case for _, record in records for case in record["cases"]}
    executed = [f"{label} · {record['runner']['os']} · {len(record['cases'])} cases" for label, record in records if record["cases"]]
    counted = Counter((count["platform"], count["shared"], count["explicit"]) for _, record in records for count in record["copy_counts"])
    copies = [f"  {platform} · {pairs} pairs · {shared} copies when shared, {explicit} when copied" for (platform, shared, explicit), pairs in sorted(counted.items())]

    for title, amount, rows in (("sanitizers", len(sanitized), sanitized), ("conformance cases", len(cases), executed), ("copy counts", sum(counted.values()), copies)):
        lines.append(f"{title}: {amount or 'no evidence'}")
        lines.extend(rows)

    return "\n".join(lines)


def main(arguments: list[str] | None = None, runs: GitHubRuns | None = None) -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--revision", required=True, help="Full commit hash.")
    parser.add_argument("--workflows", type=Path, default=Path(".github/workflows"))
    options = parser.parse_args(arguments)

    source = runs or GitHubRuns()
    workflows = [source.workflow(name, options.revision) for name in pushed_workflows(options.workflows)]
    problems = [problem for workflow in workflows for problem in workflow.problems(options.revision)]
    print(render(workflows))

    if problems:
        print("Missing evidence:")
        print("\n".join(f"  {problem}" for problem in problems))
        return 1

    print(f"Every workflow passed on {options.revision}.")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
