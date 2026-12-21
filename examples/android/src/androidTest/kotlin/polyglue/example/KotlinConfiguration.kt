package polyglue.example

import polyglue.example.household.Availability
import polyglue.example.household.Configuration
import polyglue.example.household.Envelope
import polyglue.example.household.Sharing

internal class KotlinConfiguration : Configuration {
    override fun configure(input: Envelope): Envelope = input

    override fun invalidResult(): Availability = Availability.CURRENT

    override fun invalidFlags(): Sharing = Sharing.READ

    override fun select(availability: Availability, sharing: Sharing): Availability = if (sharing == Sharing.NONE) Availability.CURRENT else availability
}
