import NamedNames

// The importer names drop the class prefix and the naming affixes, while explicit and logical names stay whole.
func useNamed(store: any Store, crate: any CrateProtocol, audit: any AuditProtocol) throws -> Order {
    let order = try store.read(Order(count: 2, availability: .Busy))
    let service: StoreService.Type = StoreService.self
    _ = service
    return order.availability == Availability.Busy ? try crate.first() : try audit.last()
}
