"""Record the evidence of one CI job: revision, runner, evidence kinds, toolchains, sanitizers, conformance cases, copy counts, generated manifests and test reports."""

import argparse
import hashlib
import json
import os
import platform
import re
import shlex
import subprocess
from pathlib import Path

KINDS = ("host", "build-only", "simulator", "emulator", "browser", "device")
# CMake keeps the flags a build was configured with, so the sanitizers come from the build itself and not from the workflow text.
SANITIZER_FLAGS = re.compile(r"^CMAKE_(?:C|CXX)_FLAGS:\w+=.*?-fsanitize=([\w,-]+)", re.MULTILINE)
# A pair passes this case only when a shared buffer reaches the other language with no copy and an explicit copy makes exactly one.
COPY_COUNT_CASE = "buffers.data-ref.copy-count"
COPY_COUNTS = {"shared": 0, "explicit": 1}
# A project keeps its manifest beside its YAML, and a bundle written with --output keeps it below build.
MANIFEST_FOLDERS = ("build", "conformance", "examples")


class EvidenceRecorder:
    def __init__(self, root: Path, kinds: tuple[str, ...], tools: dict[str, str]) -> None:
        self.root = root
        self.kinds = kinds
        self.tools = tools

    def record(self, output: Path) -> Path:
        results = self.passed_results()
        document = {
            "revision": self.revision(),
            "workflow": os.environ.get("GITHUB_WORKFLOW", "local"),
            "job": os.environ.get("GITHUB_JOB", "local"),
            "runner": {"os": os.environ.get("RUNNER_OS", platform.system()), "arch": os.environ.get("RUNNER_ARCH", platform.machine())},
            "kinds": list(self.kinds),
            "toolchains": {name: self.version(command) for name, command in sorted(self.tools.items())},
            "sanitizers": self.sanitizers(),
            "cases": sorted({result["case"] for result in results}),
            "copy_counts": [{"platform": result["platform"], "consumer": result["consumer"], "provider": result["provider"], **COPY_COUNTS} for result in results if result["case"] == COPY_COUNT_CASE],
            "manifests": self.manifests(),
            "reports": self.reports(),
        }

        output.mkdir(parents=True, exist_ok=True)
        path = output / "evidence.json"
        path.write_text(json.dumps(document, indent=2, sort_keys=True) + "\n", encoding="utf-8")
        return path

    def revision(self) -> str:
        sha = os.environ.get("GITHUB_SHA")

        if sha:
            return sha

        completed = subprocess.run(["git", "rev-parse", "HEAD"], cwd=self.root, capture_output=True, text=True, check=True, timeout=30)
        return completed.stdout.strip()

    def version(self, command: str) -> str:
        try:
            completed = subprocess.run(shlex.split(command), cwd=self.root, capture_output=True, text=True, check=False, timeout=60)
        except (OSError, subprocess.TimeoutExpired) as error:
            return f"unavailable: {error}"

        lines = (completed.stdout or completed.stderr).strip().splitlines()
        first = lines[0] if lines else ""

        if completed.returncode != 0:
            return f"failed with exit {completed.returncode}: {first}"

        return first

    def sanitizers(self) -> list[str]:
        build = self.root / "build"
        caches = sorted(build.rglob("CMakeCache.txt")) if build.is_dir() else []
        flags = [found for path in caches for found in SANITIZER_FLAGS.findall(path.read_text(encoding="utf-8", errors="replace"))]
        return sorted({name for names in flags for name in names.split(",")})

    # The results tools/conformance.py collected from the programs this job ran.
    def passed_results(self) -> list[dict[str, str]]:
        paths = sorted((self.root / "build/results").glob("*.json"))
        results = [result for path in paths for result in json.loads(path.read_text(encoding="utf-8"))]
        return [result for result in results if result["disposition"] == "passed"]

    def manifests(self) -> list[dict[str, str]]:
        paths = sorted(path for folder in MANIFEST_FOLDERS for path in (self.root / folder).rglob("polyglue-manifest.json"))
        return [{"path": path.relative_to(self.root).as_posix(), "sha256": hashlib.sha256(path.read_bytes()).hexdigest()} for path in paths if path.is_file()]

    def reports(self) -> list[str]:
        build = self.root / "build"
        paths = sorted(build.rglob("junit*.xml")) if build.is_dir() else []
        return [path.relative_to(self.root).as_posix() for path in paths if path.is_file()]


def parse_tool(value: str) -> tuple[str, str]:
    name, separator, command = value.partition("=")

    if not separator or not name or not command:
        raise argparse.ArgumentTypeError(f"expected NAME=COMMAND, got {value!r}")

    return name, command


def main() -> None:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--kind", action="append", choices=KINDS, required=True, help="Evidence kind of this job. Repeat for a job that produces several kinds.")
    parser.add_argument("--tool", action="append", type=parse_tool, default=[], help="Toolchain version probe as NAME=COMMAND.")
    parser.add_argument("--output", type=Path, default=Path("build/evidence"))
    arguments = parser.parse_args()

    recorder = EvidenceRecorder(Path.cwd(), tuple(dict.fromkeys(arguments.kind)), dict(arguments.tool))
    path = recorder.record(arguments.output)
    print(path)


if __name__ == "__main__":
    main()
