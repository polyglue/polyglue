package polyglue.example

import kotlinx.coroutines.CompletableDeferred
import kotlinx.coroutines.flow.Flow
import kotlinx.coroutines.flow.flow
import kotlinx.coroutines.flow.flowOf
import kotlinx.coroutines.flow.onCompletion
import polyglue.example.shelter.Visit
import polyglue.example.shelter.Walker
import polyglue.support.PolyGlueRuntimeError
import polyglue.support.PolyGlueStatus

// Returns Kotlin flows that C++ reads as streams.
internal class KotlinWalker : Walker {
    // Completes when the endless flow stops because C++ cancelled its stream.
    val stopped = CompletableDeferred<Unit>()

    override fun visits(count: Int): Flow<Visit> = flow {
        for (index in 1..count) {
            emit(Visit("walk $index", index))
        }
    }

    override fun names(): Flow<String> = flowOf("rex", "", "ä")

    override fun failing(): Flow<Int> = flow {
        emit(1)
        throw PolyGlueRuntimeError(PolyGlueStatus.InvalidState)
    }

    override fun endless(): Flow<Long> = flow {
        var value = 1L

        while (true) {
            emit(value)
            value += 1
        }
    }.onCompletion { cause ->
        if (cause != null) {
            stopped.complete(Unit)
        }
    }
}
