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

    def executable(self, span: SourceSpan) -> str:
        program = self.command[0]
        found = program if Path(program).is_absolute() else shutil.which(program)

        if found is None or not Path(found).is_file() or not os.access(found, os.X_OK):
            raise SemanticError("FORMATTER_MISSING", f"The formatter {program} was not found or is not executable", span)

        return found

    # The executable, its reported version and its arguments are part of the input fingerprint, so a different formatter makes the next generation render again.
    def identity(self, span: SourceSpan) -> dict[str, object]:
        executable = self.executable(span)
        completed = self.run([executable, "--version"], None, span)
        lines = (completed.stdout or completed.stderr).strip().splitlines()
        return {"executable": executable, "version": lines[0] if lines else "", "arguments": list(self.command[1:])}

    def format(self, target: str, files: dict[str, bytes], span: SourceSpan) -> dict[str, bytes]:
        selected = sorted(name for name in files if PurePosixPath(name).suffix in SOURCE_SUFFIXES[target])

        if not selected:
            return files

        executable = self.executable(span)

        with tempfile.TemporaryDirectory(prefix="polyglue-format-") as directory:
            root = Path(directory)

            for name in selected:
                path = root / name
                path.parent.mkdir(parents=True, exist_ok=True)
                path.write_bytes(files[name])

            completed = self.run([executable, *self.command[1:], *selected], root, span)

            if completed.returncode != 0:
                detail = (completed.stderr or completed.stdout).strip().splitlines()
                raise SemanticError("FORMATTER_FAILED", f"The formatter {self.command[0]} exited with {completed.returncode}: {detail[-1] if detail else 'no output'}", span)

            return files | {name: (root / name).read_bytes() for name in selected}

    def run(self, arguments: list[str], directory: Path | None, span: SourceSpan) -> subprocess.CompletedProcess[str]:
        environment = {name: os.environ[name] for name in ENVIRONMENT if name in os.environ}

        try:
            return subprocess.run(arguments, cwd=directory, env=environment, capture_output=True, text=True, timeout=self.timeout, check=False)
        except subprocess.TimeoutExpired as error:
            raise SemanticError("FORMATTER_FAILED", f"The formatter {self.command[0]} did not finish within {self.timeout} seconds", span) from error
        except OSError as error:
            raise SemanticError("FORMATTER_MISSING", f"The formatter {self.command[0]} could not start: {error.strerror}", span) from error
