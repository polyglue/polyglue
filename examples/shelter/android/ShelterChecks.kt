package polyglue.example

import java.lang.ref.WeakReference
import java.time.Duration
import java.time.Instant
import java.time.LocalDate
import java.util.UUID
import kotlin.concurrent.thread
import kotlinx.coroutines.CompletableDeferred
import kotlinx.coroutines.CoroutineScope
import kotlinx.coroutines.CoroutineStart
import kotlinx.coroutines.Deferred
import kotlinx.coroutines.Dispatchers
import kotlinx.coroutines.async
import kotlinx.coroutines.delay
import kotlinx.coroutines.flow.take
import kotlinx.coroutines.flow.toList
import kotlinx.coroutines.runBlocking
import kotlinx.coroutines.withTimeout
import polyglue.example.shelter.Agenda
import polyglue.example.shelter.Animal
import polyglue.example.shelter.Clinic
import polyglue.example.shelter.Collar
import polyglue.example.shelter.Crowd
import polyglue.example.shelter.Dog
import polyglue.example.shelter.Groomer
import polyglue.example.shelter.Kennel
import polyglue.example.shelter.Leash
import polyglue.example.shelter.Pack
import polyglue.example.shelter.PageString
import polyglue.example.shelter.Proof
import polyglue.example.shelter.Refusal
import polyglue.example.shelter.Resident
import polyglue.example.shelter.Setup
import polyglue.example.shelter.Shelter
import polyglue.example.shelter.Sighting
import polyglue.example.shelter.Spot
import polyglue.example.shelter.Stride
import polyglue.example.shelter.Verdict
import polyglue.example.shelter.Visit
import polyglue.example.shelter.Walk
import polyglue.example.shelter.VisitPage
import polyglue.example.shelter.Watch
import polyglue.example.shelter.clear
import polyglue.example.shelter.contains
import polyglue.example.shelter.get
import polyglue.example.shelter.toWeakRef
import polyglue.support.CancellationSource
import polyglue.support.CancellationToken
import polyglue.support.PolyGlueData
import polyglue.support.kotlin.PolyGlueResult
import polyglue.support.PolyGlueRuntimeError
import polyglue.support.PolyGlueStatus
import polyglue.support.PolyGlueWeakRef
import polyglue.support.kotlin.ServiceRegistry

// A Kotlin dog that C++ calls through the base interfaces it inherits.
internal class KotlinDog(private val label: String) : Dog {
    override fun name(): String = label

    override fun name(formal: Boolean): String = if (formal) "Sir $label" else label

    override fun legs(): Int = 4

    override fun bark(times: Int): String = List(times) { "arf" }.joinToString(" ")
}

// A Kotlin watch that reads the token C++ lends it and keeps its own observation.
internal class KotlinWatch : Watch {
    var kept: CancellationToken? = null

    override fun stopped(cancellation: CancellationToken): Boolean {
        kept = cancellation.retain()
        return cancellation.isCancelled
    }
}

internal object ShelterChecks {
    fun verify() {
        verifyShelter()
        verifyRelease()
        verifyCancellation(Clinic.shared())
        verifyAsyncStream(Clinic.shared())
        verifyAsyncResults(Clinic.create())
        verifyFactories()
        verifyGroomer()
        verifyKennel()
        FeederChecks.verify()
        StreamLifecycleChecks.verify()
        ValueLifecycleChecks.verify()
        AsyncLifecycleChecks.verify()
    }

    // Nothing sets the groomer. The first C++ call through its slot creates the Kotlin class the IDL names, once, and a cleared slot stays empty.
    private fun verifyGroomer() {
        check(!ServiceRegistry.contains(Groomer::class) && KotlinGroomer.created.get() == 0)
        check(Setup.verifyGroomer() == 1)
        check(Setup.verifyGroomer() == 1 && KotlinGroomer.created.get() == 1)
        check(Setup.brushed() == "[brush 0][brush 1][brush 2]")
        check(Setup.tagged() == "bo,pup") { "C++ awaits a Kotlin async operation that takes a collar and returns dogs" }
        check(Setup.proofed() == "[proof 0:07][proof 1:17]") { "C++ reads DataRef values inside the stream items of a Kotlin flow" }
        check(Setup.picked() == "Sir max") { "A Kotlin implementation names the dog a C++ callback returns" }
        check(Setup.paced() == "go,stop") { "C++ calls the lap callback a Kotlin implementation returns after the call" }
        check(Setup.listened() == "-1,2") { "A Kotlin implementation takes an absent and a present optional C++ callback" }
        check(Setup.walked() == "route,follow,limits,attempt") { "C++ and a Kotlin implementation exchange lap callbacks inside records, lists and results" }
        check(Setup.coursed() == "2,true,false") { "A Kotlin implementation calls C++ callbacks that take and return Kotlin functions" }
        check(Setup.strode() == "stride,follow,boards,1") { "C++ and a Kotlin implementation exchange lap callbacks inside variants and maps" }
        check(Setup.awaited() == "pacing,lineup,once,-1,2") { "C++ owns the Kotlin lap functions async Kotlin operations complete with and lends them one-shot and optional C++ callbacks" }
        check(Setup.strolled() == "1:12") { "A Kotlin implementation calls the C++ callback of an async operation from its coroutine" }
        // A PolyGlueData is writable only while it is the sole owner of its bytes, so the writes prove the stream released every owner it held for its items.
        KotlinGroomer.streamedPhotos.forEach { it.write(byteArrayOf(1, 2)) }
        check(KotlinGroomer.streamedPhotos.size == 2 && KotlinGroomer.streamedPhotos.all { it.toByteArray().toList() == listOf<Byte>(1, 2) }) { "The glue keeps no owner of a DataRef a Kotlin flow streams inside a record" }
        check(Setup.mounted() == "dusk mounted:89" && KotlinGroomer.mountedPhotos.map { it.toByteArray().toList() } == listOf(listOf<Byte>(7), listOf<Byte>(8, 9))) { "An async Kotlin implementation receives DataRef values inside records and lists and returns one inside an optional record" }
        // A PolyGlueData is writable only while it is the sole owner of its bytes, so the write proves the glue released the owner the groomer transferred inside its result.
        val freshPrint = KotlinGroomer.freshPrint
        freshPrint?.write(byteArrayOf(1, 2))
        check(freshPrint?.toByteArray()?.toList() == listOf<Byte>(1, 2)) { "The glue keeps no owner of a DataRef an async Kotlin implementation returns inside a record" }
        check(Setup.rinsed() == "67" && KotlinGroomer.rinsedPhoto?.toByteArray()?.toList() == listOf<Byte>(5, 6)) { "An async Kotlin implementation keeps the DataRef it receives and returns a new one" }
        ServiceRegistry.clear(Groomer::class)
        check(status { Setup.verifyGroomer() } == PolyGlueStatus.MissingService && KotlinGroomer.created.get() == 1)
        val groomer = KotlinGroomer()
        check(Setup.groomWith(groomer, "fido") == "groomed fido")
        check(runBlocking { Setup.relay(groomer).groom("max") } == "groomed max")
        verifyDeclaredToken(groomer)
    }

