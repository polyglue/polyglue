package polyglue.example

import polyglue.support.PolyGlueWeakRef
import polyglue.support.PolyGlue
import kotlinx.coroutines.flow.toList
import kotlinx.coroutines.runBlocking
import polyglue.example.shelter.Clinic
import polyglue.example.shelter.Feeder
import polyglue.example.shelter.Shelter
import polyglue.support.PolyGlueRuntimeError
import polyglue.support.PolyGlueStatus
import polyglue.support.kotlin.ServiceRegistry

// Closing Kotlin ends every reference Kotlin still holds, so none of them reaches C++ again, and a later use attaches Kotlin again.
internal object ClosedCallerChecks {
    fun verify() = runBlocking {
        val shelter = Shelter.create()
        val clinic = Clinic.create()
        val resident = shelter.admit("rex", true)
        val feeder = shelter.nightFeeder()
        val service = ServiceRegistry.get(Feeder::class)
        val pacer = clinic.pacer(2)
        val weak = PolyGlueWeakRef(resident)
        val unread = shelter.walks(2)
        check(resident.name() == "rex" && pacer(1) && weak.lock() != null && feeder.lamp().isNotEmpty()) { "Every reference works while Kotlin is attached" }

        ServiceRegistry.close(5000)
        expectClosed("A proxy reaches no C++ object") { resident.name() }
        expectClosed("A service resolves no implementation") { service.feed(1) }
        expectClosed("A callback reaches no C++ closure") { pacer(1) }
        expectClosed("A weak reference locks nothing") { weak.lock() }
        expectClosed("A proxy gives no weak reference") { PolyGlueWeakRef(resident) }
        expectClosed("An async call never starts") { feeder.lamp() }
        expectClosed("A flow has no collector") { unread.toList() }

        check(Shelter.create().admit("ace", true).name() == "ace") { "A later use attaches Kotlin again" }
        expectClosed("A later use never revives an earlier reference") { resident.name() }
        PolyGlue.release(resident)
        weak.release()
        println("References of a closed Kotlin passed")
    }

    private suspend fun expectClosed(what: String, call: suspend () -> Any?) {
        val status = try {
            call()
            PolyGlueStatus.Ok
        } catch (failure: PolyGlueRuntimeError) {
            failure.status
        }

        check(status == PolyGlueStatus.ClosedAttachment) { "$what after Kotlin closed: $status" }
    }
}
