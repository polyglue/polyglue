/// An object of another language. The last Swift reference to it releases it.
open class NativeObject: @unchecked Sendable {
    package let storedOwner: Bridge.Owner

    package init(_ owner: Bridge.Owner) {
        storedOwner = owner
    }
}
