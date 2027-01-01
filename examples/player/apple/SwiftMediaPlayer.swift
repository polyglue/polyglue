import AVFAudio
import Foundation
import Player
import PolyGlue
import Synchronization

/// Plays audio with AVAudioPlayer. Other languages call it from their own threads, so a mutex guards the player.
final class SwiftMediaPlayer: MediaPlayer, Sendable {
    private struct State {
        var url: String?
        var player: AVAudioPlayer?
        var volume: Float = 1
    }

    private let state = Mutex(State())

    func load(url: String) throws {
        guard let source = URL(string: url) else {
            throw PolyGlueRuntimeError(.invalidArgument)
        }

        // The player is created inside the lock, so it never leaves the state it belongs to.
        try state.withLock { current in
            let player = try AVAudioPlayer(contentsOf: source)

            guard player.prepareToPlay() else {
                throw PolyGlueRuntimeError(.providerFailed)
            }

            player.volume = current.volume
            current.url = url
            current.player = player
        }
    }

    func play() throws {
        let started = state.withLock { $0.player?.play() ?? false }

        guard started else {
            throw PolyGlueRuntimeError(.invalidState)
        }
    }

    func pause() {
        state.withLock { $0.player?.pause() }
    }

    func seek(position: Double) {
        state.withLock { $0.player?.currentTime = position }
    }

    func setVolume(volume: Float) {
        state.withLock { current in
            current.volume = volume
            current.player?.volume = volume
        }
    }

    func status() -> PlayerStatus {
        state.withLock { current in
            let player = current.player
            return PlayerStatus(url: current.url, playing: player?.isPlaying ?? false, position: player?.currentTime ?? 0, length: player?.duration ?? 0, volume: current.volume)
        }
    }
}
