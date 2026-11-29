@file:OptIn(ExperimentalUnsignedTypes::class)

package polyglue.example

import kotlinx.coroutines.Dispatchers
import kotlinx.coroutines.runBlocking
import kotlinx.coroutines.withContext
import kotlinx.coroutines.withTimeout
import polyglue.generated.arrays.Packet
import polyglue.generated.arrays.StoreBinding
import polyglue.support.PolyGlueContext
import polyglue.support.PolyGlueProvider
import polyglue.support.PolyGlueResult

internal object ArrayChecks {
    fun verify(control: LongArray, context: PolyGlueContext) = runBlocking {
        withTimeout(15_000) {
            val nativeOwner = LongArray(4)
            check(nativeBind(control, nativeOwner) == 0)

            try {
                val partialElement = arrayOf<ByteArray?>(byteArrayOf(1, 2, 3))
                check(nativePacked(nativeOwner, 1, LongArray(1), partialElement, LongArray(1), arrayOfNulls(1)) == 1)
                val invalidBoolean = arrayOf(byteArrayOf(), byteArrayOf(2), null, null)
                check(nativePacked(nativeOwner, 0, LongArray(4), invalidBoolean, LongArray(4), arrayOfNulls(4)) == 1)

                PolyGlueProvider.retainingNative(nativeOwner).use { owner ->
                    StoreBinding.connect(owner, context) { store ->
                        val defaults = store.echo(Packet("x"))
                        check(defaults.enabled.contentEquals(booleanArrayOf(true, false)) && defaults.samples == null)
                        val samples = floatArrayOf(-0.0f, Float.POSITIVE_INFINITY, Float.NaN)
                        val packet = Packet("x", samples = samples)
                        samples.fill(2.0f)
                        val echoed = store.echo(packet)
                        echoed.samples?.fill(3.0f)
                        val recovered = checkNotNull(echoed.samples)
                        check(recovered[0].toRawBits() == Int.MIN_VALUE && recovered[1] == Float.POSITIVE_INFINITY && recovered[2].isNaN())
                        check(echoed == packet && echoed.hashCode() == packet.hashCode())
                        check(echoed != Packet("x", samples = floatArrayOf(0.0f, Float.POSITIVE_INFINITY, Float.NaN)))
                        check(store.echo(Packet("x", samples = floatArrayOf())).samples?.isEmpty() == true)

                        val exact = ulongArrayOf(ULong.MAX_VALUE, 9_007_199_254_740_993uL)
                        val wide = store.wide(exact)
                        check(wide.contentEquals(exact))
                        wide.fill(0uL)
                        check(exact[0] == ULong.MAX_VALUE)
                        val success = store.inspect(recovered)
                        val failure = store.inspect(null)
                        check(success is PolyGlueResult.Success && success.value.contentEquals(recovered))
                        check(failure is PolyGlueResult.Failure && failure.error.contentEquals(booleanArrayOf(true, false)))

                        val readings = doubleArrayOf(-0.0, Double.MIN_VALUE, Double.NEGATIVE_INFINITY, Double.NaN)
                        check(store.measure("x", readings).contentEquals(readings))
                    }
                }
            } finally {
                check(nativeRelease(nativeOwner) == 0)
            }

            StoreBinding.bind(KotlinArrayStore(), context, this).use { owner ->
                val ticket = owner.retainNativeOwner()

                try {
                    check(withContext(Dispatchers.IO) { nativeVerify(control, ticket) })
                } finally {
                    check(nativeRelease(ticket) == 0)
                }
            }
        }
    }

    private external fun nativeBind(context: LongArray, output: LongArray): Int
    private external fun nativeRelease(owner: LongArray): Int
    private external fun nativeVerify(context: LongArray, owner: LongArray): Boolean
    private external fun nativePacked(owner: LongArray, operation: Int, input: LongArray, inputBytes: Array<ByteArray?>, output: LongArray, outputBytes: Array<ByteArray?>): Int
}
