from pairs.named_counter import NamedCounter


# A counter with an owner that Python implements.
class PythonNamedCounter(NamedCounter):
    def __init__(self, label: str, owner: str) -> None:
        self.name = label
        self.holder = owner
        self.total = 0

    def label(self) -> str:
        return self.name

    def owner(self) -> str:
        return self.holder

    def add(self, amount: int) -> int:
        self.total += amount
        return self.total
