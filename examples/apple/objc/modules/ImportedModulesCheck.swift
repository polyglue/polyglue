import Foundation
import Kitchen
import Pantry

// Swift imports the kitchen module, whose declarations use the records, enums and flags of the pantry module.
@main
struct ImportedModulesCheck {
    static func main() throws {
        try autoreleasepool {
            let kitchen = try Kitchen.create()
            let flour = Item(name: "flour", grams: 100)
            let cooked = try kitchen.cook(Portion.make(item: flour, measure: .Gram, diet: .Vegan, extras: [], configure: nil))
            precondition(cooked.item.grams == 200 && cooked.measure == .Piece && cooked.diet == [.Vegan, .Gluten] && cooked.extras.count == 1)

            let scale = try kitchen.scale()
            var weight: Int32 = 0
            try kitchen.weigh(scale, item: flour, result: &weight)
            precondition(weight == 1050)
            let counted = try kitchen.visit(TallyInt32(value: 80, visits: 2))
            precondition(counted.value == 80 && counted.visits == 3)
            let recounted = try kitchen.recount(TallyPortion(value: Portion.make(item: flour, measure: .Gram, diet: .Vegan, extras: [], configure: nil), visits: 4))
            precondition(recounted.visits == 5 && recounted.value.item.grams == 100)
            let last = try kitchen.latest(TallyListPortion(value: [cooked], visits: 2))
            precondition(last.visits == 2 && last.value?.item.grams == 200)
            print("Imported Swift linked modules passed")
        }
    }
}
