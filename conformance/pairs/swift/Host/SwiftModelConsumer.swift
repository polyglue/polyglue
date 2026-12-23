import Pairs

/// Calls every operation of a model partner from Swift and records each passed case. The Swift partner computes the expected answers.
struct SwiftModelConsumer {
    private static let largeCount: Int32 = 5000
    private static let orderCases = [
        "collections.array.empty", "collections.array.large", "collections.list.empty", "collections.list.large", "collections.list.duplicates", "collections.list.nested",
        "collections.set.empty", "collections.set.duplicates", "collections.map.empty", "collections.map.keys", "collections.map.nested",
        "named-types.record.nested", "named-types.record.defaults", "named-types.variant.payload", "named-types.variant.payload-free", "named-types.constant.value", "named-types.generic.instantiation",
    ]

    private let partner: any ModelPartner
    private let recorder: SwiftRecorder
    private let rules = SwiftModelPartner()
    private let plain = plainOrder()
    private let full = fullOrder()
    private let repeated = repeatedOrder()

    init(partner: any ModelPartner, recorder: SwiftRecorder) {
        self.partner = partner
        self.recorder = recorder
    }

    func verify() throws {
        try verifyFields()
        try verifyVariantsAndConstant()
        try verifyOrders()
        try verifyOptionalsAndResults()
    }

    private func verifyFields() throws {
        try run("collections.array.empty", plain.counts, next: partner.nextCounts, rule: rules.nextCounts, echo: partner.echoCounts)
        try run("collections.array.large", full.counts, next: partner.nextCounts, rule: rules.nextCounts, echo: partner.echoCounts)
        try run("collections.list.empty", plain.names, next: partner.nextNames, rule: rules.nextNames, echo: partner.echoNames)
        try run("collections.list.large", full.names, next: partner.nextNames, rule: rules.nextNames, echo: partner.echoNames)
        try run("collections.list.duplicates", repeated.names, next: partner.nextNames, rule: rules.nextNames, echo: partner.echoNames)
        try run("collections.list.nested", plain.rows, next: partner.nextRows, rule: rules.nextRows, echo: partner.echoRows)
        try run("collections.set.empty", plain.tags, next: partner.nextTags, rule: rules.nextTags, echo: partner.echoTags)
        try run("collections.set.duplicates", repeated.tags, next: partner.nextTags, rule: rules.nextTags, echo: partner.echoTags)
        try run("collections.map.empty", plain.prices, next: partner.nextPrices, rule: rules.nextPrices, echo: partner.echoPrices)
        try run("collections.map.keys", repeated.prices, next: partner.nextPrices, rule: rules.nextPrices, echo: partner.echoPrices)
        try run("collections.map.nested", plain.groups, next: partner.nextGroups, rule: rules.nextGroups, echo: partner.echoGroups)
        try run("named-types.record.defaults", plain, next: partner.nextOrder, rule: rules.nextOrder, echo: partner.echoOrder)
        try run("named-types.record.nested", full, next: partner.nextOrder, rule: rules.nextOrder, echo: partner.echoOrder)
        try run("", repeated, next: partner.nextOrder, rule: rules.nextOrder, echo: partner.echoOrder)
        try run("", plain.page, next: partner.nextPage, rule: rules.nextPage, echo: partner.echoPage)
        try run("named-types.generic.instantiation", full.page, next: partner.nextPage, rule: rules.nextPage, echo: partner.echoPage)
    }

    private func verifyVariantsAndConstant() throws {
        try run("named-types.variant.payload-free", .cash, next: partner.nextPayment, rule: rules.nextPayment, echo: partner.echoPayment)
        try run("named-types.variant.payload", .card("paid"), next: partner.nextPayment, rule: rules.nextPayment, echo: partner.echoPayment)
        try run("", .card("blue"), next: partner.nextPayment, rule: rules.nextPayment, echo: partner.echoPayment)
        try recorder.require(try partner.addLimit(value: 1) == limit + 1, "named-types.constant.value", "input-output")
        try recorder.require(try partner.addLimit(value: -limit) == 0, "named-types.constant.value", "round-trip")
    }

