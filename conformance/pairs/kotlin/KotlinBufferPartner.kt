package conformance.pairs.kotlin

import kotlinx.coroutines.channels.Channel
import polyglue.support.PolyGlueData
import polyglue.support.PolyGlueRuntimeError
import polyglue.support.PolyGlueStatus

/** The partner that Kotlin implements for views and shared bytes. */
internal class KotlinBufferPartner : BufferPartner {
    private val gate = Channel<Unit>(Channel.UNLIMITED)
    private var view: PolyGlueData? = null
    private var stored: PolyGlueData? = null

    override fun checksum(data: PolyGlueData): UInt {
        view = data
        return KotlinBytes.sum(data)
    }

    override fun readsOldView(): Boolean {
        try {
            checkNotNull(view).toByteArray()
            return true
        } catch (error: PolyGlueRuntimeError) {
            if (error.status != PolyGlueStatus.StaleHandle) {
                throw error
            }
        }

        return false
    }

    override fun advance(data: PolyGlueData) {
        data.write(data.toByteArray().map { (it + 1).toByte() }.toByteArray())
    }

    override fun keep(data: PolyGlueData) {
        drop()
        stored = data
    }

    override fun keepSlice(data: PolyGlueData, offset: Int, length: Int) {
        drop()
        stored = data.slice(offset.toLong(), length.toLong())
        data.release()
    }

    override fun kept(): PolyGlueData = checkNotNull(stored)

    override fun drop() {
        stored?.release()
        stored = null
    }

    override fun create(first: Int, size: Int): PolyGlueData {
        keep(KotlinBytes.create(first, size))
        return kept()
    }

    override suspend fun sumWhenOpen(data: PolyGlueData): UInt {
        gate.receive()
        val sum = KotlinBytes.sum(data)
        data.release()
        return sum
    }

    override fun open() {
        gate.trySend(Unit).getOrThrow()
    }
}
