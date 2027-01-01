/// An interface that extends another one. The generated code answers its only member, so an object keeps its derived interface where the base is expected.
public protocol DerivedInterface: AnyObject {
    var derivedBridge: Any.Type { get }
}
