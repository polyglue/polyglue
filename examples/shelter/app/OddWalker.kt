package polyglue.example

import kotlinx.coroutines.flow.Flow
import kotlinx.coroutines.flow.emptyFlow
import polyglue.example.shelter.Leash
import polyglue.example.shelter.Walker

// A walker whose names and leash a check decides, so the check can make them wait, fail or refuse to cross.
internal class OddWalker(private val names: Flow<String> = emptyFlow(), private val leash: Leash = Leash(emptyList())) : Walker by KotlinWalker() {
    override fun names(): Flow<String> = names

    override fun tie(leash: Leash): Leash = this.leash
}
