"""Runs the restart entry with flutter run, performs one full hot restart and checks that the new generation found the login slot empty."""

import json
import shutil
import subprocess
import sys
import threading
from typing import IO

READY = "PolyGlue hot restart generation ready after "
FAILED = "PolyGlue hot restart failed"
TIMEOUT_SECONDS = 1200


class RestartCheck:
    def __init__(self, device: str) -> None:
        self.device = device
        self.app = ""
        self.generations: list[int] = []
        self.failure = ""

    def run(self) -> None:
        # Windows starts flutter.bat only by its full path, which which() finds through PATHEXT.
        flutter = shutil.which("flutter")

        if flutter is None:
            raise SystemExit("PolyGlue hot restart check needs flutter on PATH")

        command = [flutter, "run", "--machine", "--debug", "--no-pub", "-d", self.device, "-t", "lib/restart_check.dart"]
        process = subprocess.Popen(command, stdin=subprocess.PIPE, stdout=subprocess.PIPE, text=True, encoding="utf-8")
        watchdog = threading.Timer(TIMEOUT_SECONDS, process.kill)
        watchdog.start()

        try:
            self.follow(process.stdout, process.stdin)
        finally:
            watchdog.cancel()

            if process.poll() is None:
                process.kill()

            process.wait(timeout=60)

        if self.failure:
            raise SystemExit(self.failure)

        if len(self.generations) != 2:
            raise SystemExit(f"Flutter hot restart check saw {len(self.generations)} generations before flutter run ended")

        print(f"Flutter hot restart passed: the first generation waited {self.generations[0]} ms and the restarted one {self.generations[1]} ms for an empty login slot")

    def follow(self, output: IO[str] | None, requests: IO[str] | None) -> None:
        if output is None or requests is None:
            raise SystemExit("flutter run has no pipes")

        for line in output:
            sys.stdout.write(line)
            text = line.strip()

            # A log printed before flutter run attaches arrives as a plain line, and later ones arrive as app.log events.
            if text.startswith("[{"):
                for event in json.loads(text):
                    self.handle(event, requests)
            else:
                self.report(text, requests)

            if self.failure or len(self.generations) == 2:
                self.send(requests, {"method": "app.stop", "params": {"appId": self.app}, "id": 2})
                return

    def handle(self, event: dict[str, object], requests: IO[str]) -> None:
        name = event.get("event")
        params = event.get("params")

        if not isinstance(params, dict):
            return

        if name == "app.started":
            self.app = str(params["appId"])
            self.restart(requests)
            return

        if name == "app.log":
            self.report(str(params["log"]), requests)

    def report(self, log: str, requests: IO[str]) -> None:
        if FAILED in log:
            self.failure = log
            return

        if READY in log:
            self.generations.append(int(log.split(READY, 1)[1].split(" ", 1)[0]))
            self.restart(requests)

    # The first generation is restarted once the app has started and has reported, whichever comes last.
    def restart(self, requests: IO[str]) -> None:
        if not self.app or len(self.generations) != 1:
            return

        self.send(requests, {"method": "app.restart", "params": {"appId": self.app, "fullRestart": True, "pause": False}, "id": 1})

    @staticmethod
    def send(requests: IO[str], request: dict[str, object]) -> None:
        requests.write(json.dumps([request]) + "\n")
        requests.flush()


RestartCheck(sys.argv[1]).run()
