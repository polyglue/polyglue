package polyglue.example

import kotlinx.coroutines.CoroutineScope
import polyglue.example.shelter.Groomer
import polyglue.example.shelter.Proof

// A groomer whose answers a check decides, so the check can make them wait, fail or refuse to cross.
internal class OddGroomer(private val base: KotlinGroomer = KotlinGroomer(), private val proof: Proof? = null, private val answer: suspend () -> String = { "" }) : Groomer by base, CoroutineScope by base {
    override suspend fun groom(name: String): String = answer()

    override suspend fun mount(proofs: List<Proof>): Proof? = proof
}
