import Maps

// Lets other languages reach a marker of the app.
final class AppMarkerHandle: MarkerHandle, Swift.Sendable {
    private let marker: Marker

    init(marker: Marker) {
        self.marker = marker
    }

    func title() throws -> Swift.String {
        marker.title
    }

    func tap() throws -> Swift.Int32 {
        try marker.tap()
    }
}
