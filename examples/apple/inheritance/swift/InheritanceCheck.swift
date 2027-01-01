import PolyGlue
import Zoo

// A Swift animal that C++ reads through the base interface.
final class SwiftCat: Animal, Sendable {
    func name() throws -> String {
        "tom"
    }

    func name(formal: Bool) throws -> String {
        formal ? "Sir tom" : try name()
    }

    func legs() throws -> Int32 {
        4
    }
}

// A Swift night feeder. Passed or stored as a feeder, it still binds as a night feeder, so C++ casts it down.
final class SwiftNightFeeder: NightFeeder {
    func feed(grams: Int32) async throws -> Int32 {
        grams * 3
    }

    func lamp() async throws -> String {
        "lit"
    }

    func shift() throws -> Int32 {
        2
    }
}

// A Swift aviary is a resident, a synchronous interface, so it answers its name at once and sings asynchronously.
final class SwiftAviary: Aviary {
    func name() throws -> String {
        "aviary"
    }

    func sing() async throws -> String {
        "tweet"
    }
}

enum InheritanceCheck {
    static func verify(_ condition: Bool, _ message: String) {
        guard condition else {
            fatalError(message)
        }
    }

    static func animals() throws {
        let keeper = try Keeper.create()
        try verify(keeper.describe(animal: SwiftCat()) == "tom has 4 legs", "C++ reads a Swift animal through its base interface")

        let dog = try keeper.dog()
        try verify(dog.bark(times: 2) == "woof woof", "Swift calls the C++ dog")
        try verify(keeper.describe(animal: dog) == "rex has 4 legs", "A C++ dog upcasts to the animal protocol")
        try verify(dog.name(formal: true) == "Sir rex" && dog.name() == "rex", "Swift calls both names of the C++ dog")
        try verify(keeper.title(animal: SwiftCat()) == "Sir tom" && keeper.title(animal: dog) == "Sir rex", "C++ calls the overload of an inherited operation in either language")

        let favorite = try keeper.favorite()
        verify(favorite is Dog, "A C++ dog received as a name becomes a dog")
        try verify((favorite as? Dog)?.bark(times: 1) == "woof", "The downcast dog calls its own operation")

        let adopted = try keeper.adopt(resident: SwiftCat())
        verify(!(adopted is Dog), "A Swift cat never becomes a dog")
        try verify((adopted as? any Animal)?.legs() == 4, "A Swift cat bound as an animal keeps its animal view")
        try verify(adopted.name() == "tom", "The adopted cat keeps its name")
    }

    static func shapes() throws {
        let square = try Shape.square(side: 3)
        try verify(square.area() == 9, "A square answers through the shape class")
        try verify((square as? Square)?.side() == 3, "A C++ square received as a shape becomes a square")

        let plain = try Shape.plain(area: 5)
        verify(!(plain is Square), "A plain shape never becomes a square")
        try verify(plain.area() == 5, "A plain shape answers its area")
    }

    // Interfaces with async operations inherit: a derived reference runs the async operations it inherits, and a derived implementation keeps its view when it crosses or is stored as a base.
    static func feeders() async throws {
        let keeper = try Keeper.create()
        let cppFeeder = try keeper.nightFeeder()
        try await verify(cppFeeder.feed(grams: 5) == 10, "A C++ night feeder runs the feeding it inherits")
        try await verify(cppFeeder.lamp() == "on" && cppFeeder.shift() == 3, "A C++ night feeder runs its own operations")
        let asFeeder: any Feeder = cppFeeder
        try verify((asFeeder as? any NightFeeder)?.shift() == 3, "A C++ night feeder held as a feeder casts back")
        try verify(keeper.isNightFeeder(feeder: SwiftNightFeeder()), "A Swift night feeder passed as a feeder binds as a night feeder")

        try ServiceRegistry.set((any Feeder).self, SwiftNightFeeder())
        let stored = try ServiceRegistry.get((any Feeder).self)
        try await verify(stored.feed(grams: 4) == 12, "A Swift night feeder stored as a feeder runs its inherited operation through C++")
        try await verify(ServiceRegistry.cast(stored, to: (any NightFeeder).self)?.lamp() == "lit", "A Swift night feeder stored as a feeder casts back")
        try ServiceRegistry.clear((any Feeder).self)

        try verify(keeper.isAviary(resident: SwiftAviary()) && !keeper.isAviary(resident: SwiftCat()), "A Swift aviary passed as a resident binds as an aviary")
        try ServiceRegistry.set((any Resident).self, SwiftAviary())
        let resident = try ServiceRegistry.get((any Resident).self)
        try await verify(ServiceRegistry.cast(resident, to: (any Aviary).self)?.sing() == "tweet", "A Swift aviary stored as a resident keeps its async operation")
        try ServiceRegistry.clear((any Resident).self)
    }
}

@main
struct Main {
    static func main() async throws {
        try InheritanceCheck.animals()
        try InheritanceCheck.shapes()
        try await InheritanceCheck.feeders()
        print("Swift inheritance passed")
    }
}
