package conformance.pairs.kotlin

import polyglue.support.PolyGlueRuntimeError
import polyglue.support.PolyGlueStatus

/** Calls every operation of a partner from Kotlin and records each passed case. */
internal class KotlinConsumer(private val partner: Partner, private val provider: String) {
    fun verify() {
        run(KotlinCases.booleans, partner::nextBool, partner::echoBool)
        run(KotlinCases.int8, partner::nextInt8, partner::echoInt8)
        run(KotlinCases.int16, partner::nextInt16, partner::echoInt16)
        run(KotlinCases.int32, partner::nextInt32, partner::echoInt32)
        run(KotlinCases.int64, partner::nextInt64, partner::echoInt64)
        run(KotlinCases.uint8, partner::nextUint8, partner::echoUint8)
        run(KotlinCases.uint16, partner::nextUint16, partner::echoUint16)
        run(KotlinCases.uint32, partner::nextUint32, partner::echoUint32)
        run(KotlinCases.uint64, partner::nextUint64, partner::echoUint64)
        run(KotlinCases.float32, partner::nextFloat32, partner::echoFloat32)
        run(KotlinCases.float64, partner::nextFloat64, partner::echoFloat64)
        run(KotlinCases.texts, partner::nextText, partner::echoText)
        run(KotlinCases.bytes, partner::nextBytes, partner::echoBytes)
        verifyMalformedText()
    }

    private fun <T : Any> run(table: List<Pair<String, T>>, next: (T) -> T, echo: (T) -> T) {
        for ((id, value) in table) {
            require(KotlinCases.same(next(value), KotlinCases.follow(table, value)), id, "input-output")
            require(KotlinCases.same(echo(value), value), id, "round-trip")
        }
    }

    // Text without a UTF-8 form never reaches the provider, and a provider that returns it fails its call.
    private fun verifyMalformedText() {
        val sent = failure { partner.echoText(KotlinCases.MALFORMED_TEXT) }
        val received = failure { partner.malformedText() }
        require(sent == PolyGlueStatus.InvalidArgument && received != PolyGlueStatus.Ok, "strings.string.invalid-encoding", "invalid-values")
    }

    private fun failure(operation: () -> Unit): PolyGlueStatus {
        try {
            operation()
        } catch (error: PolyGlueRuntimeError) {
            return error.status
        }

        return PolyGlueStatus.Ok
    }

    private fun require(condition: Boolean, id: String, usage: String) {
        check(condition) { "$id $usage kotlin->$provider returned another value" }
        Roster.passed(id, usage, "kotlin", provider)
    }
}
