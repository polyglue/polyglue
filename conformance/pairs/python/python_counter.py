from pairs.counter import Counter


# A counter that Python implements.
class PythonCounter(Counter):
    def __init__(self, label: str, start: int) -> None:
        self.name = label
        self.total = start

    def label(self) -> str:
        return self.name

    def add(self, amount: int) -> int:
        self.total += amount
        return self.total
