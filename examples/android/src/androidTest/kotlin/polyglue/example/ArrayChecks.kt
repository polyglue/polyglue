@file:OptIn(ExperimentalUnsignedTypes::class)

package polyglue.example

import kotlinx.coroutines.Dispatchers
import kotlinx.coroutines.runBlocking
import kotlinx.coroutines.withContext
import kotlinx.coroutines.withTimeout
import arrays.ListStore
import arrays.Recording
import arrays.Series
import arrays.Store
import polyglue.support.kotlin.PolyGlueResult
import polyglue.support.PolyGlueRuntimeError
import polyglue.support.PolyGlueStatus
import polyglue.support.kotlin.ServiceRegistry

internal object ArrayChecks {
    fun verify() = runBlocking {
        withTimeout(15_000) {
            check(nativeSetCpp() == 0)

            val store = ServiceRegistry.get(Store::class)
            val defaults = store.echo(Recording("x"))
            check(defaults.enabled.contentEquals(booleanArrayOf(true, false)) && defaults.samples == null)
            val samples = floatArrayOf(-0.0f, Float.POSITIVE_INFINITY, Float.NaN)
            val recording = Recording("x", samples = samples)
            val echoed = store.echo(recording)
            val recovered = checkNotNull(echoed.samples)
            check(recovered[0].toRawBits() == Int.MIN_VALUE && recovered[1] == Float.POSITIVE_INFINITY && recovered[2].isNaN())
            check(echoed == recording && echoed.hashCode() == recording.hashCode())
            check(echoed != Recording("x", samples = floatArrayOf(0.0f, Float.POSITIVE_INFINITY, Float.NaN)))
            check(store.echo(Recording("x", samples = floatArrayOf())).samples?.isEmpty() == true)

            val exact = ulongArrayOf(ULong.MAX_VALUE, 9_007_199_254_740_993uL)
            val wide = store.wide(exact)
            check(wide.contentEquals(exact))
            val success = store.inspect(recovered)
            val failure = store.inspect(null)
            check(success is PolyGlueResult.Success && success.value.contentEquals(recovered))
            check(failure is PolyGlueResult.Failure && failure.error.contentEquals(booleanArrayOf(true, false)))

            val readings = doubleArrayOf(-0.0, Double.MIN_VALUE, Double.NEGATIVE_INFINITY, Double.NaN)
            check(store.measure("x", readings).contentEquals(readings))

            ServiceRegistry.set(Store::class, KotlinArrayStore(), this)
            check(withContext(Dispatchers.IO) { nativeVerify() })
            ServiceRegistry.clear(Store::class)

            verifyLists(this)
        }
    }

    private suspend fun verifyLists(scope: kotlinx.coroutines.CoroutineScope) {
        check(nativeSetCppLists() == 0)

        val store = ServiceRegistry.get(ListStore::class)
        val series = Series(floats = listOf(-0.0f, Float.POSITIVE_INFINITY, Float.NaN))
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

        val good = store.inspect(recovered)
        val bad = store.inspect(null)
        check(good == PolyGlueResult.Success(recovered))
        check(bad == PolyGlueResult.Failure(listOf(true, false, true)))
        val readings = listOf(-0.0, Double.MIN_VALUE, Double.NEGATIVE_INFINITY, Double.NaN, -0.0)
        check(store.measure("x", readings) == readings)
        verifyValueLists(store)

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
        val record = Series(names = requested, blobs = listOf(leaf, byteArrayOf(), leaf))
        val echoed = store.echo(record)
        check(echoed == record && echoed.hashCode() == record.hashCode())
        check(echoed.blobs?.map { it.toList() } == listOf(listOf<Byte>(0, -1), emptyList(), listOf<Byte>(0, -1)))
        check(store.echo(Series(blobs = emptyList())).blobs?.isEmpty() == true)
        check(store.echo(Series()).blobs == null)
        check(store.transfer("x", record) == PolyGlueResult.Success(record))
        val failure = store.transfer("x", null)
        check(failure == PolyGlueResult.Failure(listOf(byteArrayOf(0, -1), byteArrayOf())))
    }

    private external fun nativeSetCpp(): Int
    private external fun nativeVerify(): Boolean
    private external fun nativeSetCppLists(): Int
    private external fun nativeVerifyLists(): Boolean
}
