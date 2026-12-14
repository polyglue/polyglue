package polyglue.example

import java.util.concurrent.atomic.AtomicInteger
import kotlin.coroutines.CoroutineContext
import kotlinx.coroutines.CoroutineScope
import kotlinx.coroutines.Dispatchers
import kotlinx.coroutines.SupervisorJob
import kotlinx.coroutines.delay
import kotlinx.coroutines.flow.Flow
import kotlinx.coroutines.flow.flow
import polyglue.example.shelter.Groomer

// The IDL names this groomer with @kotlin.implementation, so the first C++ call through the empty Groomer slot creates it. It is its own coroutine scope, so its async operations run on the default dispatcher.
internal class KotlinGroomer : Groomer, CoroutineScope {
    override val coroutineContext: CoroutineContext = SupervisorJob() + Dispatchers.Default

    init {
        created.incrementAndGet()
    }

    override suspend fun groom(name: String): String {
        delay(1)
        return "groomed $name"
    }

    override suspend fun brushes(count: Int): Flow<String> {
        delay(1)
        return flow {
            for (index in 0 until count) {
                emit("brush $index")
            }
        }
    }

    companion object {
        // How many groomers were created, so the checks can prove the slot created exactly one.
        val created = AtomicInteger()
    }
}
