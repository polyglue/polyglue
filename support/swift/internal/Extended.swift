import polyglue

extension Bridge {
    /// An interface of another module that this module extends, whose objects this module sees as its own interfaces.
    package protocol Extended: Interface {
        associatedtype Original: Interface where Original.Value == Value
    }
}

extension Bridge.Extended {
    package static var key: polyglue_service_key {
        Original.key
    }

    package static var base: (any Bridge.Interface.Type)? {
        Original.base
    }

    package static func wrap(_ owner: Bridge.Owner) -> Original.Value {
        Original.wrap(owner)
    }

    package static func implement(_ value: Bridge.Box<Original.Value>) throws -> polyglue_token {
        try Original.implement(value)
    }
}
