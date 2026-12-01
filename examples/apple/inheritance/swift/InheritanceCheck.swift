import ZooBindings

// A Swift animal that C++ reads through the base interface.
final class SwiftCat: Animal, Sendable {
    func name() throws -> String {
        "tom"
    }

    func legs() throws -> Int32 {
        4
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

        let favorite = try keeper.favorite()
        verify(favorite is Dog, "A C++ dog received as a name becomes a dog")
        try verify((favorite as? Dog)?.bark(times: 1) == "woof", "The downcast dog calls its own operation")

        let adopted = try keeper.adopt(named: SwiftCat())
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
}

@main
struct Main {
    static func main() throws {
        try InheritanceCheck.animals()
        try InheritanceCheck.shapes()
        print("Swift inheritance passed")
    }
}
