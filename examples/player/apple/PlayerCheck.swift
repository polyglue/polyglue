import Foundation
import PlayerBindings
import PlayerCore
import PolyGlueNativeABI

/// The C++ core starts with its silent player, then Swift sets a real one. Swift and C++ control the same service, and Swift watches it change.
@main
enum PlayerCheck {
    static func main() async throws {
        try check(player_core_start())

        let player = try ServiceRegistry.get(MediaPlayer.self)
        var changes = try ServiceRegistry.observe(MediaPlayer.self).makeAsyncIterator()
        _ = await changes.next()

        try player.load(url: "file:///music/song.mp3")
        try player.play()
        let silent = try player.status()
        precondition(silent.playing && silent.length == 180, "The C++ silent player answers first")

        let tone = try ToneFile.write()
        try ServiceRegistry.set(MediaPlayer.self, SwiftMediaPlayer())
        _ = await changes.next()

        try check(tone.absoluteString.withCString { player_core_play($0) })
        let playing = try player.status()
        precondition(playing.playing && playing.url == tone.absoluteString && playing.length > 0.4, "C++ plays the URL on the Swift player")

        _ = await changes.next()
        var position = -1.0
        try check(player_core_position(&position))
        precondition(position >= 0, "C++ reads the Swift player's position")

        try player.setVolume(volume: 0.25)
        try player.pause()
        let paused = try player.status()
        precondition(!paused.playing && paused.volume == 0.25, "Swift reads the state it changed")

        try ServiceRegistry.clear(MediaPlayer.self)
        print("Swift media player passed")
    }

    private static func check(_ status: polyglue_status) throws {
        guard status == POLYGLUE_OK else {
            throw PolyGlueRuntimeError(status: status)
        }
    }
}