    // A Kotlin implementation reads the declared token of its async operation while it runs, and cancelling that token also cancels the call.
    private fun verifyDeclaredToken(groomer: KotlinGroomer) = runBlocking {
        withTimeout(15_000) {
            val source = CancellationSource()
            val resting = async { runCatching { Setup.relay(groomer).rest(source.token()) } }

            while (!KotlinGroomer.resting.get()) {
                delay(1)
            }

            source.cancel()
            val failure = resting.await().exceptionOrNull() as? PolyGlueRuntimeError
            check(failure?.status == PolyGlueStatus.Cancelled)

            while (!KotlinGroomer.rested.get()) {
                delay(1)
            }
        }
    }

    // A constructor that throws fails the first call with its message, and later calls say that a failed creation is not retried.
    private fun verifyKennel() {
        val kennel = ServiceRegistry.get(Kennel::class)
        val failed = error { kennel.open() }
        check(failed.status == PolyGlueStatus.ProviderFailed && failed.details?.operation == "shelter.Kennel" && failed.details?.phase == "create")
        check(failed.details?.message?.contains("Creating polyglue.example.KotlinKennel for shelter.Kennel failed: java.lang.IllegalStateException: The kennel has no door 🐕") == true)
        val later = error { kennel.open() }
        check(later.status == PolyGlueStatus.MissingService && later.details?.message?.contains("A failed creation is not retried") == true)
    }

    private fun error(action: () -> Unit): PolyGlueRuntimeError = try {
        action()
        throw IllegalStateException("The call must fail")
    } catch (failure: PolyGlueRuntimeError) {
        failure
    }

    // create() opens a new C++ clinic each time, and shared() always returns the one shared clinic, whose async operations Kotlin awaits.
    private fun verifyFactories() = runBlocking {
        withTimeout(15_000) {
            val shared = Clinic.shared()
            val opened = Clinic.opened()
            check(Clinic.shared().treat("rex", CancellationSource().token()) == "treated rex")
            check(Clinic.opened() == opened)

            val created = Clinic.create()
            check(Clinic.opened() == opened + 1)
            check(created.treat("max", CancellationSource().token()) == "treated max")
            check(shared.treat("bo", CancellationSource().token()) == "treated bo")
            check(Clinic.vaccinate("rex", 3) == "rex vaccinated in 3 minutes") { "Kotlin awaits a static async C++ operation" }
            val refused = runCatching { Clinic.vaccinate("rex", 0) }.exceptionOrNull() as? PolyGlueRuntimeError
            check(refused?.status == PolyGlueStatus.InvalidArgument && refused.details?.message == "minutes must be positive") { "A failed static async operation keeps its status and message" }
        }
    }

    private fun verifyShelter() {
        val shelter = Shelter.create()
        verifyInheritance(shelter)
        verifyGenerics(shelter)
        verifyAgenda(shelter)
        verifyVerdicts(shelter)
        verifyPacks(shelter)
        verifyStreams(shelter)
        verifyWeakReferences(shelter)
    }

