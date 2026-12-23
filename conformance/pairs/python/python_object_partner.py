from concurrent.futures import ThreadPoolExecutor

from pairs.api import Counter, NamedCounter, ObjectPartner, Step
from polyglue_support.error import PolyGlueError
from python_counter import PythonCounter
from python_named_counter import PythonNamedCounter


# The partner that Python implements for interface references and callbacks.
class PythonObjectPartner(ObjectPartner):
    def __init__(self) -> None:
        self.kept_step: Step | None = None
        self.late_step: Step | None = None

    def create_counter(self, label: str, start: int) -> Counter:
        return PythonCounter(label, start)

    def create_named(self, label: str, owner: str) -> NamedCounter:
        return PythonNamedCounter(label, owner)

    def echo_counter(self, counter: Counter) -> Counter:
        return counter

    def echo_named(self, counter: NamedCounter) -> Counter:
        return counter

    def use_counter(self, counter: Counter, amount: int) -> str:
        return f"{counter.label()}:{counter.add(amount)}"

    def use_named(self, counter: NamedCounter, amount: int) -> str:
        return f"{counter.label()}:{counter.owner()}:{counter.add(amount)}"

    def call_scoped(self, step: Step) -> int:
        self.late_step = step
        return step(1) + step(2) + step(3)

    def refuses_late_step(self) -> bool:
        return PythonObjectPartner.refuses(PythonObjectPartner.present(self.late_step))

    def keep(self, step: Step) -> None:
        self.kept_step = step

    def call_kept(self, value: int) -> int:
        return PythonObjectPartner.present(self.kept_step)(value)

    def forget(self) -> None:
        self.kept_step = None

    def call_once(self, step: Step, value: int) -> bool:
        step(value)
        return PythonObjectPartner.refuses(step)

    def call_from_thread(self, step: Step, value: int) -> int:
        with ThreadPoolExecutor(1) as pool:
            return pool.submit(step, value).result()

    def create_step(self, amount: int) -> Step:
        return lambda value: value + amount

    @staticmethod
    def present(step: Step | None) -> Step:
        if step is None:
            raise RuntimeError("The Python partner holds no step")

        return step

    @staticmethod
    def refuses(step: Step) -> bool:
        try:
            step(1)
        except PolyGlueError:
            return True

        return False
