import PlaybackBindings

// The Apple platform layer of the three-layer sample. It replaces the C++ layer and is replaced by the Dart layer.
final class FlutterPlaybackOwner: PlaybackOwner, Sendable {
    func owner() throws -> String {
        "swift"
    }
}
