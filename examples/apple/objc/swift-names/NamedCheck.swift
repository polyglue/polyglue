import NamedNames
import PolyGlueObjC

// The importer names drop the class prefix and the naming affixes, while explicit and logical names stay whole.
func useNamed(store: any Store, crate: any CrateProtocol, audit: any AuditProtocol) throws -> Order {
    let order = try store.read(Order(count: 2, availability: .busy))
    let service = try ObjcServiceRegistry.get(Store.self as Protocol) as! any Store
    _ = service
    return order.availability == Availability.busy ? try crate.first() : try audit.last()
}
