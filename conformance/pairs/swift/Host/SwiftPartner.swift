import Foundation
import Pairs

/// The partner that Swift implements.
final class SwiftPartner: Partner, Sendable {
    func nextBool(value: Bool) throws -> Bool {
        try SwiftCases.booleans.follow(value)
    }

    func nextInt8(value: Int8) throws -> Int8 {
        try SwiftCases.int8.follow(value)
    }

    func nextInt16(value: Int16) throws -> Int16 {
        try SwiftCases.int16.follow(value)
    }

    func nextInt32(value: Int32) throws -> Int32 {
        try SwiftCases.int32.follow(value)
    }

    func nextInt64(value: Int64) throws -> Int64 {
        try SwiftCases.int64.follow(value)
    }

    func nextUint8(value: UInt8) throws -> UInt8 {
        try SwiftCases.uint8.follow(value)
    }

    func nextUint16(value: UInt16) throws -> UInt16 {
        try SwiftCases.uint16.follow(value)
    }

    func nextUint32(value: UInt32) throws -> UInt32 {
        try SwiftCases.uint32.follow(value)
    }

    func nextUint64(value: UInt64) throws -> UInt64 {
        try SwiftCases.uint64.follow(value)
    }

    func nextFloat32(value: Float) throws -> Float {
        try SwiftCases.float32.follow(value)
    }

    func nextFloat64(value: Double) throws -> Double {
        try SwiftCases.float64.follow(value)
    }

    func nextText(value: String) throws -> String {
        try SwiftCases.texts.follow(value)
    }

    func nextBytes(value: Data) throws -> Data {
        try SwiftCases.bytes.follow(value)
    }

    func echoBool(value: Bool) -> Bool {
        value
    }

    func echoInt8(value: Int8) -> Int8 {
        value
    }

    func echoInt16(value: Int16) -> Int16 {
        value
    }

    func echoInt32(value: Int32) -> Int32 {
        value
    }

    func echoInt64(value: Int64) -> Int64 {
        value
    }

    func echoUint8(value: UInt8) -> UInt8 {
        value
    }

    func echoUint16(value: UInt16) -> UInt16 {
        value
    }

    func echoUint32(value: UInt32) -> UInt32 {
        value
    }

    func echoUint64(value: UInt64) -> UInt64 {
        value
    }

    func echoFloat32(value: Float) -> Float {
        value
    }

    func echoFloat64(value: Double) -> Double {
        value
    }

    func echoText(value: String) -> String {
        value
    }

    func echoBytes(value: Data) -> Data {
        value
    }

    func malformedText() throws -> String {
        try SwiftCases.malformedText()
    }
}
