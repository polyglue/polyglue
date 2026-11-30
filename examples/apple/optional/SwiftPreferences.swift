import OptionalBindings
import PolyGlueNativeABI

final class SwiftPreferences: Preferences {
    func select(input: Search) throws -> Selection? {
        input.filter
    }

    func lookup(query: String?) async throws -> String? {
        if query == "fail" {
            throw PolyGlueRuntimeError(status: POLYGLUE_PROVIDER_FAILED)
        }

        return query
    }

    func probe(limit: Int32?) throws -> PolyGlueResult<Int32?, String?> {
        limit == -1 ? .failure(nil) : .success(limit)
    }
}
