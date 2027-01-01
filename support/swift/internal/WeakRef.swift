import polyglue

extension Bridge {
    package enum WeakRef<Target: Interface>: Codec {
        package static func read(_ native: polyglue_token) throws -> PolyGlueWeakRef<Target.Value> {
            PolyGlueWeakRef(try WeakOwner(retaining: native)) { try Target.take($0) }
        }

        package static func take(_ native: polyglue_token) throws -> PolyGlueWeakRef<Target.Value> {
            PolyGlueWeakRef(try WeakOwner(adopting: native)) { try Target.take($0) }
        }

        package static func write(_ value: PolyGlueWeakRef<Target.Value>, _ memory: Memory) -> polyglue_token {
            memory.keep(value.owner)
            return value.owner.token
        }
    }
}
