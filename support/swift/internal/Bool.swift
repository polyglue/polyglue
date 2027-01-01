extension Bridge {
    package enum Bool: Codec {
        package static func read(_ native: UInt8) -> Swift.Bool {
            native != 0
        }

        package static func write(_ value: Swift.Bool, _ memory: Memory) -> UInt8 {
            value ? 1 : 0
        }
    }
}
