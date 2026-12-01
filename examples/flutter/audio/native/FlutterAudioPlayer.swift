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
            throw PolyGlueRuntimeError(.invalidArgument)
        }

        let next = try AVAudioPlayer(contentsOf: source)
        next.numberOfLoops = -1

        guard next.play(), next.isPlaying else {
            throw PolyGlueRuntimeError(.providerFailed)
        }

        player?.stop()
        player = next
    }

    func pause() async throws {
        MainActor.preconditionIsolated()
        guard let player, player.isPlaying else {
            throw PolyGlueRuntimeError(.invalidState)
        }

        player.pause()

        guard !player.isPlaying else {
            throw PolyGlueRuntimeError(.providerFailed)
        }
    }
}
