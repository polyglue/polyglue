package polyglue.example

import kotlinx.coroutines.CompletableDeferred
import kotlinx.coroutines.flow.Flow
import kotlinx.coroutines.flow.flow
import kotlinx.coroutines.flow.flowOf
import kotlinx.coroutines.flow.onCompletion
import polyglue.example.shelter.Collar
import polyglue.example.shelter.Dog
import polyglue.example.shelter.Leash
import polyglue.example.shelter.Pack
import polyglue.example.shelter.Resident
import polyglue.example.shelter.Shelter
import polyglue.example.shelter.Spot
import polyglue.example.shelter.Verdict
import polyglue.example.shelter.Visit
import polyglue.example.shelter.Walker
import polyglue.example.shelter.Yard
import polyglue.support.PolyGlueData
import polyglue.support.kotlin.PolyGlueResult
import polyglue.support.PolyGlueErrorDetails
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

    // The walker keeps the verdict but records why the walk is not done as the pending outcome.
    override fun judge(verdict: Verdict, done: PolyGlueResult<Unit, Visit>): Verdict = Verdict(verdict.points, verdict.note, verdict.history, done)

    // A new Kotlin pup leads the pack, the dogs become the spares, and the reversed dogs are picked.
    override fun gather(pack: Pack): Pack = Pack(listOf<Dog>(KotlinPup()) + pack.dogs, pack.dogs, PolyGlueResult.Success(pack.dogs.reversed()))

    // A new collar for a Kotlin pup leads the leash, and the collars it received become the spares.
    override fun tie(leash: Leash): Leash = Leash(listOf(Collar(KotlinPup(), "blue")) + leash.collars, leash.collars)

    // A Kotlin pup takes the south run, and the dogs it received keep theirs.
    override fun fence(yard: Yard): Yard = Yard(yard.runs + ("south" to KotlinPup()))

    // A held dog comes back in a collar tagged by Kotlin, so a variant case carries a reference both ways.
    override fun place(spot: Spot): Spot = when (spot) {
        is Spot.Held -> Spot.Tagged(Collar(spot.value, "kotlin"))
        is Spot.Pack -> Spot.Stray(spot.value.lastOrNull())
        else -> Spot.Empty
    }

    override fun failing(): Flow<Int> = flow {
        emit(1)
        throw PolyGlueRuntimeError(PolyGlueStatus.InvalidState, PolyGlueErrorDetails("", "", "The walker tripped"))
    }

    // A Kotlin resident and one C++ admits, so references to both kinds of object cross the stream.
    override fun residents(): Flow<Resident> = flowOf(KotlinResident("kotlin rex"), Shelter.create().admit("cpp tag", false))

    override fun photos(): Flow<PolyGlueData> = flowOf(PolyGlueData.copyOf(byteArrayOf(1, 2)), PolyGlueData.copyOf(byteArrayOf(3, 4, 5)))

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
