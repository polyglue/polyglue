package polyglue.example

import kotlinx.coroutines.delay
import polyglue.example.shelter.NightFeeder

// A Kotlin night feeder. Passed or stored as a feeder, it still binds as a night feeder, so C++ casts it down.
internal class KotlinNightFeeder : NightFeeder {
    override suspend fun feed(grams: Int): Int {
        delay(1)
        return grams * 3
    }

    override suspend fun lamp(): String = "lit"

    override fun shift(): Int = 2
}
