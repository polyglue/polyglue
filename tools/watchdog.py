"""Run a check command with a time limit. A command that outlives it gets the native stacks of its threads printed, is killed and fails the run, so a hang names the thread that waits."""

import argparse
import shutil
import subprocess
import sys

TIMED_OUT = 124
STACK_TIMEOUT = 120


class Watchdog:
    def __init__(self, timeout: float, command: list[str]) -> None:
        self.timeout = timeout
        self.command = command

    def run(self) -> int:
        with subprocess.Popen(self.command) as process:
            try:
                return process.wait(timeout=self.timeout)
            except subprocess.TimeoutExpired:
                print(f"The check did not finish within {self.timeout:g} seconds: {' '.join(self.command)}", file=sys.stderr, flush=True)
                self.print_stacks(process.pid)
                process.kill()
                process.wait()
                return TIMED_OUT

    @staticmethod
    def stack_command(pid: int) -> list[str] | None:
        # The sample tool reads the stacks of a process the same user owns without a debugger entitlement, which lldb needs on macOS.
        if sys.platform == "darwin":
            return ["sample", str(pid), "1"]

        debugger = shutil.which("gdb")

        if sys.platform.startswith("linux") and debugger is not None:
            return [debugger, "-batch", "-p", str(pid), "-ex", "thread apply all bt"]

        return None

    def print_stacks(self, pid: int) -> None:
        command = Watchdog.stack_command(pid)

        if command is None:
            print(f"No tool on {sys.platform} prints the native stacks of process {pid}.", file=sys.stderr, flush=True)
            return

        try:
            result = subprocess.run(command, capture_output=True, text=True, timeout=STACK_TIMEOUT, check=False)
        except (OSError, subprocess.TimeoutExpired) as error:
            print(f"The native stacks of process {pid} could not be read: {error}", file=sys.stderr, flush=True)
            return

        print(f"Native stacks of process {pid}:", file=sys.stderr)
        print(result.stdout, file=sys.stderr)
        print(result.stderr, file=sys.stderr, flush=True)


def main() -> None:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--timeout", type=float, required=True, help="Seconds the command may run")
    parser.add_argument("command", nargs=argparse.REMAINDER, help="The command to run, after --")
    arguments = parser.parse_args()
    command = arguments.command[1:] if arguments.command[:1] == ["--"] else arguments.command

    if not command:
        parser.error("Give the command to run after --")

    sys.exit(Watchdog(arguments.timeout, command).run())


if __name__ == "__main__":
    main()
