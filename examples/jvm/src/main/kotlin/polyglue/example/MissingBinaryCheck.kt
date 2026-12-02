package polyglue.example

import polyglue.example.greetings.Greeter
import polyglue.support.PolyGlueRuntimeError
import polyglue.support.PolyGlueStatus

// Runs without the app binary on the library path. The first call fails with MissingBinary and names the file, and a later call fails the same way.
fun main() {
    val first = MissingBinaryCheck.failure()
    val second = MissingBinaryCheck.failure()
    val message = first.details?.message.orEmpty()

    check(first.status == PolyGlueStatus.MissingBinary && message.contains(System.mapLibraryName("jvm_checks"))) { "Unexpected failure: ${first.status}: $message" }
    check(second.status == PolyGlueStatus.MissingBinary) { "A later call reported ${second.status}" }
    println("Missing app binary reported: $message")
}

object MissingBinaryCheck {
    fun failure(): PolyGlueRuntimeError {
        try {
            Greeter.create("Hello")
        } catch (error: PolyGlueRuntimeError) {
            return error
        }

        error("Greeter.create ran without the app binary")
    }
}