    // A weak reference never keeps its resident alive. C++ keeps one, a Kotlin implementation receives and returns one, and every copy locks to null once the last owner is released.
    private fun verifyWeakReferences(shelter: Shelter) {
        val resident = shelter.admit("rex", false)
        val weak = resident.toWeakRef()
        check(!weak.isEmpty && lockedName(weak) == "rex") { "Kotlin weakens a resident that C++ implements" }
        shelter.remember(weak)
        check(lockedName(shelter.recall()) == "rex") { "C++ keeps a weak reference Kotlin passed and returns a copy" }
        val retoucher = KotlinRetoucher()
        check(shelter.recognize(retoucher, weak) == "rex") { "A Kotlin implementation receives and returns a weak reference" }

        // A sighting crosses with its target and optional backup, and C++ marks its name. C++ then hands it to the Kotlin retoucher, which picks the backup and redirects the sighting to it.
        val other = shelter.admit("ivy", false)
        val backup = other.toWeakRef()
        val sighted = shelter.resight(Sighting("door", weak, backup))
        check(sighted.name == "door!" && lockedName(sighted.target) == "rex" && sighted.backup?.let { lockedName(it) } == "ivy") { "A weak reference crosses inside a record and an optional" }
        check(shelter.resight(Sighting("gate", weak, null)).backup == null) { "An absent optional weak reference crosses as null" }
        val relayed = shelter.relaySighting(retoucher, Sighting("hall", weak, backup))
        check(relayed.name == "hall redirected" && lockedName(relayed.target) == "ivy" && relayed.backup?.let { lockedName(it) } == "rex") { "A Kotlin implementation receives and returns weak references inside values" }

        // A list, a map and a result of weak references cross into C++ and into the Kotlin retoucher, and every copy stays weak.
        val roster = shelter.roster(retoucher, listOf(weak, backup), mapOf("attic" to weak, "barn" to backup, "oak" to backup))
        check(roster.map { lockedName(it) } == listOf("rex", "ivy", "rex", "rex", "ivy")) { "Lists, maps and results of weak references cross both ways" }
        val occupant = shelter.occupant(mapOf("attic" to weak), "attic")
        check(occupant is PolyGlueResult.Success && lockedName(occupant.value) == "rex") { "A result holds a weak reference" }
        check((shelter.occupant(mapOf("attic" to weak), "cellar") as? PolyGlueResult.Failure)?.error == "cellar is empty") { "A result fails without a weak reference" }
        // A record carries weak references in a list, a map and a result, into C++ and into the Kotlin retoucher.
        val crowd = Crowd(listOf(weak, backup), mapOf("attic" to weak), PolyGlueResult.Success(backup))
        val crowds = listOf(shelter.regroup(crowd), shelter.relayCrowd(retoucher, crowd))
        check(crowds.all { regrouped -> regrouped.members.map { lockedName(it) } == listOf("ivy", "rex") && regrouped.rooms["attic"]?.let { lockedName(it) } == "rex" && (regrouped.lead as? PolyGlueResult.Success)?.value?.let { lockedName(it) } == "ivy" }) { "A record holds weak references in a list, a map and a result" }
        // Weak references cross async operations directly and inside records, into C++ and into the async operation of the Kotlin retoucher.
        val clinic = Clinic.create()
        val noticed = runBlocking { clinic.noticeLater(weak) }
        val later = runBlocking { listOf(clinic.regroupLater(weak, crowd), clinic.relayLater(retoucher, weak, crowd)) }
        // Weak references cross streams directly and inside records, from C++ and from the flows of the Kotlin retoucher.
        val streamed = runBlocking { shelter.members(crowd).toList() }
        val streamedCrowds = runBlocking { shelter.crowds(crowd).toList() }
        val relayedMembers = shelter.relayMembers(retoucher, crowd)
        check(streamed.map { lockedName(it) } == listOf("rex", "ivy") && streamedCrowds.size == 2 && streamedCrowds.all { item -> item.members.map { lockedName(it) } == listOf("rex", "ivy") && item.rooms["attic"]?.let { lockedName(it) } == "rex" } && relayedMembers.map { lockedName(it) } == listOf("rex", "ivy", "ivy", "rex")) { "Weak references cross streams both ways" }
        check(lockedName(noticed) == "rex" && later.all { regrouped -> regrouped.members.map { lockedName(it) } == listOf("ivy", "rex") && regrouped.rooms["attic"]?.let { lockedName(it) } == "rex" && (regrouped.lead as? PolyGlueResult.Success)?.value?.let { lockedName(it) } == "rex" }) { "Weak references cross async operations both ways" }

        other.release()
        check(shelter.roster(retoucher, listOf(weak, backup), emptyMap()).map { lockedName(it) } == listOf("rex", "rex")) { "A released resident drops out of the roster" }
        resident.release()
        check(roster.all { lockedName(it) == null } && (occupant as PolyGlueResult.Success).value.let { lockedName(it) } == null) { "Weak references in lists and results lock to null once the last owner is released" }
        check((crowds + later + streamedCrowds).all { regrouped -> regrouped.members.all { lockedName(it) == null } && regrouped.rooms.values.all { lockedName(it) == null } } && lockedName(noticed) == null && (streamed + relayedMembers).all { lockedName(it) == null }) { "Weak references a record holds lock to null once the last owner is released" }
        check(lockedName(weak) == null && lockedName(shelter.recall()) == null && lockedName(sighted.target) == null && lockedName(relayed.target) == null) { "Every weak copy locks to null once the last owner is released" }
        check(retoucher.noticed?.let { lockedName(it) } == null && shelter.recognize(retoucher, weak) == "gone") { "A weak reference a Kotlin implementation kept locks to null too" }
        check(status { KotlinResident("ace").toWeakRef() } == PolyGlueStatus.InvalidArgument) { "A Kotlin implementation has no native owner to weaken" }
    }

    // Locks a weak resident, reads its name and releases the strong reference at once, so the check never keeps the resident alive.
    private fun lockedName(weak: PolyGlueWeakRef<Resident>): String? {
        val locked = weak.lock() ?: return null

        try {
            return locked.name()
        } finally {
            locked.release()
        }
    }

