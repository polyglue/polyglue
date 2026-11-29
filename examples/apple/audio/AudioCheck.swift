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

        var context = pg_token()
        try check(pg_context_open(&context))
        let control = context
        defer { _ = pg_context_release(control) }

        let owner = try bind(player, in: control)
        defer { try? owner.close() }

        do {
            let token = try owner.retainNativeOwner()
            defer { precondition(pg_provider_release(token) == PG_OK) }

            let url = source.absoluteString
            let status = await onWorker {
                url.withCString { pg_audio_play(control, token, $0) }
            }
            try check(status)
            try check(await onWorker { pg_audio_pause(control, token) })

            let invalid = await onWorker {
                "".withCString { pg_audio_play(control, token, $0) }
            }
            precondition(invalid == PG_INVALID_ARGUMENT)
        }

        try owner.close()
        try await closeContext(control)
        print("Swift async playback passed")
    }

    private static func check(_ status: pg_status) throws {
        guard status == PG_OK else {
            throw PolyGlueRuntimeError(status: status)
        }
    }

    private static func onWorker(_ invoke: @escaping @Sendable () -> pg_status) async -> pg_status {
        await withCheckedContinuation { continuation in
            DispatchQueue.global(qos: .userInitiated).async {
                continuation.resume(returning: invoke())
            }
        }
    }

    private static func closeContext(_ token: pg_token) async throws {
        let clock = ContinuousClock()
        let deadline = clock.now + .seconds(2)

        while clock.now < deadline {
            let status = pg_context_close(token)

            if status != PG_DRAIN_PENDING {
                try check(status)
                return
            }

            try await clock.sleep(for: .milliseconds(1))
        }

        throw PolyGlueRuntimeError(status: PG_DRAIN_PENDING)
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
