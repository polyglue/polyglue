package polyglue.example

import polyglue.example.schedule.Slot
import polyglue.example.schedule.SlotSource

// The source answers C++ with the slot it was built with, so C++ decodes a variant a Kotlin implementation returns.
internal class KotlinSlotSource(private val answer: Slot) : SlotSource {
    override fun slot(): Slot = answer
}
