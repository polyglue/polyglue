@file:OptIn(ExperimentalUnsignedTypes::class)

package polyglue.example

import kotlinx.coroutines.Dispatchers
import kotlinx.coroutines.runBlocking
import kotlinx.coroutines.withContext
import kotlinx.coroutines.withTimeout
import polyglue.generated.arrays.ListStore
import polyglue.generated.arrays.ListStoreBinding
import polyglue.generated.arrays.Packet
import polyglue.generated.arrays.Series
import polyglue.generated.arrays.StoreBinding
import polyglue.support.PolyGlueContext
import polyglue.support.PolyGlueProvider
import polyglue.support.PolyGlueResult
import polyglue.support.PolyGlueRuntimeError
import polyglue.support.PolyGlueStatus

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
                    check(withContext(Dispatchers.IO) { nativeVerify(ticket) })
                } finally {
                    check(nativeRelease(ticket) == 0)
                }
            }

            verifyLists(control, context, this)
        }
    }

    private suspend fun verifyLists(control: LongArray, context: PolyGlueContext, scope: kotlinx.coroutines.CoroutineScope) {
        val nativeOwner = LongArray(4)
        check(nativeBindLists(control, nativeOwner) == 0)

        try {
            val truncated = arrayOf(null, byteArrayOf(1, 2, 3))
            check(nativePackedList(nativeOwner, 1, longArrayOf(1, 0), truncated, LongArray(2), arrayOfNulls(2)) == 1)
            val malformed = java.nio.ByteBuffer.allocate(17).order(java.nio.ByteOrder.LITTLE_ENDIAN)
            malformed.putLong(1).putLong(2).put(-1)
            check(nativePackedList(nativeOwner, 3, LongArray(1), arrayOf(malformed.array()), LongArray(1), arrayOfNulls(1)) == 1)
            malformed.putLong(8, 1)
            check(nativePackedList(nativeOwner, 3, LongArray(1), arrayOf(malformed.array()), LongArray(1), arrayOfNulls(1)) == 1)

            PolyGlueProvider.retainingNative(nativeOwner).use { owner ->
                ListStoreBinding.connect(owner, context) { store ->
                    val samples = mutableListOf(-0.0f, Float.POSITIVE_INFINITY, Float.NaN)
                    val series = Series(floats = samples)
                    samples.clear()
                    val echoed = store.echo(series)
                    val recovered = checkNotNull(echoed.floats)
                    check(echoed == series && echoed.hashCode() == series.hashCode())
                    check(recovered[0].toRawBits() == Int.MIN_VALUE && recovered[1].isInfinite() && recovered[2].isNaN())
                    check(echoed != Series(floats = listOf(0.0f, Float.POSITIVE_INFINITY, Float.NaN)))
                    check(store.echo(Series(floats = emptyList())).floats?.isEmpty() == true)
                    check(store.echo(Series()).floats == null)
                    check(echoed.switches == listOf(true, false, true) && echoed.exact == listOf(ULong.MAX_VALUE, 9_007_199_254_740_993uL))
                    check(echoed.signed8 == listOf(Byte.MIN_VALUE, Byte.MAX_VALUE) && echoed.unsigned8 == listOf(0u.toUByte(), UByte.MAX_VALUE))
                    check(echoed.signed16 == listOf(Short.MIN_VALUE, Short.MAX_VALUE) && echoed.unsigned16 == listOf(0u.toUShort(), UShort.MAX_VALUE))
                    check(echoed.signed32 == listOf(Int.MIN_VALUE, Int.MAX_VALUE) && echoed.unsigned32 == listOf(0u, UInt.MAX_VALUE))
                    check(echoed.signed64 == listOf(Long.MIN_VALUE, Long.MAX_VALUE))
                    val change = runCatching { (echoed.exact as MutableList<ULong>)[0] = 0uL }.exceptionOrNull()
                    check(change is UnsupportedOperationException && echoed.exact[0] == ULong.MAX_VALUE)

                    val good = store.inspect(recovered)
                    val bad = store.inspect(null)
                    check(good == PolyGlueResult.Success(recovered))
                    check(bad == PolyGlueResult.Failure(listOf(true, false, true)))
                    val source = mutableListOf(1.5f, 1.5f)
                    val snapshot = PolyGlueResult.Success(source as List<Float>)
                    source.clear()
                    check(snapshot == PolyGlueResult.Success(listOf(1.5f, 1.5f)))
                    val readings = listOf(-0.0, Double.MIN_VALUE, Double.NEGATIVE_INFINITY, Double.NaN, -0.0)
                    check(store.measure("x", readings) == readings)
                    verifyValueLists(store)
                }
            }
        } finally {
            check(nativeRelease(nativeOwner) == 0)
        }

        ListStoreBinding.bind(KotlinListStore(), context, scope).use { owner ->
            val ticket = owner.retainNativeOwner()

            try {
                check(withContext(Dispatchers.IO) { nativeVerifyLists(ticket) })
            } finally {
                check(nativeRelease(ticket) == 0)
            }
        }
    }

    private suspend fun verifyValueLists(store: ListStore) {
        val text = "\uFEFFe\u0301\u0000💡"
        val requested = listOf(text, "", text)
        check(store.texts(requested) == requested && store.texts(emptyList()).isEmpty())
        check(store.echo(Series()).names == listOf("first", "", "first"))
        val invalid = runCatching { store.texts(listOf("\uD800")) }.exceptionOrNull()
        check(invalid is PolyGlueRuntimeError && invalid.status == PolyGlueStatus.InvalidArgument)
        val oversized = java.util.Collections.nCopies(4_194_305, "")
        val tooLarge = runCatching { store.texts(oversized) }.exceptionOrNull()
        check(tooLarge is PolyGlueRuntimeError && tooLarge.status == PolyGlueStatus.ResourceExhausted)

        val leaf = byteArrayOf(0, -1)
        val source = mutableListOf(leaf, byteArrayOf(), leaf)
        val record = Series(names = requested, blobs = source)
        leaf.fill(7)
        source.clear()
        val echoed = store.echo(record)
        val copied = checkNotNull(echoed.blobs)
        copied.first().fill(9)
        check(echoed == record && echoed.hashCode() == record.hashCode())
        check(copied.last().contentEquals(byteArrayOf(0, -1)))
        check(echoed.blobs?.first()?.contentEquals(byteArrayOf(0, -1)) == true)
        check(store.echo(Series(blobs = emptyList())).blobs?.isEmpty() == true)
        check(store.echo(Series()).blobs == null)
        check(store.transfer("x", record) == PolyGlueResult.Success(record))
        val failure = store.transfer("x", null)
        check(failure is PolyGlueResult.Failure)
        failure.error.first().fill(8)
        check(failure == PolyGlueResult.Failure(listOf(byteArrayOf(0, -1), byteArrayOf())))
    }

    private external fun nativeBind(context: LongArray, output: LongArray): Int
    private external fun nativeRelease(owner: LongArray): Int
    private external fun nativeVerify(owner: LongArray): Boolean
    private external fun nativePacked(owner: LongArray, operation: Int, input: LongArray, inputBytes: Array<ByteArray?>, output: LongArray, outputBytes: Array<ByteArray?>): Int
    private external fun nativeBindLists(context: LongArray, output: LongArray): Int
    private external fun nativeVerifyLists(owner: LongArray): Boolean
    private external fun nativePackedList(owner: LongArray, operation: Int, input: LongArray, inputBytes: Array<ByteArray?>, output: LongArray, outputBytes: Array<ByteArray?>): Int
}
