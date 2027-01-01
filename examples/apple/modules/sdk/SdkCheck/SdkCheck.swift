import AccountsSdk

final class SdkClock: Clock, Sendable {
    func now() throws -> Int64 {
        7
    }
}

@main
struct SdkCheck {
    static func main() throws {
        let user = try Users.create(clock: SdkClock()).find(id: 7)
        precondition(user.id == 7 && user.name == "user7", "The SDK reaches C++ through the generated targets")
        print("Swift SDK passed")
    }
}
