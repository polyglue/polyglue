import Foundation

/// The structural equality and hashing of generated records (section 5.8). Every NaN equals every other NaN, +0 differs from -0 and strings compare by their exact scalars, which Swift's own `==` does not do. Equal values always hash alike.
package protocol PolyGlueStructural {
    func polyglueSame(as other: Self) -> Swift.Bool
    func polyglueHash(into hasher: inout Swift.Hasher)
}

extension PolyGlueStructural where Self: Swift.Hashable {
    package func polyglueSame(as other: Self) -> Swift.Bool {
        self == other
    }

    package func polyglueHash(into hasher: inout Swift.Hasher) {
        hasher.combine(self)
    }
}

extension PolyGlueStructural {
    /// Compares with a value whose type is only known at run time, as the success of a `Swift.Result` is.
    package func polyglueSame(asAny other: Any) -> Swift.Bool {
        guard let other = other as? Self else {
            return false
        }

        return polyglueSame(as: other)
    }
}

extension Swift.Bool: PolyGlueStructural {}
extension Swift.Int8: PolyGlueStructural {}
extension Swift.Int16: PolyGlueStructural {}
extension Swift.Int32: PolyGlueStructural {}
extension Swift.Int64: PolyGlueStructural {}
extension Swift.UInt8: PolyGlueStructural {}
extension Swift.UInt16: PolyGlueStructural {}
extension Swift.UInt32: PolyGlueStructural {}
extension Swift.UInt64: PolyGlueStructural {}
extension Foundation.Data: PolyGlueStructural {}
extension Foundation.UUID: PolyGlueStructural {}
extension PolyGlueDate: PolyGlueStructural {}
extension PolyGlueTimestamp: PolyGlueStructural {}
extension PolyGlueDuration: PolyGlueStructural {}
extension PolyGlueTextKey: PolyGlueStructural {}
extension Swift.Set: PolyGlueStructural {}

extension Swift.Double: PolyGlueStructural {
    package func polyglueSame(as other: Self) -> Swift.Bool {
        isNaN ? other.isNaN : bitPattern == other.bitPattern
    }

    package func polyglueHash(into hasher: inout Swift.Hasher) {
        hasher.combine(isNaN ? Self.nan.bitPattern : bitPattern)
    }
}

extension Swift.Float: PolyGlueStructural {
    package func polyglueSame(as other: Self) -> Swift.Bool {
        isNaN ? other.isNaN : bitPattern == other.bitPattern
    }

    package func polyglueHash(into hasher: inout Swift.Hasher) {
        hasher.combine(isNaN ? Self.nan.bitPattern : bitPattern)
    }
}

extension Swift.String: PolyGlueStructural {
    package func polyglueSame(as other: Self) -> Swift.Bool {
        unicodeScalars.elementsEqual(other.unicodeScalars)
    }

    package func polyglueHash(into hasher: inout Swift.Hasher) {
        for scalar in unicodeScalars {
            hasher.combine(scalar.value)
        }

        hasher.combine(unicodeScalars.count)
    }
}

extension Swift.Array: PolyGlueStructural where Element: PolyGlueStructural {
    package func polyglueSame(as other: Self) -> Swift.Bool {
        count == other.count && zip(self, other).allSatisfy { $0.polyglueSame(as: $1) }
    }

    package func polyglueHash(into hasher: inout Swift.Hasher) {
        hasher.combine(count)

        for element in self {
            element.polyglueHash(into: &hasher)
        }
    }
}

extension Swift.ContiguousArray: PolyGlueStructural where Element: PolyGlueStructural {
    package func polyglueSame(as other: Self) -> Swift.Bool {
        count == other.count && zip(self, other).allSatisfy { $0.polyglueSame(as: $1) }
    }

    package func polyglueHash(into hasher: inout Swift.Hasher) {
        hasher.combine(count)

        for element in self {
            element.polyglueHash(into: &hasher)
        }
    }
}

extension Swift.Optional: PolyGlueStructural where Wrapped: PolyGlueStructural {
    package func polyglueSame(as other: Self) -> Swift.Bool {
        switch (self, other) {
        case let (.some(left), .some(right)):
            return left.polyglueSame(as: right)
        case (.none, .none):
            return true
        default:
            return false
        }
    }

    package func polyglueHash(into hasher: inout Swift.Hasher) {
        hasher.combine(self != nil)
        self?.polyglueHash(into: &hasher)
    }
}

// Keys compare exactly, so only the values need the structural rule. The hash adds one hash per entry, so it never depends on the order of the entries.
extension Swift.Dictionary: PolyGlueStructural where Value: PolyGlueStructural {
    package func polyglueSame(as other: Self) -> Swift.Bool {
        count == other.count && allSatisfy { entry in other[entry.key].map { entry.value.polyglueSame(as: $0) } ?? false }
    }

    package func polyglueHash(into hasher: inout Swift.Hasher) {
        var entries = 0

        for (key, value) in self {
            var entry = Swift.Hasher()
            entry.combine(key)
            value.polyglueHash(into: &entry)
            entries = entries &+ entry.finalize()
        }

        hasher.combine(count)
        hasher.combine(entries)
    }
}

extension PolyGlueResult: PolyGlueStructural where Success: PolyGlueStructural, Failure: PolyGlueStructural {
    package func polyglueSame(as other: Self) -> Swift.Bool {
        switch (self, other) {
        case let (.success(left), .success(right)):
            return left.polyglueSame(as: right)
        case let (.failure(left), .failure(right)):
            return left.polyglueSame(as: right)
        default:
            return false
        }
    }

    package func polyglueHash(into hasher: inout Swift.Hasher) {
        switch self {
        case let .success(value):
            hasher.combine(0)
            value.polyglueHash(into: &hasher)
        case let .failure(error):
            hasher.combine(1)
            error.polyglueHash(into: &hasher)
        }
    }
}

extension PolyGlueVoidResult: PolyGlueStructural where Failure: PolyGlueStructural {
    package func polyglueSame(as other: Self) -> Swift.Bool {
        switch (self, other) {
        case (.success, .success):
            return true
        case let (.failure(left), .failure(right)):
            return left.polyglueSame(as: right)
        default:
            return false
        }
    }

    package func polyglueHash(into hasher: inout Swift.Hasher) {
        switch self {
        case .success:
            hasher.combine(0)
        case let .failure(error):
            hasher.combine(1)
            error.polyglueHash(into: &hasher)
        }
    }
}

// A Swift.Result carries an enum error, and its success may be Void, which conforms to nothing, so the success compares through its run-time type.
extension Swift.Result: PolyGlueStructural where Failure: PolyGlueStructural {
    package func polyglueSame(as other: Self) -> Swift.Bool {
        switch (self, other) {
        case let (.success(left), .success(right)):
            guard let left = left as? any PolyGlueStructural else {
                return Success.self == Swift.Void.self
            }

            return left.polyglueSame(asAny: right)
        case let (.failure(left), .failure(right)):
            return left.polyglueSame(as: right)
        default:
            return false
        }
    }

    package func polyglueHash(into hasher: inout Swift.Hasher) {
        switch self {
        case let .success(value):
            hasher.combine(0)
            (value as? any PolyGlueStructural)?.polyglueHash(into: &hasher)
        case let .failure(error):
            hasher.combine(1)
            error.polyglueHash(into: &hasher)
        }
    }
}
