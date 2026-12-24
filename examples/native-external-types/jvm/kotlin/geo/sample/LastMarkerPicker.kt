package geo.sample

import app.maps.Marker
import geo.kotlin.MarkerPicker
import java.util.concurrent.atomic.AtomicInteger
import kotlin.coroutines.CoroutineContext
import kotlinx.coroutines.CoroutineScope
import kotlinx.coroutines.Dispatchers
import kotlinx.coroutines.SupervisorJob

// Picks the last marker of the board and makes markers that count their own taps, on the default dispatcher.
internal class LastMarkerPicker : MarkerPicker, CoroutineScope {
    override val coroutineContext: CoroutineContext = SupervisorJob() + Dispatchers.Default

    override fun pick(markers: List<Marker>): Marker = markers.last()

    override suspend fun create(title: String): Marker {
        val taps = AtomicInteger()

        return Marker(title) { taps.incrementAndGet() }
    }
}
