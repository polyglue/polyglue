import Dispatch
import Foundation
import Playback
import PolyGlue

@main
enum AudioCheck {
    @MainActor
    static func main() async throws {
        let source = FileManager.default.temporaryDirectory.appendingPathComponent("polyglue-tone.wav")
        let player = try AppleAudioPlayer(source: source, data: wave())
        defer { player.stop() }

        try ServiceRegistry.set(AudioPlayer.self, player)

        let url = source.absoluteString
        try await onWorker { try PlaybackFixture.play(url: url) }
        try await onWorker { try PlaybackFixture.pause() }

        do {
            try await onWorker { try PlaybackFixture.play(url: "") }
            preconditionFailure("Expected an empty URL to fail")
        } catch let error as PolyGlueRuntimeError {
            precondition(error.status == .invalidArgument)
        }

        try ServiceRegistry.clear(AudioPlayer.self)
        print("Swift async playback passed")
    }

    // C++ waits for the Swift player, which runs on the main actor, so the C++ call runs on a worker thread.
    private static func onWorker(_ invoke: @escaping @Sendable () throws -> Void) async throws {
        try await withCheckedThrowingContinuation { (continuation: CheckedContinuation<Void, any Error>) in
            DispatchQueue.global(qos: .userInitiated).async {
                continuation.resume(with: Result { try invoke() })
            }
        }
    }

    private static func wave() -> Data {
        let sampleRate = 8_000
        let samples = sampleRate / 2
        let dataSize = samples * 2
        var data = Data()

        func append<T: FixedWidthInteger>(_ number: T) {
            var littleEndian = number.littleEndian
            withUnsafeBytes(of: &littleEndian) { data.append(contentsOf: $0) }
        }

        data.append(contentsOf: "RIFF".utf8)
        append(UInt32(36 + dataSize))
        data.append(contentsOf: "WAVEfmt ".utf8)
        append(UInt32(16))
        append(UInt16(1))
        append(UInt16(1))
        append(UInt32(sampleRate))
        append(UInt32(sampleRate * 2))
        append(UInt16(2))
        append(UInt16(16))
        data.append(contentsOf: "data".utf8)
        append(UInt32(dataSize))

        for sample in 0..<samples {
            let angle = 2 * Double.pi * 440 * Double(sample) / Double(sampleRate)
            append(Int16(sin(angle) * 1024))
        }

        return data
    }
}
