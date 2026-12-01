package polyglue.example

import polyglue.generated.preferences.Preferences
import polyglue.generated.preferences.Search
import polyglue.generated.preferences.Selection
import polyglue.support.PolyGlueResult
import polyglue.support.PolyGlueRuntimeError
import polyglue.support.PolyGlueStatus

internal class KotlinPreferences : Preferences {
    override fun select(input: Search): Selection? = input.filter

    override suspend fun lookup(query: String?): String? {
        if (query == "fail") {
            throw PolyGlueRuntimeError(PolyGlueStatus.ProviderFailed)
        }

        return query
    }

    override fun probe(limit: Int?): PolyGlueResult<Int?, String?> {
        return if (limit == -1) PolyGlueResult.Failure(null) else PolyGlueResult.Success(limit)
    }
}
