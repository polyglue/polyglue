import Maps

// Converts between the app's Marker and the interface other languages tap it through, and rejects a marker without a title in both directions.
enum MarkerAdapter {
    static func toRepresentation(_ value: Marker) throws -> any MarkerHandle & Swift.Sendable {
        _ = try validated(value.title)
        return AppMarkerHandle(marker: value)
    }

    static func fromRepresentation(_ value: any MarkerHandle & Swift.Sendable) throws -> Marker {
        Marker(title: try validated(value.title())) { try value.tap() }
    }

    private static func validated(_ title: Swift.String) throws -> Swift.String {
        guard !title.isEmpty else {
            throw MapError.untitledMarker
        }

        return title
    }
}
