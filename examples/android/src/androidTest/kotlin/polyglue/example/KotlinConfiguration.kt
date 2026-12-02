package polyglue.example

import polyglue.example.household.Availability
import polyglue.example.household.Configuration
import polyglue.example.household.Envelope
import polyglue.example.household.Sharing

internal class KotlinConfiguration : Configuration {
    override fun configure(input: Envelope): Envelope = input

    override fun invalidResult(): Availability = Availability.Current

    override fun invalidFlags(): Sharing = Sharing.Read

    override fun select(availability: Availability, sharing: Sharing): Availability = if (sharing == Sharing.None) Availability.Current else availability
}
