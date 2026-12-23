import Pairs

/// Exchanges objects and callbacks with a partner from Swift and records each passed case.
struct SwiftObjectConsumer {
    let partner: any ObjectPartner
    let recorder: SwiftRecorder

    func verify() throws {
        try verifyOwnObjects()
        try verifyCreatedObjects()
        try verifyInheritance()
        try verifyCallbacks()
    }

    // The caller implements these counters and the partner uses them.
    private func verifyOwnObjects() throws {
        let own = SwiftCounter(label: "till", start: 5)
        let other = SwiftCounter(label: "door", start: 50)
        try requireInput(try partner.useCounter(counter: own, amount: 2) == "till:7", "both-directions")
        try requireInput(own.total == 7 && other.total == 50, "identity")
        let echoed = try partner.echoCounter(counter: own)
        try requireRoundTrip(try echoed.add(amount: 3) == 10 && own.total == 10 && other.total == 50, "identity")
    }

    // The partner implements these counters and the caller uses them.
    private func verifyCreatedObjects() throws {
        let first = try partner.createCounter(label: "one", start: 1)
        let second = try partner.createCounter(label: "two", start: 100)
        try requireInput(try first.label() == "one" && second.label() == "two", "factory")
        try requireInput(try first.add(amount: 1) == 2 && second.add(amount: 1) == 101 && first.add(amount: 1) == 3, "multiple-objects")
        try requireRoundTrip(try partner.echoCounter(counter: first).add(amount: 1) == 4 && first.add(amount: 1) == 5, "factory")
        try requireRoundTrip(try partner.echoCounter(counter: second).add(amount: 1) == 102 && first.add(amount: 1) == 6, "multiple-objects")
        try requireRoundTrip(try partner.useCounter(counter: first, amount: 4) == "one:10" && first.add(amount: 1) == 11, "both-directions")
    }

    // A derived counter returns as its base, and a cast finds the derived interface again.
    private func verifyInheritance() throws {
        let own = SwiftNamedCounter(label: "desk", owner: "Ana")
        try requireInput(try partner.useNamed(counter: own, amount: 4) == "desk:Ana:4" && own.add(amount: 1) == 5, "inheritance")
        let created = try partner.createNamed(label: "safe", owner: "Bia")
        let echoed = try partner.echoNamed(counter: created)
        let shared = try echoed.add(amount: 6) == 6 && created.add(amount: 1) == 7
        let derived = try ServiceRegistry.cast(echoed, to: (any NamedCounter).self)
        let plain = try ServiceRegistry.cast(try partner.createCounter(label: "one", start: 1), to: (any NamedCounter).self)
        try requireRoundTrip(try shared && derived?.owner() == "Bia" && plain == nil, "inheritance")
    }

    private func verifyCallbacks() throws {
        let calls = SwiftCounter(label: "calls", start: 0)
        let step: @Sendable (Int32) throws -> Int32 = { value in
            _ = calls.add(amount: 1)
            return value + 10
        }

        let scoped = try partner.callScoped(step: step) == 36 && calls.total == 3
        try requireCallback(try scoped && partner.refusesLateStep() && calls.total == 3, "scoped")
        try partner.keep(step: step)
        let kept = try partner.callKept(value: 7) == 17 && calls.total == 4
        try partner.forget()
        try requireCallback(try kept && SwiftRecorder.failure { _ = try partner.callKept(value: 7) } != .ok && calls.total == 4, "retained")
        try requireCallback(try partner.callOnce(step: step, value: 1) && calls.total == 5, "one-shot")
        let created = try partner.createStep(amount: 20)
        try requireCallback(try created(2) == 22 && partner.callScoped(step: created) == 66, "return-values")
    }

    private func requireInput(_ condition: Bool, _ name: String) throws {
        try recorder.require(condition, "interfaces.interface.\(name)", "input-output")
    }

    private func requireRoundTrip(_ condition: Bool, _ name: String) throws {
        try recorder.require(condition, "interfaces.interface.\(name)", "round-trip")
    }

    private func requireCallback(_ condition: Bool, _ name: String) throws {
        try recorder.require(condition, "callbacks.callback.\(name)", "callback-and-stream")
    }
}
