import Dispatch
import Foundation

extension PolyGlueSupport {
    // A class the IDL creates on the main actor may be asked for first by any thread. That thread waits until the main thread built the object, so the main thread must never wait for the thread that asks.
    package enum MainThread {
        package static func create<Value: Swift.Sendable>(_ make: @MainActor () throws -> Value) throws -> Value {
            if Foundation.Thread.isMainThread {
                return try MainActor.assumeIsolated(make)
            }

            return try Dispatch.DispatchQueue.main.sync {
                try MainActor.assumeIsolated(make)
            }
        }
    }
}
