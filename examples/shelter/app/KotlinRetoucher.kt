package polyglue.example

import kotlinx.coroutines.delay
import kotlinx.coroutines.flow.Flow
import kotlinx.coroutines.flow.asFlow
import kotlinx.coroutines.flow.flowOf
import polyglue.example.shelter.Crowd
import polyglue.example.shelter.Proof
import polyglue.example.shelter.Resident
import polyglue.example.shelter.Retoucher
import polyglue.example.shelter.Sighting
import polyglue.support.PolyGlueData
import polyglue.support.kotlin.PolyGlueResult
import polyglue.support.PolyGlueWeakRef

// A Kotlin retoucher. It reads and brightens the photos C++ lends it, keeps the shared photos it pins or frames and prints new shared photos.
internal class KotlinRetoucher : Retoucher {
    // The view of the last measure call, which ends when that call returns.
    var measured: PolyGlueData? = null
        private set

    var pinned: PolyGlueData? = null
        private set

    // The shared photo of the last proof C++ passed to frame, which the retoucher keeps after the call.
    var framed: PolyGlueData? = null
        private set

    // The shared photos C++ passed to gather and choose, which the retoucher keeps after the calls.
    val kept = mutableListOf<PolyGlueData>()

    // The weak resident C++ passed to notice, which the retoucher keeps after the call without keeping the resident alive.
    var noticed: PolyGlueWeakRef<Resident>? = null
        private set

    override fun measure(photo: PolyGlueData): UInt {
        measured = photo
        return photo.toByteArray().sumOf { it.toUByte().toUInt() }
    }

    override fun brighten(photo: PolyGlueData) {
        photo.write(photo.toByteArray().map { (it + 10).toByte() }.toByteArray())
    }

    override fun pin(photo: PolyGlueData) {
        pinned = photo
    }

    override fun print(size: Int): PolyGlueData {
        val printed = PolyGlueData.allocate(size.toLong())
        printed.write(ByteArray(size) { (7 + it).toByte() })
        return printed
    }

    override fun frame(proof: Proof): Proof {
        framed = proof.photo
        return Proof(PolyGlueData.copyOf(proof.photo.toByteArray().map { (it + 1).toByte() }.toByteArray()), "${proof.caption} framed")
    }

    override fun gather(photos: List<PolyGlueData>, extra: PolyGlueData?): List<PolyGlueData> {
        kept.addAll(photos)
        return listOfNotNull(extra) + photos.reversed()
    }

    override fun shelve(album: Map<String, PolyGlueData>): Map<String, PolyGlueData> {
        album["dusk"]?.let { kept.add(it) }
        return listOfNotNull(album["dawn"]?.let { "dawn" to it }).toMap() + ("noon" to PolyGlueData.copyOf(byteArrayOf(7)))
    }

    override fun choose(photo: PolyGlueData): PolyGlueResult<PolyGlueData, String> {
        kept.add(photo)
        return PolyGlueResult.Success(PolyGlueData.copyOf(photo.toByteArray().map { (it * 2).toByte() }.toByteArray()))
    }

    override fun notice(resident: PolyGlueWeakRef<Resident>): PolyGlueWeakRef<Resident> {
        noticed = resident
        return resident
    }

    override fun pickSighted(sighting: Sighting): PolyGlueWeakRef<Resident> = sighting.backup ?: sighting.target

    override fun redirect(resident: PolyGlueWeakRef<Resident>, sighting: Sighting): Sighting = Sighting("${sighting.name} redirected", resident, sighting.target)

    override fun line(residents: List<PolyGlueWeakRef<Resident>>): List<PolyGlueWeakRef<Resident>> = residents.reversed()

    override fun rooms(rooms: Map<String, PolyGlueWeakRef<Resident>>): Map<String, PolyGlueWeakRef<Resident>> = rooms.filterKeys { it.first() in "aeiou" }

    override fun first(residents: List<PolyGlueWeakRef<Resident>>): PolyGlueResult<PolyGlueWeakRef<Resident>, String> = residents.firstOrNull()?.let { PolyGlueResult.Success(it) } ?: PolyGlueResult.Failure("nobody")

    override fun regroup(crowd: Crowd): Crowd = crowd.copy(members = crowd.members.reversed())

    override fun members(crowd: Crowd): Flow<PolyGlueWeakRef<Resident>> = crowd.members.asFlow()

    override fun crowds(crowd: Crowd): Flow<Crowd> = flowOf(crowd.copy(members = crowd.members.reversed()))

    override suspend fun regroupLater(lead: PolyGlueWeakRef<Resident>, crowd: Crowd): Crowd {
        delay(1)
        return crowd.copy(members = crowd.members.reversed(), lead = PolyGlueResult.Success(lead))
    }
}
