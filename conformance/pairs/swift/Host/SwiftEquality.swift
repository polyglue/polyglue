import Pairs
import PolyGlue
import Roads
import Units

/// Compares the values that have no `==` of their own: the results of PolyGlue, and the records that hold a class of the app, whose equality PolyGlue does not know.
enum SwiftEquality {
    static func same(_ left: PolyGlueResult<Void, String>, _ right: PolyGlueResult<Void, String>) -> Bool {
        switch (left, right) {
        case (.success, .success):
            true
        case (.failure(let first), .failure(let second)):
            first == second
        default:
            false
        }
    }

    static func same(_ left: PolyGlueResult<BuyerPage, String>, _ right: PolyGlueResult<BuyerPage, String>) -> Bool {
        switch (left, right) {
        case (.success(let first), .success(let second)):
            first == second
        case (.failure(let first), .failure(let second)):
            first == second
        default:
            false
        }
    }

    static func same(_ left: Span, _ right: Span) -> Bool {
        left.start == right.start && left.length == right.length
    }

    static func same(_ left: Road, _ right: Road) -> Bool {
        left.name == right.name && same(left.span, right.span)
    }

    static func same(_ left: Journey, _ right: Journey) -> Bool {
        same(left.way, right.way) && left.rail.gauge == right.rail.gauge && same(left.rail.span, right.rail.span) && left.total == right.total
    }
}