    // The collector releases the shelter the earlier checks dropped, and release() releases one at once for an object that holds something heavy.
    private fun verifyRelease() {
        awaitCollected("Collecting the last Kotlin reference releases the C++ shelter") { Shelter.alive() == 0 }

        val shelter = Shelter.create()
        check(Shelter.alive() == 1)
        shelter.release()
        check(Shelter.alive() == 0)
        shelter.release()
        check(status { shelter.describe(KotlinDog("rex")) } == PolyGlueStatus.StaleHandle)
    }

    // The collector runs when the runtime decides, so the check asks for it until the condition holds or the time runs out.
    private fun awaitCollected(message: String, condition: () -> Boolean) {
        val deadline = System.nanoTime() + 10_000_000_000L

        while (!condition()) {
            check(System.nanoTime() < deadline) { message }
            Runtime.getRuntime().gc()
            Thread.sleep(10)
        }
    }

    // C++ calls a Kotlin dog as an Animal, Kotlin casts a C++ root reference to Dog, and a proxy passed as a base interface keeps its own provider.
    private fun verifyInheritance(shelter: Shelter) {
        check(shelter.describe(KotlinDog("rex")) == "rex has 4 legs")
        check(shelter.isDog(KotlinDog("ace")))

        val resident = shelter.admit("fido", true)
        check(resident.name() == "fido")

        val dog = checkNotNull(Dog.cast(resident))

        check(dog.bark(2) == "woof woof" && dog.legs() == 4 && dog.name() == "fido")
        check(dog.name(true) == "Sir fido" && shelter.title(dog) == "Sir fido" && shelter.title(KotlinDog("rex")) == "Sir rex")
        val animal: Animal = dog
        check(shelter.describe(animal) == "fido has 4 legs")
        check(shelter.isDog(dog))

        val tag = shelter.admit("tag", false)
        check(tag.name() == "tag" && Dog.cast(tag) == null && !shelter.isDog(tag))
    }

    // Each concrete instance of Page is its own class, and the specialize name is a typealias of it.
    private fun verifyGenerics(shelter: Shelter) {
        val page: VisitPage = shelter.visits(2)
        check(page.total == 2 && page.items.map { it.name } == listOf("visit 0", "visit 1") && page.items[1].minutes == 20)
        check(shelter.tally(PageString(listOf("ab", "cde"))) == 5 && shelter.tally(PageString(listOf("x"), 10)) == 11)
    }

    // Results cross inside records, optionals and lists and as parameters, in both call directions.
    private fun verifyVerdicts(shelter: Shelter) {
        val verdict = Verdict(PolyGlueResult.Success(4), PolyGlueResult.Failure(Visit("ana", 3)), listOf(PolyGlueResult.Success(1), PolyGlueResult.Failure(Refusal.FULL)), null)
        val reviewed = shelter.review(verdict)
        check(reviewed.points == PolyGlueResult.Success(5) && reviewed.note == PolyGlueResult.Failure(Visit("ana", 3)) && reviewed.pending == null)
        check(reviewed.history == listOf(PolyGlueResult.Failure(Refusal.FULL), PolyGlueResult.Success(1)))
        check(shelter.repeat(PolyGlueResult.Success(1L shl 40)) == List(2) { PolyGlueResult.Success(1L shl 40) } && shelter.repeat(PolyGlueResult.Failure(Refusal.FULL)).first() == PolyGlueResult.Failure(Refusal.FULL) && shelter.repeat(null).isEmpty())
        check(shelter.pick(PolyGlueResult.Success(3)) == PolyGlueResult.Success(6) && shelter.pick(PolyGlueResult.Failure(Refusal.CLOSED)) == PolyGlueResult.Failure(Refusal.CLOSED) && shelter.pick(null) == null)
        check(shelter.settle(PolyGlueResult.Success(Unit)) == "done" && shelter.settle(PolyGlueResult.Failure(Visit("lia", 1))) == "lia")
        val asked = shelter.ask(KotlinWalker(), verdict)
        check(asked.pending == PolyGlueResult.Failure(Visit("rain", 7)) && asked.points == PolyGlueResult.Success(4))
    }

