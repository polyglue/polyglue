from geo.odometer import Odometer
from maps.distance import Distance


# Adds each distance to the meters walked before, so a negative start makes a result that fails to convert.
class TripOdometer(Odometer):
    def __init__(self, meters: float) -> None:
        self.meters = meters

    def add(self, walked: Distance) -> Distance:
        self.meters += walked.meters
        return Distance(self.meters)
