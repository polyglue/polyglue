extension PolyGlueSupport {
    // One step of a native stream: no event yet, an item, or the end with its terminal status.
    package enum StreamEvent<Element> {
        case notReady
        case item(Element)
        case end(PolyGlueStatus, PolyGlueErrorDetails?)
    }
}
