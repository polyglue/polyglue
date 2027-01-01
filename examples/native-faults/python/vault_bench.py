import ctypes
import json
import platform
import sys
import time
from collections.abc import Callable
from pathlib import Path

from polyglue_support.native_binary import NativeBinary
from polyglue_support.services import ServiceRegistry
from vault.entry import Entry
from vault.kind import Kind
from vault.vault import Vault

WARMUP = 2000
SAMPLES = 5000


class Controls:
    """The vault's service slot and the allocation counter, reached through ctypes on the app binary the generated Python opens."""

    def __init__(self) -> None:
        library = ctypes.CDLL(NativeBinary.open().__file__)
        self.install = library.vault_faults_install
        self.install.restype = None
        self.total = library.vault_faults_total
        self.total.restype = ctypes.c_int64
        self.clear = library.vault_faults_clear
        self.clear.restype = None


class Bench:
    """Records the latency of calls from Python into the C++ vault through the generated CPython bridge, and of a C++ call back into Python, as evidence without a threshold."""

    def __init__(self, controls: Controls) -> None:
        self.controls = controls

    # Times one call at a time, so the median and tails describe a single crossing of the generated bridge, and counts the C++ allocations of the extension module per call.
    def measure(self, name: str, call: Callable[[], object]) -> dict[str, object]:
        for _ in range(WARMUP):
            call()

        durations = [0] * SAMPLES
        allocations_before = self.controls.total()

        for index in range(SAMPLES):
            start = time.perf_counter_ns()
            call()
            durations[index] = time.perf_counter_ns() - start

        allocations = (self.controls.total() - allocations_before) / SAMPLES
        durations.sort()
        median = durations[SAMPLES // 2]
        p95 = durations[SAMPLES * 95 // 100]
        p99 = durations[SAMPLES * 99 // 100]
        print(f"{name:<36} median {median:>8}  p95 {p95:>8}  p99 {p99:>8}  allocations {allocations:.2f}")
        return {"name": name, "median": median, "p95": p95, "p99": p99, "allocations": allocations}

    @staticmethod
    def service_call() -> None:
        looked = ServiceRegistry.get(Vault)
        looked.withdraw(40)
        looked.release()

    def run(self, output: Path) -> None:
        self.controls.install()
        vault = ServiceRegistry.get(Vault)
        entry = Entry(label="rent", cents=1200, kind=Kind.WITHDRAWAL, receipt=bytes([0, 255, 128]), tags=["home", "monthly"], memo="paid")
        cases = [
            self.measure("call with a scalar result", lambda: vault.withdraw(40)),
            self.measure("call with text and a list of text", lambda: vault.labels("home ")),
            self.measure("call with a record", lambda: vault.store(entry)),
            self.measure("call back into Python", lambda: vault.review(lambda audited: audited.label)),
            self.measure("service slot lookup and call", Bench.service_call),
            self.measure("take and release an interface reference", lambda: vault.branch("north").release()),
        ]
        vault.release()
        self.controls.clear()
        report = {"build": "release", "host": "python", "runtime": f"{platform.python_implementation()} {platform.python_version()}", "platform": f"{sys.platform}-{platform.machine()}", "samples": SAMPLES, "warmup": WARMUP, "unit": "ns per operation", "cases": cases}
        output.write_text(json.dumps(report) + "\n", encoding="utf-8")
        print(f"Generated Python bridge benchmark recorded {len(cases)} cases")


if __name__ == "__main__":
    if len(sys.argv) != 2:
        raise SystemExit("The benchmark needs an output path")

    Bench(Controls()).run(Path(sys.argv[1]))
