@file:OptIn(ExperimentalUnsignedTypes::class)

package polyglue.example

import kotlinx.coroutines.Dispatchers
import kotlinx.coroutines.runBlocking
import kotlinx.coroutines.withContext
import kotlinx.coroutines.withTimeout
import polyglue.generated.arrays.ListStore
import polyglue.generated.arrays.Packet
import polyglue.generated.arrays.Series
import polyglue.generated.arrays.Store
import polyglue.generated.arrays.clear
import polyglue.generated.arrays.get
import polyglue.generated.arrays.set
import polyglue.support.PolyGlueResult
import polyglue.support.PolyGlueRuntimeError
import polyglue.support.PolyGlueStatus
import polyglue.support.ServiceRegistry

internal object ArrayChecks {
    fun verify() = runBlocking {
        withTimeout(15_000) {
            check(nativeSetCpp() == 0)

            val partialElement = arrayOf<ByteArray?>(byteArrayOf(1, 2, 3))
            check(rejection { nativePacked(1, LongArray(1), partialElement, LongArray(1), arrayOfNulls(1)) } == PolyGlueStatus.InvalidArgument.code)
            val invalidBoolean = arrayOf(byteArrayOf(), byteArrayOf(2), null, null)
            check(rejection { nativePacked(0, LongArray(4), invalidBoolean, LongArray(4), arrayOfNulls(4)) } == PolyGlueStatus.InvalidArgument.code)

            ServiceRegistry.get(Store::class).use { store ->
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

            ServiceRegistry.set(Store::class, KotlinArrayStore(), this)
            check(withContext(Dispatchers.IO) { nativeVerify() })
            ServiceRegistry.clear(Store::class)

            verifyLists(this)
        }
    }

    private suspend fun verifyLists(scope: kotlinx.coroutines.CoroutineScope) {
        check(nativeSetCppLists() == 0)

        val truncated = arrayOf(null, byteArrayOf(1, 2, 3))
        check(rejection { nativePackedList(1, longArrayOf(1, 0), truncated, LongArray(2), arrayOfNulls(2)) } == PolyGlueStatus.InvalidArgument.code)
        val malformed = java.nio.ByteBuffer.allocate(17).order(java.nio.ByteOrder.LITTLE_ENDIAN)
        malformed.putLong(1).putLong(2).put(-1)
        check(rejection { nativePackedList(3, LongArray(1), arrayOf(malformed.array()), LongArray(1), arrayOfNulls(1)) } == PolyGlueStatus.InvalidArgument.code)
        malformed.putLong(8, 1)
        check(rejection { nativePackedList(3, LongArray(1), arrayOf(malformed.array()), LongArray(1), arrayOfNulls(1)) } == PolyGlueStatus.InvalidArgument.code)

        ServiceRegistry.get(ListStore::class).use { store ->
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

        ServiceRegistry.set(ListStore::class, KotlinListStore(), scope)
        check(withContext(Dispatchers.IO) { nativeVerifyLists() })
        ServiceRegistry.clear(ListStore::class)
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

    // A malformed input is rejected either before the C call, which only returns the status, or by the C call, which raises it with its details.
    private fun rejection(call: () -> Int): Int {
        try {
            return call()
        } catch (failure: PolyGlueRuntimeError) {
            return failure.status.code
        }
    }

    private external fun nativeSetCpp(): Int
    private external fun nativeVerify(): Boolean
    private external fun nativePacked(operation: Int, input: LongArray, inputBytes: Array<ByteArray?>, output: LongArray, outputBytes: Array<ByteArray?>): Int
    private external fun nativeSetCppLists(): Int
    private external fun nativeVerifyLists(): Boolean
    private external fun nativePackedList(operation: Int, input: LongArray, inputBytes: Array<ByteArray?>, output: LongArray, outputBytes: Array<ByteArray?>): Int
}
