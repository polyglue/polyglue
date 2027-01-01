import PlainNames
import PolyGlueObjC

// Without importer names, Swift sees every declaration under its Objective-C spelling.
func usePlain(store: any DEMStoreProtocol, order: DEMModelOrder) throws -> DEMModelOrder {
    let service = try ObjcServiceRegistry.get(DEMStoreProtocol.self as Protocol) as! any DEMStoreProtocol
    _ = service
    let availability: DEMAvailability = order.availability
    return availability == DEMAvailability.busy ? try store.read(order) : order
}
