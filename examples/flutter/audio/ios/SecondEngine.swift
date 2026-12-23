import Flutter
import UIKit

// Starts and ends a second Flutter engine for the integration test, and reads the playback owner on the main thread through the Swift bindings in the app binary.
@MainActor
final class SecondEngine {
    private typealias ReadOwner = @convention(c) () -> UnsafeMutablePointer<CChar>?

    private let channel: FlutterMethodChannel
    private var engine: FlutterEngine?

    init(messenger: FlutterBinaryMessenger) {
        channel = FlutterMethodChannel(name: "polyglue.example/engines", binaryMessenger: messenger)
        channel.setMethodCallHandler { [weak self] call, result in
            // The next turn of the main thread runs no Dart code, as a tap on a native button does.
            DispatchQueue.main.async { result(self?.handle(call.method)) }
        }
    }

    private func handle(_ method: String) -> Any? {
        switch method {
        case "start":
            let next = FlutterEngine(name: "second", project: nil, allowHeadlessExecution: true)
            engine = next
            return next.run(withEntrypoint: "runSecondEngine", libraryURI: "package:polyglue_flutter_audio/second_engine.dart")
        case "stop":
            engine?.destroyContext()
            engine = nil
            return true
        case "owner":
            return Self.owner()
        default:
            return FlutterMethodNotImplemented
        }
    }

    private static func owner() -> String? {
        guard let symbol = dlsym(dlopen(nil, RTLD_NOW), "flutter_owner_name"), let name = unsafeBitCast(symbol, to: ReadOwner.self)() else {
            return nil
        }

        defer { free(name) }
        return String(cString: name)
    }
}
