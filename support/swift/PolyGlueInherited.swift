/// An implementation of an interface that inherits another. Each derived protocol gives it a generated default that binds it as that protocol, and Swift picks the most refined one, so the implementation keeps its derived operations when it crosses as a base interface of any module.
public protocol PolyGlueInherited: Swift.AnyObject {
    func polyglueProvide(to binding: PolyGlueBinding) throws
}
