package geo.sample

import app.maps.Distance
import geo.kotlin.Courier
import kotlin.coroutines.CoroutineContext
import kotlinx.coroutines.CoroutineScope
import kotlinx.coroutines.Dispatchers
import kotlinx.coroutines.SupervisorJob

// Delivers every parcel at once. It is its own coroutine scope, so its deliveries run on the default dispatcher.
internal class KotlinCourier : Courier, CoroutineScope {
    override val coroutineContext: CoroutineContext = SupervisorJob() + Dispatchers.Default

    override suspend fun deliver(length: Distance): Distance = length
}