    // Lists of interface references cross inside a record, an optional and a result, to C++ and back and from a Kotlin implementation.
    private fun verifyPacks(shelter: Shelter) {
        val dogs = listOf(KotlinDog("rex"), checkNotNull(Dog.cast(shelter.admit("ace", true))))
        val regrouped = shelter.regroup(Pack(dogs, null, PolyGlueResult.Failure(Refusal.CLOSED)))
        val picked = regrouped.picked as PolyGlueResult.Success
        check(regrouped.dogs.map { it.bark(1) + it.name() } == listOf("wooface", "arfrex") && regrouped.spare?.map { it.name() } == listOf("rex", "ace") && picked.value.single().name() == "rex")

        val empty = shelter.regroup(Pack(emptyList(), dogs, PolyGlueResult.Success(dogs)))
        check(empty.dogs.isEmpty() && empty.spare == null && empty.picked == PolyGlueResult.Failure(Refusal.FULL))

        val herded = shelter.herd(KotlinWalker(), Pack(dogs, null, PolyGlueResult.Failure(Refusal.CLOSED)))
        val gathered = herded.picked as PolyGlueResult.Success
        check(herded.dogs.map { it.name() } == listOf("pup", "rex", "ace") && herded.spare?.map { it.name() } == listOf("rex", "ace") && gathered.value.map { it.name() } == listOf("ace", "rex"))

        val collars = shelter.collars(listOf(Collar(dogs[0], "red"), Collar(dogs[1], "blue")))
        check(collars.map { it.dog.name() + ":" + it.tag } == listOf("ace:blue", "rex:red", "bo:green") && collars[2].dog.bark(1) == "woof")
        val leash = shelter.leash(Leash(collars, null))
        check(leash.collars.map { it.tag } == listOf("green", "red", "blue") && leash.spare?.map { it.dog.name() } == listOf("ace", "rex", "bo"))
        check(shelter.walkLeash(KotlinWalker()) == "pup:blue,rex:red|rex:red")

        val runs = shelter.runs(mapOf("west" to dogs[0], "north" to dogs[1]))
        check(runs.keys == setOf("east", "north", "west") && runs.getValue("west").name() == "rex" && runs.getValue("east").bark(1) == "woof")
        check(shelter.walkYard(KotlinWalker()) == "north:rex,south:pup")

        val tagged = shelter.swap(Spot.Held(dogs[0]))
        check(tagged is Spot.Tagged && tagged.value.dog.name() == "rex" && tagged.value.tag == "swapped")
        val held = shelter.swap(Spot.Tagged(Collar(dogs[1], "red")))
        check(held is Spot.Held && held.value.name() == "ace" && (shelter.swap(Spot.Empty) as? Spot.Held)?.value?.bark(1) == "woof")
        val stray = shelter.swap(Spot.Pack(listOf(dogs[0], dogs[1])))
        val pack = shelter.swap(stray)
        val alone = shelter.swap(Spot.Stray(null))
        check(stray is Spot.Stray && stray.value?.name() == "ace" && pack is Spot.Pack && pack.value.map { it.name() } == listOf("ace", "bo") && alone is Spot.Pack && alone.value.map { it.name() } == listOf("bo"))
        check(shelter.swap(Spot.Pack(emptyList())) == Spot.Stray(null))
        val tiers = shelter.swap(Spot.Board(mapOf("front" to dogs[0])))
        val board = shelter.swap(Spot.Tiers(listOf(listOf(dogs[0]), listOf(dogs[1]))))
        check(tiers is Spot.Tiers && tiers.value.single().single().name() == "rex" && board is Spot.Board && board.value.mapValues { it.value.name() } == mapOf("0" to "rex", "1" to "ace")) { "Variant cases with a map and nested lists of references cross both ways" }
        val pickedSpot = shelter.swap(Spot.Pick(PolyGlueResult.Success(dogs[0])))
        val refused = shelter.swap(Spot.Pick(PolyGlueResult.Failure("late")))
        check(pickedSpot is Spot.Pick && pickedSpot.value.let { it is PolyGlueResult.Success && it.value.name() == "rex" } && refused is Spot.Pick && refused.value.let { it is PolyGlueResult.Failure && it.error == "late in C++" }) { "Variant cases with a result cross both ways" }
        val blob = shelter.swap(Spot.Blob(PolyGlueData.copyOf(byteArrayOf(5, 6))))
        check(blob is Spot.Blob && blob.value.toByteArray().toList() == listOf<Byte>(5, 6)) { "Variant cases with a DataRef cross both ways" }
        check(shelter.walkSpot(KotlinWalker()) == "rex:kotlin|max")

        val retoucher = KotlinRetoucher()
        check(shelter.retouch(retoucher) == "6:111213:78") { "A Kotlin implementation reads and writes lent views and hands C++ a DataRef" }
        check(retoucher.pinned?.toByteArray()?.toList() == listOf<Byte>(11, 12, 13)) { "A Kotlin implementation keeps a DataRef after its call" }
        val ended = runCatching { retoucher.measured?.size }.exceptionOrNull()
        check(ended is PolyGlueRuntimeError && ended.status == PolyGlueStatus.StaleHandle) { "A view lent to a Kotlin implementation ends with its call" }

        var kept: PolyGlueData? = null
        val tinted = shelter.tint { photo, negative ->
            val shade = negative.toByteArray()[0]
            photo.write(photo.toByteArray().map { (it + shade).toByte() }.toByteArray())
            kept = negative
            PolyGlueData.copyOf(byteArrayOf(4, 2))
        }
        check(tinted == "101112:42") { "A Kotlin lambda writes a lent view and hands C++ a DataRef" }
        check(kept?.toByteArray()?.toList() == listOf<Byte>(9)) { "A Kotlin lambda keeps a DataRef after its call" }

        var mountedPhoto: PolyGlueData? = null
        val framed = shelter.frame(retoucher) { proof ->
            mountedPhoto = proof.photo
            Proof(PolyGlueData.copyOf(byteArrayOf(7)), "${proof.caption} mounted")
        }
        check(framed == "dawn framed:67|dusk mounted:7") { "A Kotlin implementation and lambda receive and return a DataRef inside a record" }
        check(retoucher.framed?.toByteArray()?.toList() == listOf<Byte>(5, 6) && mountedPhoto?.toByteArray()?.toList() == listOf<Byte>(5, 6)) { "A Kotlin implementation and lambda keep a DataRef from a record after the call" }
        check(shelter.collect(retoucher) == "321|6") { "A Kotlin implementation receives and returns a DataRef inside a list, an optional and a result" }
        check(retoucher.kept.map { it.toByteArray().toList() } == listOf(listOf<Byte>(1), listOf<Byte>(2), listOf<Byte>(3))) { "A Kotlin implementation keeps a DataRef from a list and a result after the call" }
        check(shelter.catalog(retoucher) == "dawn:5|noon:7" && retoucher.kept.last().toByteArray().toList() == listOf<Byte>(6)) { "A Kotlin implementation receives and returns a DataRef inside a map and keeps one after the call" }
        val album = shelter.albumOf(PolyGlueData.copyOf(byteArrayOf(3)))
        check(album.size == 1 && album["photo"]?.toByteArray()?.toList() == listOf<Byte>(3)) { "A Kotlin caller receives a DataRef inside a map" }
        val bundled = shelter.bundle(Proof(PolyGlueData.copyOf(byteArrayOf(8)), "dusk"), PolyGlueData.copyOf(byteArrayOf(9)))
        check(bundled.map { it.toByteArray().toList() } == listOf(listOf<Byte>(8), listOf<Byte>(9))) { "A Kotlin caller passes and receives a DataRef inside a record, an optional and a list" }
        val chosenPhoto = shelter.choosePhoto(PolyGlueData.copyOf(byteArrayOf(4)))
        check(chosenPhoto is PolyGlueResult.Success && chosenPhoto.value.toByteArray().toList() == listOf<Byte>(4) && shelter.choosePhoto(null) == PolyGlueResult.Failure("missing")) { "A Kotlin caller receives a DataRef inside a result" }

        val rounds = shelter.rounds(listOf(listOf(Visit("ana", 3), Visit("bo", 5)), listOf(Visit("cy", 1))))
        check(rounds == listOf(listOf(Visit("cy", 1)), listOf(Visit("ana", 3), Visit("bo", 5)), emptyList()))
        val teams = shelter.teams(listOf(dogs, listOf(dogs[1])))
        check(teams.map { team -> team.map { it.name() } } == listOf(listOf("ace", "rex"), listOf("ace"), listOf("bo")) && teams[2][0].bark(1) == "woof")
    }

