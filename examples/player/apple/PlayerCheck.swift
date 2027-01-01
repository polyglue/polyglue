import Foundation
import Player
import PolyGlue

/// The C++ core starts with its silent player, then Swift sets a real one. Swift and C++ control the same service.
@main
enum PlayerCheck {
    static func main() throws {
        try PlayerCore.start()

        let player = try ServiceRegistry.get(MediaPlayer.self)

        try player.load(url: "file:///music/song.mp3")
        try player.play()
        let silent = try player.status()
        precondition(silent.playing && silent.length == 180, "The C++ silent player answers first")

        let tone = try ToneFile.write()
        try ServiceRegistry.set(MediaPlayer.self, SwiftMediaPlayer())

        try PlayerCore.play(url: tone.absoluteString)
        let playing = try player.status()
        precondition(playing.playing && playing.url == tone.absoluteString && playing.length > 0.4, "C++ plays the URL on the Swift player")

        let position = try PlayerCore.position()
        precondition(position >= 0, "C++ reads the Swift player's position")

        try player.setVolume(volume: 0.25)
        try player.pause()
        let paused = try player.status()
        precondition(!paused.playing && paused.volume == 0.25, "Swift reads the state it changed")

        try ServiceRegistry.clear(MediaPlayer.self)
        print("Swift media player passed")
    }
}
