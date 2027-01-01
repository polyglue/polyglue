import Blocking
import Foundation
import os
import PolyGlue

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

        guard value.reply.status == 200, value.reply.body == Foundation.Data("late".utf8), value.reply.thread == value.before, value.after == value.before, value.before != mainThread, heartbeats >= 3 else {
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

        try verifyClose(client: client, server: "http://127.0.0.1:\(port)")
        print("Swift blocking worker passed")
    }

    // Swift closes while C++ is blocked inside a call that holds a closure. The close waits, the late closure never runs, and the blocked call returns with the failure.
    static func verifyClose(client: BlockingHttpClient, server: Swift.String) throws {
        let reports = OSAllocatedUnfairLock(initialState: 0)
        let blocked = OSAllocatedUnfairLock(initialState: PolyGlueStatus.ok)
        let finished = DispatchSemaphore(value: 0)

        let worker = Thread {
            let outcome = status {
                _ = try client.requestReporting(url: "\(server)/hold") { _ in
                    reports.withLock { $0 += 1 }
                    return true
                }
            }
            blocked.withLock { $0 = outcome }
            finished.signal()
        }
        worker.start()

        _ = try client.requestBlocking(url: "\(server)/held")
        let closing = status { try ServiceRegistry.close(timeoutMilliseconds: 50) }
        // A closing Swift starts no call, so Foundation releases the held request.
        let refused = status { _ = try client.requestBlocking(url: "\(server)/release") }
        try release(server)
        finished.wait()
        let closed = status { try ServiceRegistry.close(timeoutMilliseconds: 5_000) }
        let outcome = blocked.withLock { $0 }

        guard closing == .drainPending, refused == .closedAttachment, outcome == .closedAttachment, closed == .ok, reports.withLock({ $0 }) == 0 else {
            fatalError("Swift close during a blocked call failed: \(closing), \(refused), \(outcome), \(closed)")
        }

        // The next client attaches Swift again. It closes Swift from inside its own call, which ends at the time limit instead of waiting for itself.
        let pending = try BlockingHttpClient.create().requestReporting(url: "\(server)/hello") { reply in
            reply == 200 && status { try ServiceRegistry.close(timeoutMilliseconds: 50) } == .drainPending
        }

        guard pending, status({ try ServiceRegistry.close(timeoutMilliseconds: 5_000) }) == .ok else {
            fatalError("Swift close inside a callback failed: \(pending)")
        }
    }

    static func release(_ server: Swift.String) throws {
        guard let address = URL(string: "\(server)/release") else {
            fatalError("Swift blocking worker failed: \(server) is no address")
        }

        _ = try Data(contentsOf: address)
    }

    static func status(_ action: () throws -> Void) -> PolyGlueStatus {
        do {
            try action()
            return .ok
        } catch let error as PolyGlueRuntimeError {
            return error.status
        } catch {
            fatalError("Swift blocking worker failed: \(error)")
        }
    }
}
