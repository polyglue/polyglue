import Foundation
import Zoo

// A Swift dog conforms to the imported Dog protocol, which inherits Animal and Resident.
final class SwiftDog: NSObject, Dog {
    func name() throws -> String {
        "Bo"
    }

    func legs(result: UnsafeMutablePointer<Int32>) throws {
        result.pointee = 3
    }

    func bark(_ times: Int32) throws -> String {
        String(repeating: "yip", count: Int(times))
    }

    func formalName(_ formal: Bool) throws -> String {
        formal ? "Sir Bo" : "Bo"
    }
}

// Swift imports protocol inheritance, the call-only class hierarchy and the casts.
@main
struct ImportedZooCheck {
    static func main() throws {
        let keeper = try Keeper.create()
        let described = try keeper.describe(SwiftDog())
        precondition(described == "Bo has 3 legs yipyip")
        let title = try keeper.title(SwiftDog())
        precondition(title == "Sir Bo")

        let fido = try keeper.dog("Fido")
        let dog = try DogService.cast(fido)
        let barked = try dog?.bark(1)
        let catIsDog = try DogService.cast(try keeper.cat("Tom")) != nil
        precondition(barked == "woof" && !catIsDog)

        let square = try Square.create(2)
        let shape: Shape = square
        var measured = 0.0
        try keeper.measure(shape, result: &measured)
        var side = 0.0
        try Square.cast(try keeper.widest())?.side(result: &side)
        precondition(measured == 6 && side == 3)
        print("Imported Swift inheritance passed")
    }
}
