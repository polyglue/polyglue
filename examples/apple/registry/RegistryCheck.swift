import Dispatch
import Foundation
import Services

/// C++ sets a translator that Swift uses, and Swift sets a media player that C++ and Swift use and observe.
@main
enum RegistryCheck {
    @MainActor
    static func main() async throws {
        try ServicesCore.start()

        try useCppTranslator()
        try createSwiftDeviceName()
        try await createStatusBarFromWorker()
        try await createBadgeFromBothThreads()
        try await shareSwiftPlayer()
        try await closeSwift()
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
            precondition(error.status == .invalidArgument)
        }
    }

    // C++ asks first, so the class the IDL names is created on that call, once, and Swift then reaches the same object.
    private static func createSwiftDeviceName() throws {
        let before = SwiftDeviceName.created.load(ordering: .relaxed)
        let first = try ServicesCore.deviceName()
        let second = try ServicesCore.deviceName()
        let fromSwift = try ServiceRegistry.get(DeviceName.self).name()
        let after = SwiftDeviceName.created.load(ordering: .relaxed)
        precondition(before == 0 && after == 1)
        precondition(first == "Swift device 1" && second == first && fromSwift == first)
    }

    // A worker thread asks through C++ first, and the class is still created on the main thread, which is free because this function awaits.
    @MainActor
    private static func createStatusBarFromWorker() async throws {
        try await onWorker {
            precondition(!Thread.isMainThread)
            let title = try ServicesCore.statusTitle()
            precondition(title == "Created on the main thread")
        }
    }

    // A worker asks first and waits for the main thread, which asks for the same badge before it is free again. The main thread creates the badge itself, so neither waits for the other.
    @MainActor
    private static func createBadgeFromBothThreads() async throws {
        let worker = Task.detached { try ServicesCore.badgeLabel() }
        let label = try labelWhileWorkerWaits()
        let fromWorker = try await worker.value
        precondition(label == "Badge 1" && fromWorker == label && SwiftBadge.created.load(ordering: .relaxed) == 1)
    }

    // The main thread stays busy until the worker reached the empty slot.
    @MainActor
    private static func labelWhileWorkerWaits() throws -> String {
        Thread.sleep(forTimeInterval: 0.3)
        return try ServicesCore.badgeLabel()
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
        try await onWorker { try ServicesCore.playMedia(url: url) }

        let fromSlot = try ServiceRegistry.get(MediaPlayer.self)
        try await fromSlot.play(url: url)
        try await fromSlot.pause()

        try ServiceRegistry.clear(MediaPlayer.self)
        let cleared: Void? = await signals.next()
        let removed = try !ServiceRegistry.contains(MediaPlayer.self)
        precondition(cleared != nil && removed)

        do {
            try await onWorker { try ServicesCore.playMedia(url: url) }
            preconditionFailure("An empty media player slot must fail")
        } catch let error as PolyGlueRuntimeError {
            precondition(error.status == .missingService)
        }
    }

    // Closing takes only what Swift set. The C++ translator keeps working, a waiting observer ends, and the next implementation attaches Swift again.
    private static func closeSwift() async throws {
        let changes = try ServiceRegistry.observe(DeviceName.self)
        let observed = Task {
            var signals = 0

            for await _ in changes {
                signals += 1
            }

            return signals
        }

        let present = try ServiceRegistry.contains(DeviceName.self)
        try await onWorker { try ServiceRegistry.close(timeoutMilliseconds: 5_000) }
        let ended = await observed.value
        let removed = try !ServiceRegistry.contains(DeviceName.self)
        let greeting = try ServiceRegistry.get(Translator.self).translate(text: "hello", language: "pt")
        precondition(present && ended >= 1 && removed && greeting == "olá")

        try ServiceRegistry.set(DeviceName.self, SwiftDeviceName())
        let name = try ServicesCore.deviceName()
        precondition(name == "Swift device 2")
        try ServiceRegistry.clear(DeviceName.self)
    }

    // C++ waits for the Swift player, which runs on the main actor, so the native call runs on a worker thread.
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
