package conformance.pairs.android

import conformance.pairs.kotlin.JvmHost
import java.util.TimeZone

/** Hands the Java and Kotlin hosts of the app to the app binary, which calls them from a native thread. */
public object ArtHost {
    public fun start() {
        // The time zone is fourteen hours ahead of UTC, so a date that passes through a local time would change.
        TimeZone.setDefault(TimeZone.getTimeZone("Pacific/Kiritimati"))
        System.loadLibrary("pairs_native")
        connect(JvmHost::class.java)
    }

    private external fun connect(type: Class<*>)
}
