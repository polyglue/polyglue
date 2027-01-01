import Foundation
import polyglue

extension Bridge {
    /// The part of the process that belongs to Swift. The first use opens it, and closing it takes the objects of Swift with it.
    package final class Attachment: @unchecked Sendable {
        package static let shared = Attachment()

        private let lock = NSLock()
        private var stored: polyglue_token?

        private init() {}

        static func context() throws -> polyglue_token {
            var token = polyglue_token()
            try Bridge.check { polyglue_runtime_context(&token, $0) }
            return token
        }

        func scope() throws -> polyglue_token {
            try lock.withLock {
                if let stored {
                    return stored
                }

                let opened = try Attachment.open()
                stored = opened
                return opened
            }
        }

        /// Marks a reference as held by Swift, so a call through it fails once Swift closes.
        func hold(_ token: polyglue_token) throws {
            let scope = try scope()
            try Bridge.check { polyglue_attachment_hold(scope, token, $0) }
        }

        func close(timeoutMilliseconds: UInt64) throws {
            guard let closing = lock.withLock({ stored }) else {
                return
            }

            var status = polyglue_attachment_close(closing, nil)

            if status == POLYGLUE_DRAIN_PENDING {
                status = polyglue_attachment_await_closed(closing, timeoutMilliseconds, nil)
            }

            try lock.withLock {
                // Another thread that closed the same attachment may have released it first.
                guard let current = stored, current.ticket == closing.ticket else {
                    return
                }

                try Failure.check(status, nil)
                try Bridge.check { polyglue_attachment_release(closing, $0) }
                stored = nil
            }
        }

        /// Every thread can call Swift.
        private static func open() throws -> polyglue_token {
            let context = try context()
            let header = polyglue_abi_header(abiVersion: POLYGLUE_ABI_VERSION, structSize: UInt32(MemoryLayout<polyglue_executor>.stride))
            var executor = polyglue_executor(header: header, cookie: nil, isCurrent: { _ in 1 }, destroy: nil)
            var token = polyglue_token()
            try Bridge.check { polyglue_context_attach(context, &executor, POLYGLUE_ENTRY_ANY_THREAD, &token, $0) }
            return token
        }
    }
}
