import Pairs
import PolyGlue

/// The partner that Swift implements for collections, records, variants, optional values and results.
final class SwiftModelPartner: ModelPartner, Sendable {
    func nextCounts(value: [Int32]) -> [Int32] {
        value.reversed() + [9]
    }

    func nextNames(value: [String]) -> [String] {
        value.reversed() + ["end"]
    }

    func nextRows(value: [[Int32]]) -> [[Int32]] {
        value.reversed() + [[9]]
    }

    func nextTags(value: Set<String>) -> Set<String> {
        value.union(["new"])
    }

    func nextPrices(value: [String: Int32]) -> [String: Int32] {
        value.mapValues { $0 + 1 }
    }

    func nextGroups(value: [String: [Int32]]) -> [String: [Int32]] {
        value.mapValues { $0.reversed() + [9] }
    }

    func nextPayment(value: Payment) -> Payment {
        switch value {
        case .cash:
            .card("paid")
        case .card("paid"):
            .cash
        case .card:
            value
        }
    }

    func nextPage(value: BuyerPage) -> BuyerPage {
        BuyerPage(items: value.items + [Buyer(name: "last", level: .high)], next: value.next + 1)
    }

    func nextOrder(value: Order) -> Order {
        let counts = nextCounts(value: value.counts)
        let names = nextNames(value: value.names)
        let rows = nextRows(value: value.rows)
        let tags = nextTags(value: value.tags)
        let prices = nextPrices(value: value.prices)
        let groups = nextGroups(value: value.groups)
        let payment = nextPayment(value: value.payment)
        let page = nextPage(value: value.page)
        return Order(buyer: value.buyer, counts: counts, names: names, rows: rows, tags: tags, prices: prices, groups: groups, payment: payment, page: page)
    }

    func reversedOrders(value: [Order]) -> [Order] {
        value.reversed()
    }

    func addLimit(value: Int32) -> Int32 {
        value + limit
    }

    func nextNote(value: String?) -> String? {
        switch value {
        case nil:
            "found"
        case "found":
            nil
        default:
            value
        }
    }

    func nextBuyers(value: [Buyer?]) -> [Buyer?] {
        value.reversed() + [nil]
    }

    func nextOutcome(value: Result<String, Level>) -> Result<String, Level> {
        switch value {
        case .success("fine"):
            .failure(.high)
        case .failure(.high):
            .success("fine")
        default:
            value
        }
    }

    func nextDone(value: PolyGlueResult<Void, String>) -> PolyGlueResult<Void, String> {
        switch value {
        case .success:
            .failure("undone")
        case .failure("undone"):
            .success(())
        case .failure:
            value
        }
    }

    func nextPages(value: PolyGlueResult<BuyerPage, String>) -> PolyGlueResult<BuyerPage, String> {
        switch value {
        case .success(let page):
            .success(nextPage(value: page))
        case .failure:
            value
        }
    }

    func echoCounts(value: [Int32]) -> [Int32] {
        value
    }

    func echoNames(value: [String]) -> [String] {
        value
    }

    func echoRows(value: [[Int32]]) -> [[Int32]] {
        value
    }

    func echoTags(value: Set<String>) -> Set<String> {
        value
    }

    func echoPrices(value: [String: Int32]) -> [String: Int32] {
        value
    }

    func echoGroups(value: [String: [Int32]]) -> [String: [Int32]] {
        value
    }

    func echoPayment(value: Payment) -> Payment {
        value
    }

    func echoPage(value: BuyerPage) -> BuyerPage {
        value
    }

    func echoOrder(value: Order) -> Order {
        value
    }

    func echoNote(value: String?) -> String? {
        value
    }

    func echoBuyers(value: [Buyer?]) -> [Buyer?] {
        value
    }

    func echoOutcome(value: Result<String, Level>) -> Result<String, Level> {
        value
    }

    func echoDone(value: PolyGlueResult<Void, String>) -> PolyGlueResult<Void, String> {
        value
    }

    func echoPages(value: PolyGlueResult<BuyerPage, String>) -> PolyGlueResult<BuyerPage, String> {
        value
    }
}
