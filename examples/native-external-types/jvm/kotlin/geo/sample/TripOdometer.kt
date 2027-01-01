package geo.sample

import app.maps.Distance
import geo.kotlin.Odometer

// Adds each distance to the meters walked before, so a negative start makes a result that fails to convert.
class TripOdometer(private var meters: Double) : Odometer {
    override fun add(walked: Distance): Distance {
        meters += walked.meters

        return Distance(meters)
    }
}
