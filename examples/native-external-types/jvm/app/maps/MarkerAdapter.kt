package app.maps

import geo.kotlin.MarkerHandle

// Converts between the app's Marker and the interface other languages tap it through, and rejects a marker without a title in both directions.
object MarkerAdapter {
    @JvmStatic
    fun toRepresentation(value: Marker): MarkerHandle = AppMarkerHandle(value.also { validated(it.title) })

    @JvmStatic
    fun fromRepresentation(value: MarkerHandle): Marker = Marker(validated(value.title())) { value.tap() }

    private fun validated(title: String): String {
        require(title.isNotEmpty()) { "The marker has no title" }

        return title
    }
}
