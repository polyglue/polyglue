package conformance.pairs.kotlin

import polyglue.support.PolyGlueStatus

/** Calls every operation of a partner from Kotlin and records each passed case. */
internal class KotlinConsumer(private val partner: Partner, provider: String) {
    private val recorder = KotlinRecorder(provider)

    fun verify() {
        recorder.run(KotlinCases.booleans, partner::nextBool, partner::echoBool)
        recorder.run(KotlinCases.int8, partner::nextInt8, partner::echoInt8)
        recorder.run(KotlinCases.int16, partner::nextInt16, partner::echoInt16)
        recorder.run(KotlinCases.int32, partner::nextInt32, partner::echoInt32)
        recorder.run(KotlinCases.int64, partner::nextInt64, partner::echoInt64)
        recorder.run(KotlinCases.uint8, partner::nextUint8, partner::echoUint8)
        recorder.run(KotlinCases.uint16, partner::nextUint16, partner::echoUint16)
        recorder.run(KotlinCases.uint32, partner::nextUint32, partner::echoUint32)
        recorder.run(KotlinCases.uint64, partner::nextUint64, partner::echoUint64)
        recorder.run(KotlinCases.float32, partner::nextFloat32, partner::echoFloat32)
        recorder.run(KotlinCases.float64, partner::nextFloat64, partner::echoFloat64)
        recorder.run(KotlinCases.texts, partner::nextText, partner::echoText)
        recorder.run(KotlinCases.bytes, partner::nextBytes, partner::echoBytes)
        verifyMalformedText()
    }

    // Text without a UTF-8 form never reaches the provider, and a provider that returns it fails its call.
    private fun verifyMalformedText() {
        val sent = recorder.failure { partner.echoText(KotlinCases.MALFORMED_TEXT) }
        val received = recorder.failure { partner.malformedText() }
        recorder.require(sent == PolyGlueStatus.InvalidArgument && received != PolyGlueStatus.Ok, "strings.string.invalid-encoding", "invalid-values")
    }
}
