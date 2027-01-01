package conformance.pairs.kotlin

import polyglue.support.PolyGlueRuntimeError
import polyglue.support.PolyGlueStatus

/** Compares the answers of one partner and records each passed case. */
internal class KotlinRecorder(private val provider: String) {
    fun <T : Any> run(table: List<Pair<String, T>>, next: (T) -> T, echo: (T) -> T) {
        for ((id, value) in table) {
            require(KotlinCases.same(next(value), KotlinCases.follow(table, value)), id, "input-output")
            require(KotlinCases.same(echo(value), value), id, "round-trip")
        }
    }

    fun failure(operation: () -> Unit): PolyGlueStatus {
        try {
            operation()
        } catch (error: PolyGlueRuntimeError) {
            return error.status
        }

        return PolyGlueStatus.Ok
    }

    fun require(condition: Boolean, id: String, usage: String) {
        check(condition) { "$id $usage kotlin->$provider returned another value" }

        // A value without a name is only checked, because its case has one more value after it.
        if (id.isNotEmpty()) {
            Roster.passed(id, usage, "kotlin", provider)
        }
    }
}
