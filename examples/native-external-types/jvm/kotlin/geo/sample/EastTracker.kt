package geo.sample

import app.maps.GeoPoint
import geo.kotlin.Tracker

// Moves each point it receives east by the given degrees, so a large step leaves the map and its result fails to convert.
class EastTracker(private val degrees: Double) : Tracker {
    override fun report(point: GeoPoint): GeoPoint = GeoPoint(point.latitude, point.longitude + degrees)
}
