import AVFAudio
import Foundation
import PolyGlueNativeABI

@MainActor
final class FlutterAudioPlayer: AudioPlayer {
    private var player: AVAudioPlayer?

    nonisolated init() {}

    func play(url: String) async throws {
        MainActor.preconditionIsolated()
        guard let source = URL(string: url), source.isFileURL else {
            throw PolyGlueRuntimeError(status: POLYGLUE_INVALID_ARGUMENT)
        }

        let next = try AVAudioPlayer(contentsOf: source)
        next.numberOfLoops = -1

        guard next.play(), next.isPlaying else {
            throw PolyGlueRuntimeError(status: POLYGLUE_PROVIDER_FAILED)
        }

        player?.stop()
        player = next
    }

    func pause() async throws {
        MainActor.preconditionIsolated()
        guard let player, player.isPlaying else {
            throw PolyGlueRuntimeError(status: POLYGLUE_INVALID_STATE)
        }

        player.pause()

        guard !player.isPlaying else {
            throw PolyGlueRuntimeError(status: POLYGLUE_PROVIDER_FAILED)
        }
    }
}
