package polyglue.example

import polyglue.generated.arrays.ListStore
import polyglue.generated.arrays.Series
import polyglue.support.PolyGlueResult

internal class KotlinListStore : ListStore {
    override fun echo(input: Series): Series = input

    override fun inspect(input: List<Float>?): PolyGlueResult<List<Float>, List<Boolean>> =
        if (input == null) PolyGlueResult.Failure(listOf(true, false, true)) else PolyGlueResult.Success(input)

    override suspend fun measure(label: String, readings: List<Double>): List<Double> {
        check(label == "x")
        return readings
    }

    override fun texts(input: List<String>): List<String> = input

    override suspend fun transfer(label: String, input: Series?): PolyGlueResult<Series, List<ByteArray>> {
        check(label == "x")
        return if (input == null) PolyGlueResult.Failure(listOf(byteArrayOf(0, -1), byteArrayOf())) else PolyGlueResult.Success(input)
    }
}
