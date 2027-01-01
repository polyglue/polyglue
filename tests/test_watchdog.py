import importlib.util
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
SPEC = importlib.util.spec_from_file_location("watchdog", ROOT / "tools" / "watchdog.py")
assert SPEC is not None and SPEC.loader is not None
watchdog = importlib.util.module_from_spec(SPEC)
SPEC.loader.exec_module(watchdog)


def test_a_finished_check_keeps_its_exit_code():
    assert watchdog.Watchdog(60, [sys.executable, "-c", "import sys; sys.exit(3)"]).run() == 3


def test_a_hung_check_is_killed_with_its_stacks_reported_and_fails(capsys):
    code = watchdog.Watchdog(1, [sys.executable, "-c", "import time; time.sleep(60)"]).run()
    errors = capsys.readouterr().err

    assert code == watchdog.TIMED_OUT
    assert "did not finish within 1 seconds" in errors
    assert "Native stacks of process" in errors or "No tool on" in errors or "could not be read" in errors
