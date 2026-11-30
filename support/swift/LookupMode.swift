import PolyGlueNativeABI

public enum LookupMode: Swift.Sendable {
    case fixed
    case dynamic

    var native: Swift.UInt32 {
        switch self {
        case .fixed:
            return POLYGLUE_LOOKUP_FIXED
        case .dynamic:
            return POLYGLUE_LOOKUP_DYNAMIC
        }
    }
}
