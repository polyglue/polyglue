import Atlas
import Foundation
import Synchronization

// Each call passes two arguments of one type with distinct values, so a swapped order changes the result.
@main
struct SignaturesCheck {
    static func main() async throws {
        let survey = try Survey.create(name: "north")
        let located = try survey.locate(row: 3, column: 7)
        let named = try survey.name(prefix: "<", suffix: ">")
        precondition(located == 3007, "locate keeps the row before the column")
        precondition(named == "<<north>>", "name keeps the prefix before the suffix")

        let harbor = Place(name: "harbor", row: 2, column: 5, terrain: .water)
        let ridge = Place(name: "ridge", row: 4, column: 1, terrain: .land)
        let noted = try survey.add(place: harbor, note: "deep")
        let unnoted = try survey.add(place: ridge, note: nil)
        let water = try survey.places(terrain: .water, limit: 5)
        precondition(noted == 200_504, "add keeps the place fields and the note in order")
        precondition(unnoted == 400_099, "add reads an absent note")
        precondition(water == [harbor], "places filters by terrain and keeps the limit")

        let rows = Mutex<[Int32]>([])
        let visited = try survey.visit(visitor: { place in
            rows.withLock { $0.append(place.row) }
            return true
        }, limit: 1)
        precondition(visited == 1 && rows.withLock { $0 } == [2], "visit keeps the visitor before the limit")

        let distance = try await survey.distance(from: harbor, to: ridge)
        precondition(abs(distance - atan2(2.0, -4.0)) < 1e-12, "distance keeps the start before the end")

        let tallied = try survey.tally(status: 1, result: 2, details: 3)
        precondition(tallied == 123, "tally keeps parameters named like generated locals")

        let marked = try await Survey.mark(state: 4, free: true, operation: "ab")
        precondition(marked == 2041, "mark keeps parameters named like generated locals")
        print("Swift signatures passed")
    }
}
