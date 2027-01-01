package app.maps

import java.util.function.IntSupplier

// The marker of a map the app already uses, which PolyGlue never generates. A tap runs the action of its owner, which returns how often the marker was tapped.
class Marker(val title: String, private val onTap: IntSupplier) {
    fun tap(): Int = onTap.asInt
}
