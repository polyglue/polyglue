import Geo
import Maps

// Picks the last marker of the board and makes markers that count their own taps.
final class LastMarkerPicker: MarkerPicker, Swift.Sendable {
    func pick(markers: [Marker]) throws -> Marker {
        guard let last = markers.last else {
            throw CheckFailure(what: "the board has no marker")
        }

        return last
    }

    func create(title: Swift.String) async throws -> Marker {
        let taps = TapCounter()
        return Marker(title: title) { taps.count() }
    }
}
