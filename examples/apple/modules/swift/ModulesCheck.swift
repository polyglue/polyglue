import AppDomain
import AppRepository

// A Swift clock that the C++ repository keeps and calls.
final class SwiftClock: Clock, Sendable {
    func now() throws -> Int64 {
        41
    }
}

@main
struct ModulesCheck {
    static func expect(_ condition: Bool, _ message: String) {
        if !condition {
            fatalError(message)
        }
    }

    static func main() throws {
        let users = try Users.create(clock: SwiftClock())
        let user = try users.find(id: 7)
        expect(user.id == 7 && user.name == "user7", "A domain record crosses from C++ through the repository module")
        expect(try users.save(account: Account(owner: user, role: .admin)) == Role.admin, "A repository record carries a domain record and enum to C++")
        expect(try users.save(account: Account(owner: User(id: 1, name: ""), role: .admin)) == .member, "C++ reads the nested domain record")
        let renamed = try users.rename(users: [user, User(id: 2, name: "ana")], suffix: "!")
        expect(renamed.map(\.name) == ["user7!", "ana!"] && renamed.map(\.id) == [7, 2], "A list of domain records crosses the repository module in both directions")
        expect(try users.clock().now() == 41, "A domain interface implemented in Swift comes back through the repository module")
        expect(try users.stamp() == 42, "C++ calls the Swift clock it keeps")
        let counted: Score = try users.visit(score: TallyInt32(value: 80, visits: 2))
        expect(counted.value == 80 && counted.visits == 3, "A generic instance the domain module owns crosses through the repository module")
        let recounted = try users.recount(tally: TallyAccount(value: Account(owner: user, role: .member), visits: 4))
        expect(recounted.visits == 5 && recounted.value.owner.name == user.name, "The repository module creates an instance of the domain module's generic record")
        let last = try users.latest(history: TallyAccountList(value: [Account(owner: user, role: .member), Account(owner: user, role: .admin)], visits: 2))
        expect(last.visits == 2 && last.value?.role == .admin, "Instances over a list and an optional of records cross from Swift")
        expect(try users.latest(history: TallyAccountList(value: [], visits: 0)).value == nil, "An empty history has no latest account")
        let relayed = try users.relay(tally: TallyClock(value: SwiftClock(), visits: 1))
        expect(try relayed.visits == 2 && relayed.value.now() == SwiftClock().now(), "An instance over an interface reference carries a Swift clock through C++")
        print("Swift modules passed")
    }
}
