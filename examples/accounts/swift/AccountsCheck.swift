import AccountsDomain
import AccountsRepository

// Signs in and works through every repository operation from Swift, awaiting the C++ implementation.
@main
struct AccountsCheck {
    static func expect(_ condition: Bool, _ what: String) throws {
        guard condition else {
            throw CheckFailure(what: what)
        }
    }

    static func main() async throws {
        let auth = try Auth.create()
        let ana = User(id: 1, name: "Ana", email: "ana@example.com", loggedIn: true, status: .active)
        try expect(try await auth.login(username: "ana", password: "correct-horse") == .success(ana), "the signed in user")
        try expect(try await auth.login(username: "ana", password: "wrong") == .failure(.invalidCredentials), "a wrong password is refused")

        let repository = try UserRepository.shared()
        try await repository.deleteAll()
        try expect(try await repository.count() == 0, "an empty repository")
        try expect(try await repository.save(user: ana) == ana, "the saved user")
        let others = [User(id: 2, name: "Bruno"), User(id: 3, name: "Carla", email: "carla@example.com", status: .blocked)]
        try expect(try await repository.saveAll(users: others) == others, "the saved list")
        try expect(try await repository.count() == 3, "three users")
        try expect(try await repository.findAll().count == 3, "every user")
        try expect(try await repository.findByStatus(status: .blocked).map(\.name) == ["Carla"], "the blocked users")
        try expect(try await repository.findById(id: 2) == User(id: 2, name: "Bruno", email: nil, loggedIn: false, status: .active), "a user found by id with its defaults")
        try expect(try await repository.findById(id: 9) == nil, "a missing user")
        try expect(try await repository.exists(id: 3), "an existing user")
        try expect(try await repository.delete(id: 3), "a removed user")
        try expect(!(try await repository.delete(id: 3)), "a user removed twice")
        try expect(!(try await repository.exists(id: 3)), "a removed user is gone")
        try await repository.deleteAll()
        try expect(try await repository.count() == 0, "a cleared repository")

        // A detached task runs on another thread of the cooperative pool and calls the same objects.
        let counted = try await Task.detached { try await UserRepository.shared().count() }.value
        try expect(counted == 0, "a count from a worker thread")
        print("Swift accounts passed")
    }
}
