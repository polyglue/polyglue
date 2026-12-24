import Foundation
import polyglue

extension PolyGlueSupport {
    /// The one attachment of Swift in the process runtime. The first use opens it, and closing it takes the implementations and observations of Swift with it.
    package final class HostAttachment: @unchecked Swift.Sendable {
        package static let shared = PolyGlueSupport.HostAttachment()

        private let lock = Foundation.NSLock()
        private var stored: polyglue_token?

        private init() {}

        // While a close is pending the scope refuses new implementations with closedAttachment.
        package func scope() throws -> polyglue_token {
            try lock.withLock {
                if let stored {
                    return stored
                }

                let opened = try PolyGlueSupport.HostAttachment.open()
                stored = opened
                return opened
            }
        }

        // Marks a ticket as held by Swift, so a call through it fails once Swift closes.
        package func hold(_ ticket: polyglue_token) throws {
            try PolyGlueSupport.Provider.check(polyglue_attachment_hold(scope(), ticket, nil))
        }

        package func close(timeoutMilliseconds: Swift.UInt64) throws {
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

                try PolyGlueSupport.Provider.check(status)
                try PolyGlueSupport.Provider.check(polyglue_attachment_release(closing, nil))
                stored = nil
            }
        }

        // Native code calls Swift on its own thread, so every thread belongs to Swift and nothing is queued on it.
        private static func open() throws -> polyglue_token {
            let context = try ServiceRegistry.context()
            let header = polyglue_abi_header(abiVersion: POLYGLUE_ABI_VERSION, structSize: Swift.UInt32(Swift.MemoryLayout<polyglue_executor>.stride))
            var executor = polyglue_executor(header: header, cookie: nil, isCurrent: { _ in 1 }, submit: { _, _ in POLYGLUE_SCHEDULER_REJECTED }, destroy: nil)
            var token = polyglue_token()
            try PolyGlueSupport.Provider.check(polyglue_context_attach(context, &executor, POLYGLUE_ENTRY_ANY_THREAD, &token, nil))
            return token
        }
    }
}
