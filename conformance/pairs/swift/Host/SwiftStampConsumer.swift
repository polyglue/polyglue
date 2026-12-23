import Pairs

/// Calls every operation of a stamp partner from Swift and records each passed case.
struct SwiftStampConsumer {
    let partner: any StampPartner
    let recorder: SwiftRecorder

    func verify() throws {
        try recorder.run(SwiftStampCases.dates, next: partner.nextDate, echo: partner.echoDate)
        try recorder.run(SwiftStampCases.timestamps, next: partner.nextTimestamp, echo: partner.echoTimestamp)
        try recorder.run(SwiftStampCases.durations, next: partner.nextDuration, echo: partner.echoDuration)
        try recorder.run(SwiftStampCases.uuids, next: partner.nextUuid, echo: partner.echoUuid)
        try recorder.run(SwiftStampCases.levels, next: partner.nextLevel, echo: partner.echoLevel)
        try recorder.run(SwiftStampCases.accesses, next: partner.nextAccess, echo: partner.echoAccess)
        try verifyBadges()
        try verifyRejections()
    }

    // Enums and flags travel as record fields and inside list elements.
    private func verifyBadges() throws {
        let low = SwiftStampCases.badges.entries[0].value
        let high = SwiftStampCases.badges.entries[1].value
        let next = try partner.nextBadge(value: low)
        let reversed = try partner.reversedBadges(value: [low, low, high])
        let same = next == high && reversed == [high, low, low]
        try recorder.require(same, "named-types.enum.members", "record-and-collection")
        try recorder.require(same, "named-types.flags.combined", "record-and-collection")
    }

    // Swift cannot build a date outside its range or an unknown enum value, an unknown flag never reaches the provider, and a provider that returns one fails its call.
    private func verifyRejections() throws {
        let refusesDate = (try? SwiftStampCases.distantDate()) == nil
        let receivedDate = try SwiftRecorder.failure { _ = try partner.distantDate() }
        try recorder.require(refusesDate && receivedDate != .ok, "time-uuid.date.out-of-range", "invalid-values")
        let refusesLevel = (try? SwiftStampCases.unknownLevel()) == nil
        let receivedLevel = try SwiftRecorder.failure { _ = try partner.unknownLevel() }
        try recorder.require(refusesLevel && receivedLevel != .ok, "named-types.enum.unknown-value", "invalid-values")
        let sentAccess = try SwiftRecorder.failure { _ = try partner.echoAccess(value: SwiftStampCases.unknownAccess) }
        let receivedAccess = try SwiftRecorder.failure { _ = try partner.unknownAccess() }
        try recorder.require(sentAccess == .invalidArgument && receivedAccess != .ok, "named-types.flags.unknown-bits", "invalid-values")
    }
}
