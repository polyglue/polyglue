from pairs.mark_value import MarkValue
from python_mark import PythonMark


# Converts between the mark of Python and its representation, and rejects a negative weight in both directions.
class PythonMarkAdapter:
    @staticmethod
    def to_representation(value: PythonMark) -> MarkValue:
        return MarkValue(value.label, PythonMarkAdapter.validated(value.weight))

    @staticmethod
    def from_representation(value: MarkValue) -> PythonMark:
        return PythonMark(value.label, PythonMarkAdapter.validated(value.weight))

    @staticmethod
    def validated(weight: float) -> float:
        if weight < 0:
            raise ValueError("The weight is negative")

        return weight
