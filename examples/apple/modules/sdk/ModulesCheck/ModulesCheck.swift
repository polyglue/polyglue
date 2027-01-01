import AppDomain
import AppRepository
import Foundation
import PolyGlue

// A Swift clock that the C++ repository keeps and calls.
final class SwiftClock: Clock, Sendable {
    func now() throws -> Int64 {
        41
    }
}

// A Swift stopwatch. It inherits the domain clock, so it keeps its elapsed time when it crosses as a clock.
final class SwiftStopwatch: Stopwatch {
    func now() throws -> Int64 {
        90
    }

    func elapsed() throws -> Int64 {
        9
    }
}

@main
struct ModulesCheck {
    static func expect(_ condition: Bool, _ message: String) {
        if !condition {
            fatalError(message)
        }
    }

    // A WeakRef to the domain agenda crosses the repository module and locks only while Swift still holds the agenda.
    static func verifyWeakAgenda(_ users: Users) throws {
        try remember(users)
        expect(try users.recall().lock() == nil, "A remembered agenda does not keep the planner alive")
    }

    static func remember(_ users: Users) throws {
        let agenda = try users.planner()
        try users.remember(agenda: PolyGlueWeakRef(agenda))
        expect(try users.recall().lock()?.today() == 3, "A WeakRef to a domain agenda locks while Swift holds it")
    }

    static func main() throws {
        let users = try Users.create(clock: SwiftClock())
        let user = try users.find(id: 7)
        expect(user.id == 7 && user.name == "user7", "A domain record crosses from C++ through the repository module")
        expect(try users.save(account: Account(owner: user, role: .admin)) == Role.admin, "A repository record carries a domain record and enum to C++")
        expect(try users.save(account: Account(owner: User(id: 1, name: ""), role: .admin)) == .member, "C++ reads the nested domain record")
        expect(try users.check(account: Account(owner: user, role: .admin)) == .success(7), "A Result with an enum error of the domain module carries its value")
        expect(try users.check(account: Account(owner: User(id: 1, name: ""), role: .member)) == .failure(.member), "A Result carries an enum error of the domain module")
        let renamed = try users.rename(users: [user, User(id: 2, name: "ana")], suffix: "!")
        expect(renamed.map(\.name) == ["user7!", "ana!"] && renamed.map(\.id) == [7, 2], "A list of domain records crosses the repository module in both directions")
        expect(try users.clock().now() == 41, "A domain interface implemented in Swift comes back through the repository module")
        expect(try users.stamp() == 42, "C++ calls the Swift clock it keeps")
        let counted: Score = try users.visit(score: Score(value: 80, visits: 2))
        expect(counted.value == 80 && counted.visits == 3, "A generic instance the domain module owns crosses through the repository module")
        let recounted = try users.recount(tally: TallyAccount(value: Account(owner: user, role: .member), visits: 4))
        expect(recounted.visits == 5 && recounted.value.owner.name == user.name, "The repository module creates an instance of the domain module's generic record")
        let last = try users.latest(history: TallyListAccount(value: [Account(owner: user, role: .member), Account(owner: user, role: .admin)], visits: 2))
        expect(last.visits == 2 && last.value?.role == .admin, "Instances over a list and an optional of records cross from Swift")
        expect(try users.latest(history: TallyListAccount(value: [], visits: 0)).value == nil, "An empty history has no latest account")
        let relayed = try users.relay(tally: TallyClock(value: SwiftClock(), visits: 1))
        expect(try relayed.visits == 2 && relayed.value.now() == SwiftClock().now(), "An instance over an interface reference carries a Swift clock through C++")
        let stamped = try users.stamp(tally: TallyDataRef(value: PolyGlueData.copy(Data([1, 2, 3])), visits: 1))
        expect(try stamped.visits == 2 && stamped.value.bytes() == Data([1, 2, 3]), "An instance over a DataRef carries Swift bytes through C++")
        let stopwatch = try users.stopwatch()
        expect(try stopwatch.elapsed() == 5 && users.elapsed(clock: stopwatch) == 5, "A C++ stopwatch inherits the domain clock")
        expect(try users.elapsed(clock: SwiftStopwatch()) == 9 && users.elapsed(clock: SwiftClock()) == -1, "A Swift stopwatch passed as a domain clock casts down in C++")
        let rewound = try users.rewind(clock: stopwatch)
        expect(try ServiceRegistry.cast(rewound, to: Stopwatch.self)?.elapsed() == 5, "A stopwatch the domain module returns as a clock casts back")
        expect(try ServiceRegistry.cast(users.rewind(clock: SwiftClock()), to: Stopwatch.self) == nil, "A plain clock is not a stopwatch")
        try ServiceRegistry.set(Clock.self, SwiftStopwatch())
        expect(try ServiceRegistry.cast(ServiceRegistry.get(Clock.self), to: Stopwatch.self)?.elapsed() == 9, "A Swift stopwatch stored as the domain clock keeps its derived interface")
        try ServiceRegistry.clear(Clock.self)
        let agenda = try users.planner()
        expect(try agenda.today() == 3 && ServiceRegistry.cast(agenda, to: Planner.self)?.week() == 12, "A C++ planner returned as a domain agenda casts to its call-only class")
        try verifyWeakAgenda(users)
        print("Swift modules passed")
    }
}
