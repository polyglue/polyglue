package polyglue.example

import android.app.Activity
import android.app.Instrumentation
import android.os.Build
import android.os.Bundle
import java.time.Instant

// The checks run in the app itself and not in a test APK, so the release build runs them after R8.
class DesugaringInstrumentation : Instrumentation() {
    override fun onCreate(arguments: Bundle?) {
        super.onCreate(arguments)
        start()
    }

    override fun onStart() {
        val failure = runCatching { verify() }.exceptionOrNull()
        val report = Bundle()
        report.putString(REPORT_KEY_STREAMRESULT, failure?.stackTraceToString() ?: "Android desugared time passed on API ${Build.VERSION.SDK_INT}")
        finish(if (failure == null) Activity.RESULT_OK else Activity.RESULT_CANCELED, report)
    }

    private fun verify() {
        System.loadLibrary("schedule")

        // Desugaring renames the classes, so the original name means the device supplied java.time and the check proves nothing.
        check(Instant::class.java.name == "j$.time.Instant")
        ScheduleChecks.verify()
        KotlinParcelChecks.verify(context.classLoader)
        JavaParcelChecks.verify(context.classLoader)
    }
}