    // Lists of dates, instants, durations, uuid values, sets and maps keep every element in order, and a list keeps duplicate ids.
    private fun verifyAgenda(shelter: Shelter) {
        val low = UUID.fromString("00000000-0000-4000-8000-0000000000ff")
        val high = UUID.fromString("ff000000-0000-4000-8000-000000000001")
        val agenda = Agenda(listOf(LocalDate.of(1, 1, 1), LocalDate.of(9999, 12, 31)), listOf(Instant.ofEpochSecond(0, 1000), Instant.ofEpochSecond(-1)), listOf(Duration.ofNanos(-7)), listOf(low, high, low), listOf(setOf("oak"), emptySet()), listOf(mapOf("oak" to 2), emptyMap()))
        val reversed = shelter.reverse(agenda)
        check(reversed.days == agenda.days.reversed() && reversed.starts == agenda.starts.reversed() && reversed.lengths == agenda.lengths)
        check(reversed.ids == listOf(low, high, low) && reversed.groups == listOf(emptySet(), setOf("oak")) && reversed.tables == listOf(emptyMap(), mapOf("oak" to 2)))
        check(error { shelter.reverse(Agenda(emptyList(), listOf(Instant.ofEpochSecond(0, 1)), emptyList(), emptyList(), emptyList(), emptyList())) }.status == PolyGlueStatus.PrecisionLoss)
    }

    // A C++ stream reaches Kotlin as a Flow in order, one requested item at a time. A collector that stops early cancels the producer, and a failed end throws its status.
    private fun verifyStreams(shelter: Shelter) = runBlocking {
        withTimeout(15_000) {
            val walks = shelter.walks(5).toList()
            check(walks.map { it.name } == List(5) { "walk $it" } && walks.map { it.minutes } == List(5) { it })

            val first = shelter.walks(1_000).take(2).toList()
            check(first.map { it.name } == listOf("walk 0", "walk 1"))

            val once = shelter.walks(2)
            check(once.toList().size == 2)
            check((runCatching { once.toList() }.exceptionOrNull() as? PolyGlueRuntimeError)?.status == PolyGlueStatus.StaleHandle) { "A flow is collected once" }

            val failure = runCatching { shelter.refusals().toList() }.exceptionOrNull() as? PolyGlueRuntimeError
            check(failure?.status == PolyGlueStatus.ProviderFailed && failure.message == "The shelter refuses new walks" && failure.details?.phase == "provider")
        }

        verifyDroppedStream(shelter)
        verifyProducedStreams(shelter)
    }

    // C++ reads the flows a Kotlin implementation returns: items arrive in order, a thrown status ends the stream, cancelling an endless stream stops its flow, and references and shared buffers cross in both directions.
    private fun verifyProducedStreams(shelter: Shelter) = runBlocking {
        withTimeout(15_000) {
            val walker = KotlinWalker()
            check(shelter.follow(walker) == 1234)
            check(shelter.roll(walker) == "[rex][][ä]")
            check(shelter.trip(walker) == PolyGlueStatus.InvalidState.code)
            check(shelter.stopEarly(walker) == 3L)
            walker.stopped.await()
            check(shelter.names(walker) == "kotlin rex,cpp tag")
            check(shelter.sizes(walker) == 5L)
            check(shelter.tags(2).toList().map { it.name() } == listOf("tag 0", "tag 1"))
            check(shelter.photos(3).toList().map { it.toByteArray().toList() } == listOf(listOf<Byte>(0), listOf<Byte>(1, 1), listOf<Byte>(2, 2, 2)))
        }
    }

