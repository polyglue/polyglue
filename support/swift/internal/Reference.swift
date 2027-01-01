import polyglue

extension Bridge {
    /// A type that crosses by reference: an interface or a callback.
    package protocol Reference: Codec where Native == polyglue_token {
        /// The Swift value that calls an object of another language.
        static func wrap(_ owner: Owner) -> Value

        /// The owner of an object or a closure that Swift implements.
        static func implement(_ value: Box<Value>) throws -> polyglue_token
    }
}

extension Bridge.Reference {
    package static func read(_ native: polyglue_token) throws -> Value {
        wrap(try Bridge.Owner(retaining: native, as: Self.self))
    }

    package static func take(_ native: polyglue_token) throws -> Value {
        wrap(try Bridge.Owner(adopting: native, as: Self.self))
    }

    package static func write(_ value: Value, _ memory: Bridge.Memory) throws -> polyglue_token {
        try lend(Bridge.Box(value), memory)
    }

    static func adopt(_ token: polyglue_token) throws -> Any {
        try take(token)
    }

    static func lend(_ value: Bridge.Box<Value>, _ memory: Bridge.Memory) throws -> polyglue_token {
        let token = try implement(value)
        memory.atEnd { _ = polyglue_provider_release(token, nil) }
        return token
    }

    /// Hands a value to the C function that makes its owner, which keeps the value until the last reference goes.
    package static func host(_ value: Bridge.Box<Value>, _ implement: (UnsafeMutableRawPointer, @escaping polyglue_destroy, UnsafePointer<polyglue_token>, UnsafeMutablePointer<polyglue_token>, Bridge.Details) -> polyglue_status) throws -> polyglue_token {
        var scope = try Bridge.Attachment.shared.scope()
        let cookie = Unmanaged.passRetained(value)
        var owner = polyglue_token()

        do {
            try Bridge.check { implement(cookie.toOpaque(), { $0.map { Unmanaged<AnyObject>.fromOpaque($0).release() } }, &scope, &owner, $0) }
        } catch {
            cookie.release()
            throw error
        }

        return owner
    }

    /// Answers a call to a method without a result.
    package static func answer(_ cookie: UnsafeMutableRawPointer?, _ details: Bridge.Details?, _ body: (Value) throws -> Void) -> polyglue_status {
        do {
            try body(try Bridge.Box<Value>.open(cookie))
            return POLYGLUE_OK
        } catch {
            return Bridge.Failure.report(error, details)
        }
    }

    /// Answers a call with a result, which the caller copies.
    package static func answer<Result: Bridge.Codec>(_ cookie: UnsafeMutableRawPointer?, _ reply: UnsafeMutablePointer<polyglue_reply>?, _ details: Bridge.Details?, _ result: Result.Type, _ body: (Value) throws -> Result.Value) -> polyglue_status {
        do {
            let value = try body(try Bridge.Box<Value>.open(cookie))

            return try Bridge.withMemory { memory in
                let view = try Result.place(value, memory)
                let status = polyglue_submit(reply, view, Result.size, details)

                if status == POLYGLUE_OK {
                    memory.accepted()
                }

                return status
            }
        } catch {
            return Bridge.Failure.report(error, details)
        }
    }

    /// Starts the work of an async method in a task of its own. The body reads the arguments before it returns the work.
    package static func begin<Result: Bridge.Codec>(_ cookie: UnsafeMutableRawPointer?, _ completion: polyglue_completion, _ details: Bridge.Details?, _ result: Result.Type, _ body: (Value) throws -> @Sendable () async throws -> Result.Value) -> polyglue_status {
        do {
            Bridge.Completion(completion).run(result, try body(try Bridge.Box<Value>.open(cookie)))
            return POLYGLUE_OK
        } catch {
            return Bridge.Failure.report(error, details)
        }
    }
}
