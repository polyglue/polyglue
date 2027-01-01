import Foundation

/// The case values of Swift, written apart from those of every other host.
enum SwiftCases {
    static let booleans = SwiftTable([("scalars.bool.false", false), ("scalars.bool.true", true)])
    static let int8 = integers("int8", Int8.self)
    static let int16 = integers("int16", Int16.self)
    static let int32 = integers("int32", Int32.self)
    static let int64 = integers("int64", Int64.self)
    static let uint8 = integers("uint8", UInt8.self)
    static let uint16 = integers("uint16", UInt16.self)
    static let uint32 = integers("uint32", UInt32.self)
    static let uint64 = integers("uint64", UInt64.self)
    static let float32 = floats("float32", Float.self) { $0.bitPattern == $1.bitPattern }
    static let float64 = floats("float64", Double.self) { $0.bitPattern == $1.bitPattern }

    // Swift finds two spellings of an accent equal, so text compares by its bytes. The accents of the word are separate code points, so a host that normalizes text fails.
    static let texts = SwiftTable([("strings.string.empty", ""), ("strings.string.unicode", "Ac\u{327}a\u{303}o \u{6771}\u{4EAC} \u{1F389}"), ("strings.string.embedded-nul", "a\0b")], same: { $0.utf8.elementsEqual($1.utf8) })
    static let bytes = SwiftTable([("strings.bytes.empty", Data()), ("strings.bytes.embedded-nul", Data([0, 1, 0, 255])), ("strings.bytes.large", Data((0..<1 << 20).map { UInt8($0 * 31 % 251) }))])

    // A surrogate without its pair has no character in Swift, so building the text fails.
    static func malformedText() throws -> String {
        guard let text = String(validating: [0x61, 0xD800, 0x62], as: UTF16.self) else {
            throw SwiftPairError("Swift has no text with a lone surrogate")
        }

        return text
    }

    private static func integers<Value: FixedWidthInteger & Sendable>(_ name: String, _ type: Value.Type) -> SwiftTable<Value> {
        SwiftTable([("scalars.\(name).minimum", Value.min), ("scalars.\(name).maximum", Value.max), ("scalars.\(name).zero", 0)])
    }

    // Floats compare by their bits, because Swift finds both zeros equal, and every NaN is equal.
    private static func floats<Value: BinaryFloatingPoint & Sendable>(_ name: String, _ type: Value.Type, sameBits: @escaping @Sendable (Value, Value) -> Bool) -> SwiftTable<Value> {
        let entries = [("scalars.\(name).negative-zero", -Value.zero), ("scalars.\(name).nan", Value.nan), ("scalars.\(name).infinity", Value.infinity), ("scalars.\(name).subnormal", Value.leastNonzeroMagnitude), ("scalars.\(name).maximum", Value.greatestFiniteMagnitude)]
        return SwiftTable(entries, same: { ($0.isNaN && $1.isNaN) || sameBits($0, $1) })
    }
}