    // A flow dropped without a collector still owns its source, so the collector releases it and the C++ producer that waits for demand stops.
    private fun verifyDroppedStream(shelter: Shelter) {
        awaitCollected("Earlier walks end before the dropped flow is counted") { Shelter.walking() == 0 }

        dropWalks(shelter)
        check(Shelter.walking() == 1)
        awaitCollected("Collecting a dropped flow releases its C++ stream source") { Shelter.walking() == 0 }
    }

    // The flow lives only in this function, so nothing refers to it once the function returns.
    private fun dropWalks(shelter: Shelter) {
        shelter.walks(1_000)
    }

    // An async operation that returns a stream is a suspend function that returns a Flow, collected like any other.
    // An async operation takes a record and a list holding results and completes with a list of results.
    private fun verifyAsyncResults(clinic: Clinic) = runBlocking {
        val verdict = Verdict(PolyGlueResult.Failure(Refusal.CLOSED), PolyGlueResult.Success("ok"), emptyList(), PolyGlueResult.Success(Unit))
        val ranked = clinic.rank(verdict, listOf(PolyGlueResult.Success(1), PolyGlueResult.Failure(Refusal.FULL)))
        check(ranked == listOf(PolyGlueResult.Failure(Refusal.CLOSED), PolyGlueResult.Failure(Refusal.FULL), PolyGlueResult.Success(1)))
        val last = clinic.leash(listOf(Collar(KotlinPup(), "red"), Collar(KotlinPup(), "blue")))
        check(last?.tag == "blue" && last.dog.name() == "pup") { "Dogs cross inside the list and optional of an async operation" }
        check(clinic.leash(emptyList()) == null)
        val onceLaps = mutableListOf<Int>()
        check(clinic.lapOnce { lap -> onceLaps.add(lap) } && onceLaps == listOf(1)) { "A one-shot Kotlin callback runs once" }
        check(clinic.walk(Walk("walk", { lap -> lap < 3 }, null)) == 1 && clinic.rewalk(2) && !clinic.rewalk(3)) { "C++ keeps a Kotlin lap function inside a record after the call" }
        val route = clinic.route(2)
        check(route.lap(1) && !route.lap(2) && route.spare?.invoke(1) == true) { "Kotlin calls the C++ lap callbacks inside a returned record" }
        check(clinic.tally(listOf({ _ -> true }, { _ -> false }, { _ -> true })) == 2) { "C++ calls a list of Kotlin lap functions" }
        val limits = clinic.limits(2)
        check(limits.size == 2 && !limits[0](1) && limits[1](1)) { "Kotlin calls a returned list of C++ lap callbacks" }
        check(clinic.spare(2)?.invoke(1) == true && clinic.spare(0) == null) { "Kotlin calls an optional C++ lap callback" }
        check(clinic.stride(Stride.Steady(4)) == 4 && clinic.stride(Stride.Spare(null)) == 0 && clinic.stride(Stride.Many(listOf({ _ -> true }, { _ -> false }))) == 1) { "C++ reads Kotlin lap functions in variant cases" }
        check(clinic.stride(Stride.Paced { lap -> lap < 3 }) == 1 && clinic.restride(2) && !clinic.restride(3)) { "C++ keeps a Kotlin lap function inside a variant after the call" }
        val strideOf = clinic.strideOf(2)
        check(strideOf is Stride.Paced && strideOf.value(1) && !strideOf.value(2)) { "Kotlin calls the C++ lap callback inside a returned variant" }
        check(clinic.board(mapOf("odd" to { lap -> lap % 2 == 1 }, "even" to { lap -> lap % 2 == 0 })) == 1) { "C++ calls a map of Kotlin lap functions" }
        val boards = clinic.boards(2)
        check(boards.size == 2 && boards[1]?.invoke(1) == false && boards[2]?.invoke(1) == true) { "Kotlin calls a returned map of C++ lap callbacks" }
        val attempted = clinic.attempt(2)
        check(attempted is PolyGlueResult.Success && attempted.value(1) && clinic.attempt(0) is PolyGlueResult.Failure) { "Kotlin calls a C++ lap callback inside a result" }
        check(clinic.course(3) { laps, lap -> (1..laps).count { lap(it) } } == 2) { "A Kotlin function receives a C++ lap callback and calls it" }
        check(clinic.coach { limit -> { lap -> lap < limit } } == "go,stop") { "C++ calls the lap function a Kotlin function returns" }
        check(clinic.maybe(3, null) == -1 && clinic.maybe(3) { lap -> lap != 2 } == 2) { "Kotlin passes an absent and a present optional callback" }
        val pace = clinic.pacer(2)
        check(pace(1) && !pace(2)) { "Kotlin calls the lap callback C++ returns after the call" }
        var examined: Dog? = null
        check(clinic.examine("rex") { dog -> examined = dog; dog.bark(1) == "woof" }) { "A Kotlin callback receives a C++ dog" }
        check(examined?.name(true) == "Sir rex") { "A Kotlin callback keeps the C++ dog it received after the call" }
        check(clinic.fetchWith { name -> KotlinDog(name) } == "Sir rex") { "C++ names the Kotlin dog a Kotlin callback returns" }
        val laps = mutableListOf<Int>()
        check(clinic.walk(4) { lap -> laps.add(lap) && lap < 3 } == 2 && laps == listOf(1, 2, 3)) { "C++ calls a Kotlin callback from a worker thread until an async walk completes" }
        val pacing = clinic.pacing(2)
        check(pacing(1) && !pacing(2)) { "Kotlin owns the lap callback an async C++ operation completes with" }
        val laterLaps = mutableListOf<Int>()
        check(clinic.lapLater { lap -> laterLaps.add(lap) } && laterLaps == listOf(1)) { "C++ calls a one-shot Kotlin callback once from a worker thread" }
        check(clinic.listen(3, null) == -1 && clinic.listen(3) { lap -> lap != 2 } == 2) { "An async C++ operation calls an optional Kotlin callback from a worker thread" }
        check(clinic.queue(Walk("queued", { lap -> lap < 3 }, null)) && clinic.rewalk(2) && !clinic.rewalk(3)) { "C++ keeps a Kotlin lap function inside a record an async operation passed" }
        val prints = clinic.prints(2).toList()
        check(prints.map { it.caption } == listOf("print 0", "print 1") && prints.map { it.photo.toByteArray().toList() } == listOf(listOf<Byte>(0, 9), listOf<Byte>(1, 9))) { "Kotlin reads DataRef values inside the stream items of a C++ stream" }
        val album = clinic.album(Proof(PolyGlueData.copyOf(byteArrayOf(4, 5, 6)), "noon"))
        check(album.size == 2 && album[1].caption == "noon copy" && album.map { it.photo.toByteArray().toList() } == listOf(listOf<Byte>(4, 5, 6), listOf<Byte>(5, 6))) { "An async C++ operation takes and returns DataRef values inside records and lists" }
    }

