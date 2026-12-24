package app.maps

import geo.kotlin.MarkerHandle

// Lets other languages reach a marker of the app.
class AppMarkerHandle(private val marker: Marker) : MarkerHandle {
    override fun title(): String = marker.title

    override fun tap(): Int = marker.tap()
}
