from python_distance import PythonDistance


# Converts between the distance of Python and its meters, and rejects a negative distance in both directions.
class PythonDistanceAdapter:
    @staticmethod
    def to_representation(value: PythonDistance) -> float:
        return PythonDistanceAdapter.validated(value.meters)

    @staticmethod
    def from_representation(value: float) -> PythonDistance:
        return PythonDistance(PythonDistanceAdapter.validated(value))

    @staticmethod
    def validated(meters: float) -> float:
        if meters < 0:
            raise ValueError("The distance is negative")

        return meters
