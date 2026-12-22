package conformance.pairs.kotlin

import kotlinx.coroutines.CoroutineStart
import kotlinx.coroutines.async
import kotlinx.coroutines.runBlocking
import polyglue.support.PolyGlueData
import polyglue.support.PolyGlueStatus

/** Lends and shares bytes with a partner from Kotlin and records each passed case. */
internal class KotlinBufferConsumer(private val partner: BufferPartner, provider: String) {
    private val recorder = KotlinRecorder(provider)

    fun verify() {
        verifyViews()
        verifyRetention()
        verifyCopies()
        verifyRelease()
    }

    private fun verifyViews() {
        val data = KotlinBytes.create(3, 100)
        requireBorrowed(partner.checksum(data) == 5250u, "data-view.scoped-view")
        requireBorrowed(!partner.readsOldView(), "data-view.rejected-escape")
        partner.advance(data)
        val advanced = KotlinBytes.are(data, 4, 100)
        val slice = data.slice(0, 4)
        val refused = recorder.failure { partner.advance(data) } == PolyGlueStatus.InvalidState && KotlinBytes.are(data, 4, 100)
        slice.release()
        partner.advance(data)
        requireBorrowed(advanced && refused && KotlinBytes.are(data, 5, 100), "mutable-data-view.mutation-exclusivity")
    }

    // The call starts at once and takes its own reference, so the caller releases the bytes while it runs.
    private fun verifyRetention() = runBlocking {
        val data = KotlinBytes.create(3, 100)
        val sum = async(start = CoroutineStart.UNDISPATCHED) { partner.sumWhenOpen(data) }
        data.release()
        partner.open()
        requireOwned(sum.await() == 5250u, "async-retention")
        val whole = KotlinBytes.create(3, 100)
        partner.keepSlice(whole, 10, 20)
        whole.release()
        requireOwned(KotlinBytes.are(partner.kept(), 13, 20), "retained-slice")
        partner.drop()
    }

    private fun verifyCopies() {
        val data = KotlinBytes.create(3, 100)
        val before = PolyGlueData.copyCount()[0]
        partner.keep(data)
        val returned = partner.kept()
        val shared = PolyGlueData.copyCount()[0]
        val copy = PolyGlueData.copyOf(KotlinBytes.range(7, 3))
        val after = PolyGlueData.copyCount()[0]
        requireOwned(shared == before && after == before + 1 && KotlinBytes.are(returned, 3, 100) && KotlinBytes.are(copy, 7, 3), "copy-count")
        partner.drop()
    }

    private fun verifyRelease() {
        val created = partner.create(40, 16)
        val data = KotlinBytes.create(3, 100)
        partner.keep(data)
        val shared = recorder.failure { data.write(KotlinBytes.range(60, 100)) }
        partner.drop()
        data.write(KotlinBytes.range(60, 100))
        requireOwned(KotlinBytes.are(created, 40, 16) && shared == PolyGlueStatus.InvalidState && KotlinBytes.are(data, 60, 100), "owner-release")
        val before = Roster.freedCount()
        val tracked = Roster.trackedData()
        partner.keep(tracked)
        tracked.release()
        val held = Roster.freedCount() == before
        partner.drop()
        requireOwned(held && Roster.freedCount() == before + 1, "teardown")
    }

    private fun requireBorrowed(condition: Boolean, name: String) = recorder.require(condition, "buffers.$name", "borrowed-data")

    private fun requireOwned(condition: Boolean, name: String) = recorder.require(condition, "buffers.data-ref.$name", "owned-data")
}
