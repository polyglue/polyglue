import Blocking
import Foundation
import os

// Calls the blocking client from an application-owned Thread while the main thread keeps a heartbeat. The fixture delays its reply by 0.3 seconds, so the heartbeat proves the main thread never waited on the request.
@main
struct BlockingCheck {
    static func main() throws {
        let port = CommandLine.arguments[1]
        let client = try BlockingHttpClient.create()
        let mainThread = try NativeThread.current()
        let outcome = OSAllocatedUnfairLock<Swift.Result<(reply: BlockingReply, before: Swift.UInt64, after: Swift.UInt64), PolyGlueRuntimeError>?>(initialState: nil)

        let worker = Thread {
            do {
                let before = try NativeThread.current()
                let reply = try client.requestBlocking(url: "http://127.0.0.1:\(port)/delay")
                let after = try NativeThread.current()
                outcome.withLock { $0 = .success((reply, before, after)) }
            } catch let error as PolyGlueRuntimeError {
                outcome.withLock { $0 = .failure(error) }
            } catch {
                fatalError("Swift blocking worker failed: \(error)")
            }
        }
        worker.start()

        var heartbeats = 0

        while outcome.withLock({ $0 == nil }) {
            heartbeats += 1
            Thread.sleep(forTimeInterval: 0.01)
        }

        guard case let .success(value)? = outcome.withLock({ $0 }) else {
            fatalError("Swift blocking worker failed: the request threw")
        }

        guard value.reply.status == 200, value.reply.body == Foundation.Data("late".utf8), value.reply.thread == value.before, value.after == value.before, value.before != mainThread, heartbeats >= 10 else {
            fatalError("Swift blocking worker failed: \(value.reply.status), \(heartbeats) heartbeats")
        }

        do {
            _ = try client.requestBlocking(url: "http://127.0.0.1:1/delay")
            fatalError("Swift blocking worker failed: a refused connection returned")
        } catch let error as PolyGlueRuntimeError {
            guard error.status == .providerFailed, error.details?.message == "The connection was refused" else {
                fatalError("Swift blocking worker failed: \(error)")
            }
        }

        print("Swift blocking worker passed")
    }
}
