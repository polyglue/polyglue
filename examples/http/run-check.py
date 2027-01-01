"""Starts the local fixture server, runs an HTTP check command with the server's port as its last argument and stops the server, whatever the check returns."""

import subprocess
import sys
from pathlib import Path


class FixtureRun:
    def __init__(self, command: list[str]) -> None:
        self.command = command
        self.server = Path(__file__).with_name("fixture-server.py")

    def run(self) -> int:
        with subprocess.Popen([sys.executable, str(self.server)], stdout=subprocess.PIPE, text=True) as server:
            try:
                assert server.stdout is not None
                line = server.stdout.readline().strip()

                if not line.startswith("PORT "):
                    raise SystemExit(f"The fixture server did not report its port: {line!r}")

                return subprocess.run([*self.command, line.removeprefix("PORT ")], check=False, timeout=120).returncode
            finally:
                server.terminate()
                server.wait(timeout=10)


def main() -> None:
    sys.exit(FixtureRun(sys.argv[1:]).run())


if __name__ == "__main__":
    main()
