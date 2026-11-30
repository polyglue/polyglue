import AVFAudio
import Foundation
import PlaybackBindings
import PolyGlueNativeABI

@MainActor
final class AppleAudioPlayer: AudioPlayer {
    private let source: URL
    private let player: AVAudioPlayer

    init(source: URL, data: Data) throws {
        self.source = source
        player = try AVAudioPlayer(data: data)
        player.numberOfLoops = -1

        guard player.prepareToPlay() else {
            throw PolyGlueRuntimeError(status: POLYGLUE_PROVIDER_FAILED)
        }
    }

    func play(url: String) async throws {
        MainActor.preconditionIsolated()
        await Task.yield()

        guard url == source.absoluteString else {
            throw PolyGlueRuntimeError(status: POLYGLUE_INVALID_ARGUMENT)
        }

        guard player.play(), player.isPlaying else {
            throw PolyGlueRuntimeError(status: POLYGLUE_PROVIDER_FAILED)
        }
    }

    func pause() async throws {
        MainActor.preconditionIsolated()
        guard player.isPlaying else {
            throw PolyGlueRuntimeError(status: POLYGLUE_INVALID_STATE)
        }

        player.pause()

        guard !player.isPlaying else {
            throw PolyGlueRuntimeError(status: POLYGLUE_PROVIDER_FAILED)
        }
    }

    func stop() {
        player.stop()
    }
}
