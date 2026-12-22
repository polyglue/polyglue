from maps.distance import Distance


# Converts between the app's Distance and the meters that cross languages, and rejects a negative distance in both directions.
class DistanceAdapter:
    @staticmethod
    def to_representation(value: Distance) -> float:
        if not isinstance(value, Distance):
            raise TypeError(f"Expected a Distance, got {type(value).__name__}")

        return DistanceAdapter.validated(value.meters)

    @staticmethod
    def from_representation(value: float) -> Distance:
        return Distance(DistanceAdapter.validated(value))

    @staticmethod
    def validated(meters: float) -> float:
        if not 0 <= meters < float("inf"):
            raise ValueError("The distance is negative")

        return meters
