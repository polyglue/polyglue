import PolyGlueNativeABI

public enum RegistrationPolicy: Swift.Sendable {
    case reject
    case replace
    case scopedOverride

    var native: Swift.UInt32 {
        switch self {
        case .reject:
            return POLYGLUE_REGISTRATION_REJECT
        case .replace:
            return POLYGLUE_REGISTRATION_REPLACE
        case .scopedOverride:
            return POLYGLUE_REGISTRATION_SCOPED_OVERRIDE
        }
    }
}