    private fun verifyAsyncStream(clinic: Clinic) = runBlocking {
        withTimeout(15_000) {
            check(clinic.rounds(3).toList() == listOf("round 0", "round 1", "round 2"))
            check(clinic.rounds(1_000).take(2).toList() == listOf("round 0", "round 1"))
        }
    }

    // A declared token reaches C++ without cancel authority, a later cancellation ends the pending start, and a cancelled token never enters the provider.
    private fun verifyCancellation(clinic: Clinic) = runBlocking {
        withTimeout(15_000) {
            val source = CancellationSource()
            val token = source.token()
            check(clinic.checkup("rex", token) == "checked rex")
            check(clinic.treat("rex", token) == "treated rex")
            val developed = clinic.develop(PolyGlueData.copyOf(byteArrayOf(1, 2, 3)))
            check(developed.toByteArray().toList() == listOf<Byte>(2, 3)) { "An async C++ operation takes and returns a DataRef" }

            val watch = KotlinWatch()
            check(!clinic.ask(watch, token))

            val pending = async { runCatching { clinic.treat("slow", token) } }

            while (!clinic.waiting()) {
                delay(1)
            }

            source.cancel()
            val failure = pending.await().exceptionOrNull() as? PolyGlueRuntimeError
            check(failure?.status == PolyGlueStatus.Cancelled && token.isCancelled)
            clinic.drop()

            val kept = checkNotNull(watch.kept)
            check(kept.isCancelled)
            kept.release()

            check(status { clinic.checkup("rex", token) } == PolyGlueStatus.Cancelled)
            check(runCatching { clinic.treat("rex", token) }.exceptionOrNull().let { it is PolyGlueRuntimeError && it.status == PolyGlueStatus.Cancelled })
        }

        verifyEndedThread(clinic)
        verifyTokenRelease(clinic)
    }

    // The thread that started an async call ends before the call does, so its JNI environment is gone when the call completes.
    private fun verifyEndedThread(clinic: Clinic) = runBlocking {
        withTimeout(15_000) {
            val source = CancellationSource()
            val token = source.token()
            val started = CompletableDeferred<Deferred<Result<String>>>()
            val scope = CoroutineScope(Dispatchers.Default)
            thread { started.complete(scope.async(start = CoroutineStart.UNDISPATCHED) { runCatching { clinic.treat("slow", token) } }) }.join()

            val pending = started.await()
            check(clinic.waiting() && !pending.isCompleted) { "A treatment outlives the thread that started it" }

            source.cancel()
            check((pending.await().exceptionOrNull() as? PolyGlueRuntimeError)?.status == PolyGlueStatus.Cancelled) { "A treatment ends after the thread that started it ended" }
            clinic.drop()
        }
    }

    // Releasing a source never cancels its tokens, a released token is stale, and the collector can free a dropped source and token.
    private fun verifyTokenRelease(clinic: Clinic) {
        val source = CancellationSource()
        val token = source.token()
        source.release()
        source.release()
        check(!token.isCancelled && clinic.checkup("rex", token) == "checked rex") { "releasing a source never cancels" }
        check(status { source.cancel() } == PolyGlueStatus.StaleHandle) { "a released source is stale" }
        token.release()
        check(status { clinic.checkup("rex", token) } == PolyGlueStatus.StaleHandle) { "a released token is stale" }

        val dropped = droppedTokens()
        awaitCollected("Collecting a dropped source and token frees them") { dropped.all { reference -> reference.get() == null } }
    }

    // The source and token are made in their own frame, so nothing on the caller's stack keeps them reachable.
    private fun droppedTokens(): List<WeakReference<Any>> {
        val source = CancellationSource()
        val token = source.token()
        check(!token.isCancelled)
        return listOf(WeakReference(source), WeakReference(token))
    }

    private fun status(action: () -> Unit): PolyGlueStatus? = try {
        action()
        null
    } catch (error: PolyGlueRuntimeError) {
        error.status
    }
}
