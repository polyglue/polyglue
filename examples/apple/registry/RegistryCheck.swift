import Dispatch
import Foundation
import PolyGlueNativeABI
import ServicesBindings
import ServicesCore

/// C++ sets a translator that Swift uses, and Swift sets a media player that C++ and Swift use and observe.
@main
enum RegistryCheck {
    @MainActor
    static func main() async throws {
        try check(services_start())

        try useCppTranslator()
        try await shareSwiftPlayer()
        print("Swift service slots passed")
    }

    private static func useCppTranslator() throws {
        let translator = try ServiceRegistry.get(Translator.self)
        let greeting = try translator.translate(text: "hello", language: "pt")
        precondition(greeting == "olá")

        do {
            _ = try translator.translate(text: "goodbye", language: "pt")
            preconditionFailure("An unknown phrase must fail")
        } catch let error as PolyGlueRuntimeError {
            precondition(error.status == POLYGLUE_INVALID_ARGUMENT)
        }
    }

    @MainActor
    private static func shareSwiftPlayer() async throws {
        let source = FileManager.default.temporaryDirectory.appendingPathComponent("polyglue-registry-tone.wav")
        let player = try SwiftMediaPlayer(source: source, data: wave())
        defer { player.stop() }

        let missing = try !ServiceRegistry.contains(MediaPlayer.self)
        let changes = try ServiceRegistry.observe(MediaPlayer.self)
        var signals = changes.makeAsyncIterator()

        try ServiceRegistry.set(MediaPlayer.self, player)
        let present = try ServiceRegistry.contains(MediaPlayer.self)
        let announced: Void? = await signals.next()
        precondition(missing && present && announced != nil)

        let url = source.absoluteString
        try check(await onWorker { url.withCString { services_play_media($0) } })

        let fromSlot = try ServiceRegistry.get(MediaPlayer.self)
        try await fromSlot.play(url: url)
        try await fromSlot.pause()

        try ServiceRegistry.clear(MediaPlayer.self)
        let cleared: Void? = await signals.next()
        let removed = try !ServiceRegistry.contains(MediaPlayer.self)
        let unavailable = await onWorker { url.withCString { services_play_media($0) } }
        precondition(cleared != nil && removed && unavailable == POLYGLUE_MISSING_SERVICE)
    }

    private static func check(_ status: polyglue_status) throws {
        guard status == POLYGLUE_OK else {
            throw PolyGlueRuntimeError(status: status)
        }
    }

    // C++ waits for the Swift player, which runs on the main actor, so the native call runs on a worker thread.
    private static func onWorker(_ invoke: @escaping @Sendable () -> polyglue_status) async -> polyglue_status {
        await withCheckedContinuation { continuation in
            DispatchQueue.global(qos: .userInitiated).async {
                continuation.resume(returning: invoke())
            }
        }
    }

    private static func wave() -> Data {
        let sampleRate = 8_000
        let samples = sampleRate / 2
        let dataSize = samples * 2
        var data = Data()
        data.append(contentsOf: Array("RIFF".utf8))
        data.append(littleEndian: UInt32(36 + dataSize))
        data.append(contentsOf: Array("WAVEfmt ".utf8))
        data.append(littleEndian: UInt32(16))
        data.append(littleEndian: UInt16(1))
        data.append(littleEndian: UInt16(1))
        data.append(littleEndian: UInt32(sampleRate))
        data.append(littleEndian: UInt32(sampleRate * 2))
        data.append(littleEndian: UInt16(2))
        data.append(littleEndian: UInt16(16))
        data.append(contentsOf: Array("data".utf8))
        data.append(littleEndian: UInt32(dataSize))

        for index in 0..<samples {
            let phase = Double(index) * 440 * 2 * Double.pi / Double(sampleRate)
            data.append(littleEndian: Int16(sin(phase) * 8_000))
        }

        return data
    }
}

extension Data {
    fileprivate mutating func append<Value: FixedWidthInteger>(littleEndian value: Value) {
        Swift.withUnsafeBytes(of: value.littleEndian) { append(contentsOf: $0) }
    }
}
