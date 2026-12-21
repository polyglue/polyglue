package polyglue.example

import kotlinx.coroutines.CoroutineScope
import kotlinx.coroutines.Dispatchers
import kotlinx.coroutines.runBlocking
import polyglue.example.shelter.Aviary
import polyglue.example.shelter.Feeder
import polyglue.example.shelter.NightFeeder
import polyglue.example.shelter.Resident
import polyglue.example.shelter.Shelter
import polyglue.example.shelter.clear
import polyglue.example.shelter.get
import polyglue.example.shelter.set
import polyglue.support.kotlin.ServiceRegistry

// Interfaces with async operations inherit: a derived reference runs the async operations it inherits, and a derived implementation keeps its view when it crosses or is stored as a base.
internal object FeederChecks {
    fun verify() = runBlocking {
        val shelter = Shelter.create()
        val cppFeeder = shelter.nightFeeder()
        check(cppFeeder.feed(5) == 10 && cppFeeder.lamp() == "on" && cppFeeder.shift() == 3) { "A C++ night feeder runs its own and its inherited async operations" }
        val asFeeder: Feeder = cppFeeder
        check(asFeeder.feed(7) == 14 && NightFeeder.cast(asFeeder)?.shift() == 3) { "A C++ night feeder held as a feeder casts back" }
        check(shelter.isNightFeeder(KotlinNightFeeder())) { "A Kotlin night feeder passed as a feeder binds as a night feeder" }

        ServiceRegistry.set(Feeder::class, KotlinNightFeeder(), CoroutineScope(Dispatchers.Default))
        val stored = ServiceRegistry.get(Feeder::class)
        check(stored.feed(4) == 12 && NightFeeder.cast(stored)?.lamp() == "lit") { "A Kotlin night feeder stored as a feeder runs its inherited operation through C++ and casts back" }
        ServiceRegistry.clear(Feeder::class)

        check(shelter.isAviary(KotlinAviary()) && !shelter.isAviary(KotlinResident("Rex"))) { "A Kotlin aviary passed as a resident binds as an aviary" }
        ServiceRegistry.set(Resident::class, KotlinAviary())
        val resident = ServiceRegistry.get(Resident::class)
        check(resident.name() == "aviary" && Aviary.cast(resident)?.sing() == "tweet") { "A Kotlin aviary stored as a resident keeps its async operation" }
        ServiceRegistry.clear(Resident::class)
    }
}