    // The orders hold every collection and model as a field, and here they are the elements of a list.
    private func verifyOrders() throws {
        let same = try partner.reversedOrders(value: [plain, full, repeated]) == [repeated, full, plain]

        for id in Self.orderCases {
            try recorder.require(same, id, "record-and-collection")
        }
    }

    private func verifyOptionalsAndResults() throws {
        try run("optional-result.optional.missing", nil, next: partner.nextNote, rule: rules.nextNote, echo: partner.echoNote)
        try run("", "", next: partner.nextNote, rule: rules.nextNote, echo: partner.echoNote)
        try run("optional-result.optional.present", "found", next: partner.nextNote, rule: rules.nextNote, echo: partner.echoNote)
        try run("optional-result.optional.nested", [nil, plain.buyer], next: partner.nextBuyers, rule: rules.nextBuyers, echo: partner.echoBuyers)
        try run("optional-result.result.success", .success("fine"), next: partner.nextOutcome, rule: rules.nextOutcome, echo: partner.echoOutcome)
        try run("", .failure(.low), next: partner.nextOutcome, rule: rules.nextOutcome, echo: partner.echoOutcome)
        try run("optional-result.result.error", .failure(.high), next: partner.nextOutcome, rule: rules.nextOutcome, echo: partner.echoOutcome)
        try run("", .failure("undone"), next: partner.nextDone, rule: rules.nextDone, echo: partner.echoDone, same: SwiftEquality.same)
        try run("optional-result.result.void-success", .success, next: partner.nextDone, rule: rules.nextDone, echo: partner.echoDone, same: SwiftEquality.same)
        try run("", .failure("closed"), next: partner.nextPages, rule: rules.nextPages, echo: partner.echoPages, same: SwiftEquality.same)
        try run("optional-result.result.nested", .success(full.page), next: partner.nextPages, rule: rules.nextPages, echo: partner.echoPages, same: SwiftEquality.same)
    }

    private func run<Value: Equatable>(_ id: String, _ value: Value, next: (Value) throws -> Value, rule: (Value) -> Value, echo: (Value) throws -> Value) throws {
        try run(id, value, next: next, rule: rule, echo: echo, same: ==)
    }

    private func run<Value>(_ id: String, _ value: Value, next: (Value) throws -> Value, rule: (Value) -> Value, echo: (Value) throws -> Value, same: (Value, Value) -> Bool) throws {
        try recorder.require(same(try next(value), rule(value)), id, "input-output")
        try recorder.require(same(try echo(value), value), id, "round-trip")
    }

    private static func plainOrder() -> Order {
        Order(buyer: Buyer(name: "Ana", level: .low), counts: [], names: [], rows: [[1, 2], [], [3]], tags: [], prices: [:], groups: ["first": [1, 2], "none": []], payment: .cash, page: BuyerPage(items: [], next: 0))
    }

    private static func fullOrder() -> Order {
        let order = plainOrder()
        let counts = ContiguousArray((0..<largeCount).map { $0 * -3 })
        let names = (0..<largeCount).map { "name \($0)" }
        let page = BuyerPage(items: [order.buyer, Buyer(name: "", level: .high)], next: 41)
        return Order(buyer: order.buyer, counts: counts, names: names, rows: order.rows, tags: order.tags, prices: order.prices, groups: order.groups, payment: order.payment, page: page)
    }

    private static func repeatedOrder() -> Order {
        let order = plainOrder()
        return Order(buyer: order.buyer, counts: order.counts, names: ["a", "b", "a"], rows: order.rows, tags: ["new", "old"], prices: ["": 1, "a b": -2, "caf\u{E9}": 3], groups: order.groups, payment: .card("paid"), page: order.page, copies: 3, note: "", limit: -limit)
    }
}
