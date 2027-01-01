from collections.abc import Callable, Sequence

from pairs.roster import Roster
from polyglue_support.error import PolyGlueError
from polyglue_support.status import PolyGlueStatus
from python_cases import PythonCases


# Compares the answers of one partner and records each passed case.
class PythonRecorder:
    def __init__(self, provider: str) -> None:
        self.provider = provider

    def run[T](self, table: Sequence[tuple[str, T]], following: Callable[[T], T], echo: Callable[[T], T]) -> None:
        for case, value in table:
            self.require(PythonCases.same(following(value), PythonCases.follow(table, value)), case, "input-output")
            self.require(PythonCases.same(echo(value), value), case, "round-trip")

    @staticmethod
    def failure(operation: Callable[[], object]) -> PolyGlueStatus:
        try:
            operation()
        except PolyGlueError as error:
            return error.status

        return PolyGlueStatus.OK

    # Reports whether Python itself refuses to build the value.
    @staticmethod
    def refuses(build: Callable[[], object]) -> bool:
        try:
            build()
        except ValueError:
            return True

        return False

    def require(self, condition: bool, case: str, usage: str) -> None:
        if not condition:
            raise AssertionError(f"{case} {usage} python->{self.provider} returned another value")

        # A value without a name is only checked, because its case has one more value after it.
        if case:
            Roster.passed(case, usage, "python", self.provider)
