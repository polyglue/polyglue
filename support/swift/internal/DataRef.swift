import polyglue

extension Bridge {
    package enum DataRef: Codec {
        package static func read(_ native: polyglue_token) throws -> PolyGlueData {
            try PolyGlueData(retaining: native)
        }

        package static func take(_ native: polyglue_token) -> PolyGlueData {
            PolyGlueData(adopting: native)
        }

        package static func write(_ value: PolyGlueData, _ memory: Memory) -> polyglue_token {
            memory.keep(value)
            return value.token
        }
    }
}
