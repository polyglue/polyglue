import AudioFixture
import Dispatch
import Foundation
import PlaybackBindings
import PolyGlueNativeABI

@main
enum AudioCheck {
    @MainActor
    static func main() async throws {
        let source = FileManager.default.temporaryDirectory.appendingPathComponent("polyglue-tone.wav")
        let player = try AppleAudioPlayer(source: source, data: wave())
        defer { player.stop() }

        var context = polyglue_token()
        try check(polyglue_context_open(&context))
        let control = context
        defer { _ = polyglue_context_release(control) }

        let owner = try bind(player, in: control)
        defer { try? owner.close() }

        do {
            let token = try owner.retainNativeOwner()
            defer { precondition(polyglue_provider_release(token) == POLYGLUE_OK) }

            let url = source.absoluteString
            let status = await onWorker {
                url.withCString { polyglue_audio_play(control, token, $0) }
            }
            try check(status)
            try check(await onWorker { polyglue_audio_pause(control, token) })

            let invalid = await onWorker {
                "".withCString { polyglue_audio_play(control, token, $0) }
            }
            precondition(invalid == POLYGLUE_INVALID_ARGUMENT)
        }

        try owner.close()
        try await closeContext(control)
        print("Swift async playback passed")
    }

    private static func check(_ status: polyglue_status) throws {
        guard status == POLYGLUE_OK else {
            throw PolyGlueRuntimeError(status: status)
        }
    }

    private static func onWorker(_ invoke: @escaping @Sendable () -> polyglue_status) async -> polyglue_status {
        await withCheckedContinuation { continuation in
            DispatchQueue.global(qos: .userInitiated).async {
                continuation.resume(returning: invoke())
            }
        }
    }

    private static func closeContext(_ token: polyglue_token) async throws {
        let clock = ContinuousClock()
        let deadline = clock.now + .seconds(2)

        while clock.now < deadline {
            let status = polyglue_context_close(token)

            if status != POLYGLUE_DRAIN_PENDING {
                try check(status)
                return
            }

            try await clock.sleep(for: .milliseconds(1))
        }

        throw PolyGlueRuntimeError(status: POLYGLUE_DRAIN_PENDING)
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
