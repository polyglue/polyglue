@file:OptIn(ExperimentalUnsignedTypes::class)

package polyglue.example

import kotlinx.coroutines.yield
import polyglue.generated.arrays.Packet
import polyglue.generated.arrays.Store
import polyglue.support.PolyGlueResult

internal class KotlinArrayStore : Store {
    override fun echo(input: Packet): Packet = input

    override fun wide(input: ULongArray): ULongArray = input

    override fun inspect(input: FloatArray?): PolyGlueResult<FloatArray, BooleanArray> {
        return if (input == null) PolyGlueResult.Failure(booleanArrayOf(true, false)) else PolyGlueResult.Success(input)
    }

    override suspend fun measure(label: String, readings: DoubleArray): DoubleArray {
        check(label == "x")
        yield()
        return readings
    }
}
