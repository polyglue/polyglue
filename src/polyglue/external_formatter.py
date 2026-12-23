import os
import shutil
import subprocess
import tempfile
from dataclasses import dataclass
from pathlib import Path, PurePosixPath

from polyglue.semantic_error import SemanticError
from polyglue.source_span import SourceSpan

# The generated sources a formatter for each target receives. Support files, manifests and data files are never passed to it.
SOURCE_SUFFIXES = {
    "c": (".c", ".h"),
    "cpp": (".cpp", ".h", ".hpp"),
    "objc": (".h", ".m", ".mm"),
    "swift": (".swift",),
    "java": (".java",),
    "kotlin": (".kt",),
    "dart": (".dart",),
    "flutter": (".dart",),
    "wasm": (".js", ".mjs", ".mts", ".ts"),
    "javascript": (".mjs", ".mts"),
    "typescript": (".mjs", ".mts"),
    "python": (".py",),
    "csharp": (".cs",),
}

# Only these variables reach the formatter, so the rest of the caller's environment cannot change its output.
ENVIRONMENT = ("HOME", "LANG", "LC_ALL", "PATH", "SYSTEMROOT", "TEMP", "TMP", "TMPDIR")


@dataclass(frozen=True, slots=True)
class ExternalFormatter:
    command: tuple[str, ...]
    timeout: int
    folder: Path

    def executable(self, span: SourceSpan) -> str:
        program = self.command[0]
        # A command with a folder is a file beside the module YAML, like every other path of the configuration.
        found = str(self.folder / program) if os.path.dirname(program) else shutil.which(program)

        if found is None or not Path(found).is_file() or not os.access(found, os.X_OK):
            raise SemanticError("FORMATTER_MISSING", f"The formatter {program} was not found or is not executable", span)

        return found

    # The executable, its reported version and its arguments are part of the input fingerprint, so a different formatter makes the next generation render again.
    def identity(self, span: SourceSpan) -> dict[str, object]:
        executable = self.executable(span)
        completed = self.run([executable, "--version"], span)
        lines = (completed.stdout or completed.stderr).strip().splitlines()
        return {"executable": executable, "version": lines[0] if lines else "", "arguments": list(self.command[1:])}

    def format(self, target: str, files: dict[str, bytes], span: SourceSpan) -> dict[str, bytes]:
        selected = sorted(name for name in files if PurePosixPath(name).suffix in SOURCE_SUFFIXES[target])

        if not selected:
            return files

        executable = self.executable(span)

        # The files are staged inside the module folder, so a formatter finds the configuration files it looks for in the folders above a source.
        try:
            staging = tempfile.TemporaryDirectory(prefix="polyglue-format-", dir=self.folder)
        except OSError as error:
            raise SemanticError("OUTPUT_WRITE", f"Could not create a folder for the formatter in {self.folder}: {error.strerror}", span) from error

        with staging as directory:
            root = Path(directory)

            for name in selected:
                path = root / name
                path.parent.mkdir(parents=True, exist_ok=True)
                path.write_bytes(files[name])

            completed = self.run([executable, *self.command[1:], *(f"{root.name}/{name}" for name in selected)], span)

            if completed.returncode != 0:
                detail = (completed.stderr or completed.stdout).strip().splitlines()
                raise SemanticError("FORMATTER_FAILED", f"The formatter {self.command[0]} exited with {completed.returncode}: {detail[-1] if detail else 'no output'}", span)

            missing = next((name for name in selected if not (root / name).is_file()), None)

            if missing is not None:
                raise SemanticError("FORMATTER_FAILED", f"The formatter {self.command[0]} removed {missing}", span)

            return files | {name: (root / name).read_bytes() for name in selected}

    def run(self, arguments: list[str], span: SourceSpan) -> subprocess.CompletedProcess[str]:
        environment = {name: os.environ[name] for name in ENVIRONMENT if name in os.environ}

        try:
            return subprocess.run(arguments, cwd=self.folder, env=environment, capture_output=True, encoding="utf-8", errors="replace", timeout=self.timeout, check=False)
        except subprocess.TimeoutExpired as error:
            raise SemanticError("FORMATTER_FAILED", f"The formatter {self.command[0]} did not finish within {self.timeout} seconds", span) from error
        except OSError as error:
            raise SemanticError("FORMATTER_MISSING", f"The formatter {self.command[0]} could not start: {error.strerror}", span) from error
