package polyglue.example

import java.util.concurrent.atomic.AtomicBoolean
import java.util.concurrent.atomic.AtomicInteger
import kotlin.coroutines.CoroutineContext
import kotlinx.coroutines.CoroutineScope
import kotlinx.coroutines.Dispatchers
import kotlinx.coroutines.NonCancellable
import kotlinx.coroutines.SupervisorJob
import kotlinx.coroutines.delay
import kotlinx.coroutines.flow.Flow
import kotlinx.coroutines.flow.flow
import kotlinx.coroutines.withContext
import polyglue.example.shelter.Groomer
import polyglue.support.CancellationToken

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

    // Rests until the caller cancels the token it declared. Cancelling it also cancels the operation, so the groomer keeps observing it in a non-cancellable section, while the token stays valid until the operation completes.
    override suspend fun rest(token: CancellationToken): Boolean {
        resting.set(true)

        withContext(NonCancellable) {
            while (!token.isCancelled) {
                delay(1)
            }
        }

        rested.set(true)
        return true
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

        // Whether a groomer started resting, and whether it then saw its declared token cancelled.
        val resting = AtomicBoolean()
        val rested = AtomicBoolean()
    }
}
