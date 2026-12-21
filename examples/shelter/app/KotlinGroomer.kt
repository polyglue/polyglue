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
import polyglue.example.shelter.Coach
import polyglue.example.shelter.Collar
import polyglue.example.shelter.Course
import polyglue.example.shelter.Dog
import polyglue.example.shelter.Fetch
import polyglue.example.shelter.Groomer
import polyglue.example.shelter.Lap
import polyglue.example.shelter.Proof
import polyglue.example.shelter.Refusal
import polyglue.example.shelter.Stride
import polyglue.example.shelter.Walk
import polyglue.support.CancellationToken
import polyglue.support.PolyGlueData
import polyglue.support.kotlin.PolyGlueResult
import polyglue.support.PolyGlueRuntimeError
import polyglue.support.PolyGlueStatus

// The IDL names this groomer with @kotlin.implementation, so the first C++ call through the empty Groomer slot creates it. It is its own coroutine scope, so its async operations run on the default dispatcher.
internal class KotlinGroomer : Groomer, CoroutineScope {
    override val coroutineContext: CoroutineContext = SupervisorJob() + Dispatchers.Default

    // The walk the last follow call kept, whose C++ lap callback works after that call.
    @Volatile
    private var followed: Walk? = null

    init {
        created.incrementAndGet()
    }

    // Asks the C++ callback for a dog and names it formally.
    override fun pick(fetch: Fetch): String = fetch("max").name(true)

    // Counts the laps the optional C++ callback accepts, or answers -1 without one.
    override fun listen(laps: Int, lap: Lap?): Int = if (lap == null) -1 else (1..laps).count { lap(it) }

    // Hands the C++ course a Kotlin lap function that accepts odd laps.
    override fun course(laps: Int, course: Course): Int = course(laps) { lap -> lap % 2 == 1 }

    // Asks the C++ coach for a lap function and asks it about laps one and three.
    override fun coach(coach: Coach): String {
        val lap = coach(3)
        return "${lap(1)},${lap(3)}"
    }

    // Returns a walk of Kotlin lap functions that C++ owns after this call.
    override fun route(limit: Int): Walk = Walk("kotlin", { lap -> lap < limit }, { lap -> lap == 1 })

    // Keeps the walk, so its C++ lap callback works after this call.
    override fun follow(walk: Walk): Boolean {
        followed = walk
        return walk.lap(1)
    }

    override fun refollow(lap: Int): Boolean = followed?.lap?.invoke(lap) ?: false

    // Returns one Kotlin lap function for each limit.
    override fun limits(count: Int): List<Lap> = (1..count).map { limit -> { lap: Int -> lap < limit } }

    // Returns a stride of a Kotlin lap function that C++ owns after this call.
    override fun strideOf(limit: Int): Stride = Stride.Paced { lap -> lap < limit }

    override fun stride(stride: Stride): Boolean = stride is Stride.Paced && stride.value(1)

    // Returns one Kotlin lap function by limit.
    override fun boards(count: Int): Map<Int, Lap> = (1..count).associateWith { limit -> { lap: Int -> lap < limit } }

    override fun board(laps: Map<String, Lap>): Int = laps.values.count { lap -> lap(1) }

    // Returns a Kotlin lap function, or refuses a limit that is not positive.
    override fun attempt(limit: Int): PolyGlueResult<Lap, Refusal> = if (limit > 0) PolyGlueResult.Success<Lap>({ lap -> lap < limit }) else PolyGlueResult.Failure(Refusal.CLOSED)

    // Returns a lap callback that C++ owns after this call.
    override fun pacer(limit: Int): Lap = { lap -> lap < limit }

    // Completes with a Kotlin lap function that C++ owns.
    override suspend fun pacing(limit: Int): Lap {
        delay(1)
        return pacer(limit)
    }

    // The one-shot C++ lap works once until this operation completes, so the second call reports InvalidState.
    override suspend fun lapLater(lap: Lap): Boolean {
        delay(1)
        val first = lap(1)

        return try {
            lap(2)
            false
        } catch (failure: PolyGlueRuntimeError) {
            first && failure.status == PolyGlueStatus.InvalidState
        }
    }

    override suspend fun listenLater(laps: Int, lap: Lap?): Int {
        delay(1)
        return listen(laps, lap)
    }

    override suspend fun lineup(count: Int): List<Lap> {
        delay(1)
        return limits(count)
    }

    // Reports each lap to the C++ callback, which stays valid until this operation completes.
    override suspend fun stroll(laps: Int, lap: Lap): Int {
        var walked = 0

        while (walked < laps && lap(walked + 1)) {
            delay(1)
            walked++
        }

        return walked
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

    // Keeps the shared photo C++ passed after the operation ends, and answers with a new photo one brighter.
    override suspend fun rinse(photo: PolyGlueData): PolyGlueData {
        delay(1)
        rinsedPhoto = photo
        return PolyGlueData.copyOf(photo.toByteArray().map { (it + 1).toByte() }.toByteArray())
    }

    // Keeps the shared photos of the proofs C++ passed after the operation ends, and answers with the last proof mounted.
    override suspend fun mount(proofs: List<Proof>): Proof? {
        delay(1)
        mountedPhotos = proofs.map { it.photo }
        val last = proofs.lastOrNull() ?: return null
        val fresh = PolyGlueData.copyOf(last.photo.toByteArray())
        freshPrint = fresh
        return Proof(fresh, "${last.caption} mounted")
    }

    // Answers with the dog of the collar and a Kotlin pup.
    override suspend fun tag(collar: Collar): List<Dog> {
        delay(1)
        return listOf(collar.dog, KotlinPup())
    }

    // Streams new proofs and keeps their photos, so the checks can write each one once C++ dropped every item.
    override suspend fun proofs(count: Int): Flow<Proof> {
        delay(1)
        return flow {
            for (index in 0 until count) {
                val photo = PolyGlueData.copyOf(byteArrayOf(index.toByte(), 7))
                streamedPhotos = streamedPhotos + photo
                emit(Proof(photo, "proof $index"))
            }
        }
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

        // The shared photo the last rinse kept.
        @Volatile
        var rinsedPhoto: PolyGlueData? = null

        // The shared photos the last mount kept.
        @Volatile
        var mountedPhotos: List<PolyGlueData> = emptyList()

        // The photos the last proofs flow streamed.
        @Volatile
        var streamedPhotos: List<PolyGlueData> = emptyList()

        // The new photo the last mount returned, which only the groomer still owns once C++ drops the result.
        @Volatile
        var freshPrint: PolyGlueData? = null
    }
}
