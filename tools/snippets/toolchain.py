import subprocess
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path

from snippets.snippet_error import SnippetError
from snippets.unit import Unit

TIMEOUT = 1200


class Toolchain:
    """Runs compilers and finds the snippets their messages name."""

    @staticmethod
    def run(command: list[str | Path], folder: Path) -> tuple[int, str]:
        try:
            result = subprocess.run([str(part) for part in command], cwd=folder, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, encoding="utf-8", errors="replace", timeout=TIMEOUT, check=False)
        except FileNotFoundError as error:
            raise SnippetError(f"The snippets need {command[0]}, which is not installed") from error
        except subprocess.TimeoutExpired as error:
            raise SnippetError(f"{command[0]} did not finish in {TIMEOUT} seconds") from error

        return result.returncode, result.stdout

    @staticmethod
    def require(command: list[str | Path], folder: Path) -> str:
        code, output = Toolchain.run(command, folder)

        if code != 0:
            raise SnippetError(f"{' '.join(map(str, command))} failed:\n{output}")

        return output

    # Compiles each snippet with its own command, several at once.
    @staticmethod
    def each(commands: list[tuple[Unit, list[str | Path]]], folder: Path) -> dict[str, str]:
        with ThreadPoolExecutor() as pool:
            results = list(pool.map(lambda entry: (entry[0].key(), *Toolchain.run(entry[1], folder)), commands))

        return {key: output for key, code, output in results if code != 0}

    # Compiles many snippets with one command. A failure that names no snippet is a failure of the project itself.
    @staticmethod
    def together(command: list[str | Path], folder: Path, units: list[Unit]) -> dict[str, str]:
        code, output = Toolchain.run(command, folder)
        lines = output.split("\n")
        named = {unit.key(): [number for number, line in enumerate(lines) if f"{unit.key()}." in line or f"{unit.key()}/" in line] for unit in units}
        failures = {key: "\n".join(lines[number] for number in numbers) for key, numbers in named.items() if numbers}

        if code != 0 and not failures:
            raise SnippetError(f"{' '.join(map(str, command))} failed:\n{output}")

        return failures if code != 0 else {}
