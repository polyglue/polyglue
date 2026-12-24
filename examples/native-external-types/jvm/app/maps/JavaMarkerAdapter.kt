package app.maps

import geo.MarkerHandle

// Converts the app's Marker for the Java bindings, whose interfaces are types of their own.
object JavaMarkerAdapter {
    @JvmStatic
    fun toRepresentation(value: Marker): MarkerHandle = AppJavaMarkerHandle(value.also { validated(it.title) })

    @JvmStatic
    fun fromRepresentation(value: MarkerHandle): Marker = Marker(validated(value.title())) { value.tap() }

    private fun validated(title: String): String {
        require(title.isNotEmpty()) { "The marker has no title" }

        return title
    }
}
