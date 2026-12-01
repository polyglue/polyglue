import PlainNames

// Without importer names, Swift sees every declaration under its Objective-C spelling.
func usePlain(store: any DEMStoreProtocol, order: DEMModelOrder) throws -> DEMModelOrder {
    let service: DEMStoreProtocolService.Type = DEMStoreProtocolService.self
    _ = service
    let mode: DEMMode = order.mode
    return mode == DEMMode.busy ? try store.read(order) : order
}
