import AVFAudio
import Foundation
import PlayerBindings
import PolyGlueNativeABI
import Synchronization

/// Plays audio with AVAudioPlayer. Other languages call it from their own threads, so a mutex guards the player, and a ticker announces progress while it plays.
final class SwiftMediaPlayer: MediaPlayer, Sendable {
    private struct State {
        var url: String?
        var player: AVAudioPlayer?
        var ticker: Task<Void, Never>?
    }

    private let state = Mutex(State())

    func load(url: String) throws {
        guard let source = URL(string: url) else {
            throw PolyGlueRuntimeError(status: POLYGLUE_INVALID_ARGUMENT)
        }

        // The player is created inside the lock, so it never leaves the state it belongs to.
        try state.withLock { current in
            let player = try AVAudioPlayer(contentsOf: source)

            guard player.prepareToPlay() else {
                throw PolyGlueRuntimeError(status: POLYGLUE_PROVIDER_FAILED)
            }

            current.ticker?.cancel()
            current = State(url: url, player: player, ticker: nil)
        }

        try ServiceRegistry.notify(MediaPlayer.self)
    }

    func play() throws {
        let started = state.withLock { current in
            guard let player = current.player, player.play() else {
                return false
            }

            current.ticker?.cancel()
            current.ticker = Task { await Self.tick() }
            return true
        }

        guard started else {
            throw PolyGlueRuntimeError(status: POLYGLUE_INVALID_STATE)
        }

        try ServiceRegistry.notify(MediaPlayer.self)
    }

    func pause() throws {
        state.withLock { current in
            current.player?.pause()
            current.ticker?.cancel()
            current.ticker = nil
        }

        try ServiceRegistry.notify(MediaPlayer.self)
    }

    func seek(position: Double) throws {
        state.withLock { $0.player?.currentTime = position }
        try ServiceRegistry.notify(MediaPlayer.self)
    }

    func setVolume(volume: Float) throws {
        state.withLock { $0.player?.volume = volume }
        try ServiceRegistry.notify(MediaPlayer.self)
    }

    func status() throws -> PlayerStatus {
        state.withLock { current in
            let player = current.player
            return PlayerStatus(url: current.url, playing: player?.isPlaying ?? false, position: player?.currentTime ?? 0, length: player?.duration ?? 0, volume: player?.volume ?? 1)
        }
    }

    // Observers read the new position through status() after each tick.
    private static func tick() async {
        while !Task.isCancelled {
            try? await Task.sleep(for: .milliseconds(250))
            try? ServiceRegistry.notify(MediaPlayer.self)
        }
    }
}
