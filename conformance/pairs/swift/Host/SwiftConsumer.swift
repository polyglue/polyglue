import Pairs

/// Calls every operation of a partner from Swift and records each passed case.
struct SwiftConsumer {
    let partner: any Partner
    let recorder: SwiftRecorder

    func verify() throws {
        try recorder.run(SwiftCases.booleans, next: partner.nextBool, echo: partner.echoBool)
        try recorder.run(SwiftCases.int8, next: partner.nextInt8, echo: partner.echoInt8)
        try recorder.run(SwiftCases.int16, next: partner.nextInt16, echo: partner.echoInt16)
        try recorder.run(SwiftCases.int32, next: partner.nextInt32, echo: partner.echoInt32)
        try recorder.run(SwiftCases.int64, next: partner.nextInt64, echo: partner.echoInt64)
        try recorder.run(SwiftCases.uint8, next: partner.nextUint8, echo: partner.echoUint8)
        try recorder.run(SwiftCases.uint16, next: partner.nextUint16, echo: partner.echoUint16)
        try recorder.run(SwiftCases.uint32, next: partner.nextUint32, echo: partner.echoUint32)
        try recorder.run(SwiftCases.uint64, next: partner.nextUint64, echo: partner.echoUint64)
        try recorder.run(SwiftCases.float32, next: partner.nextFloat32, echo: partner.echoFloat32)
        try recorder.run(SwiftCases.float64, next: partner.nextFloat64, echo: partner.echoFloat64)
        try recorder.run(SwiftCases.texts, next: partner.nextText, echo: partner.echoText)
        try recorder.run(SwiftCases.bytes, next: partner.nextBytes, echo: partner.echoBytes)
        try verifyMalformedText()
    }

    // Swift cannot build text without a UTF-8 form, and a provider that returns it fails its call.
    private func verifyMalformedText() throws {
        let refused = (try? SwiftCases.malformedText()) == nil
        let received = try SwiftRecorder.failure { _ = try partner.malformedText() }
        try recorder.require(refused && received != .ok, "strings.string.invalid-encoding", "invalid-values")
    }
}
