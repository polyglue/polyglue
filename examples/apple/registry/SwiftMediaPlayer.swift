import AVFAudio
import Foundation
import PolyGlueNativeABI
import ServicesBindings

/// Plays audio with AVAudioPlayer. The player lives on the main actor, as AVFoundation expects.
@MainActor
final class SwiftMediaPlayer: MediaPlayer {
    private let source: URL
    private let player: AVAudioPlayer

    init(source: URL, data: Data) throws {
        self.source = source
        player = try AVAudioPlayer(data: data)

        guard player.prepareToPlay() else {
            throw PolyGlueRuntimeError(status: POLYGLUE_PROVIDER_FAILED)
        }
    }

    func play(url: String) async throws {
        guard url == source.absoluteString else {
            throw PolyGlueRuntimeError(status: POLYGLUE_INVALID_ARGUMENT)
        }

        guard player.play() else {
            throw PolyGlueRuntimeError(status: POLYGLUE_PROVIDER_FAILED)
        }
    }

    func pause() async throws {
        player.pause()
    }

    func stop() {
        player.stop()
    }
}
