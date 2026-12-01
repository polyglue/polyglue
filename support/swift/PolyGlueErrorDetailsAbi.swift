import polyglue

extension PolyGlueSupport {
    // Moves error details across the C ABI. Publishing never fails the call, so a failure keeps its status even when the details cannot be built.
    package enum ErrorDetails {
        package static func adopt(_ details: Swift.OpaquePointer?) -> PolyGlueErrorDetails? {
            guard let details else {
                return nil
            }

            defer { polyglue_error_details_destroy(details) }
            return PolyGlueErrorDetails(operation: text(polyglue_error_details_operation(details)), phase: text(polyglue_error_details_phase(details)), message: text(polyglue_error_details_message(details)))
        }

        package static func publish(_ details: Swift.UnsafeMutablePointer<Swift.OpaquePointer?>?, _ status: polyglue_status, operation: Swift.String, phase: Swift.String, message: Swift.String) {
            withView(operation) { operation in
                withView(phase) { phase in
                    withView(message) { message in
                        polyglue_error_details_publish(details, status, operation, phase, message)
                    }
                }
            }
        }

        // A Swift implementation's failure keeps the details of the nested call that caused it, and otherwise names this operation and the provider phase.
        package static func fail(_ details: Swift.UnsafeMutablePointer<Swift.OpaquePointer?>?, operation: Swift.String, error: any Swift.Error) -> polyglue_status {
            guard let failure = error as? PolyGlueRuntimeError, failure.status != .ok else {
                publish(details, POLYGLUE_PROVIDER_FAILED, operation: operation, phase: "provider", message: Swift.String(describing: error))
                return POLYGLUE_PROVIDER_FAILED
            }

            if let known = failure.details {
                publish(details, failure.code, operation: known.operation, phase: known.phase, message: known.message)
            } else {
                publish(details, failure.code, operation: operation, phase: "provider", message: failure.description)
            }

            return failure.code
        }

        private static func text(_ view: polyglue_bytes_view) -> Swift.String {
            guard let data = view.data, view.size > 0 else {
                return ""
            }

            return Swift.String(decoding: Swift.UnsafeBufferPointer(start: data, count: Swift.Int(view.size)), as: Swift.UTF8.self)
        }

        private static func withView<Result>(_ text: Swift.String, _ body: (polyglue_bytes_view) -> Result) -> Result {
            let bytes = Swift.Array(text.utf8)
            return bytes.withUnsafeBufferPointer { buffer in
                body(polyglue_bytes_view(data: buffer.baseAddress, size: Swift.UInt64(buffer.count)))
            }
        }
    }
}
