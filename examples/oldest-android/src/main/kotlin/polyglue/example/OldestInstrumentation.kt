package polyglue.example

import android.app.Activity
import android.app.Instrumentation
import android.os.Build
import android.os.Bundle
import kotlinx.coroutines.runBlocking
import polyglue.example.trips.Leg
import polyglue.example.trips.Trip
import polyglue.example.trips.TripListener
import polyglue.support.PolyGlueRuntimeError
import polyglue.support.PolyGlueStatus

// The checks run in the app itself and not in a test APK, so the release build runs them after R8.
class OldestInstrumentation : Instrumentation() {
    override fun onCreate(arguments: Bundle?) {
        super.onCreate(arguments)
        start()
    }

    override fun onStart() {
        val failure = runCatching { verify() }.exceptionOrNull()
        val report = Bundle()
        report.putString(REPORT_KEY_STREAMRESULT, failure?.stackTraceToString() ?: "Oldest Android passed on API ${Build.VERSION.SDK_INT}")
        finish(if (failure == null) Activity.RESULT_OK else Activity.RESULT_CANCELED, report)
    }

    private fun verify() {
        System.loadLibrary("oldest_android")
        val names = mutableListOf<String>()
        val listener = object : TripListener {
            override fun onLeg(leg: Leg) {
                names += leg.name
            }
        }

        val trip = Trip.create()
        check(trip.add(Leg("coast", Distance(1500.0)), listener) == Distance(1500.0))
        check(trip.add(Leg("hills", Distance(250.5)), listener) == Distance(1750.5))
        check(names == listOf("coast", "hills"))
        check(trip.greeting() == "Welcome aboard")
        check(runBlocking { trip.total() } == Distance(1750.5))

        // The adapter of the app refuses the total, so its message arrives as a conversion failure.
        val failure = runCatching { trip.add(Leg("back", Distance(-9000.0)), listener) }.exceptionOrNull()
        check(failure is PolyGlueRuntimeError && failure.status == PolyGlueStatus.ConversionFailed && failure.message.orEmpty().contains("A distance cannot be negative"))
    }
}
