package polyglue.example

import polyglue.generated.modes.Access
import polyglue.generated.modes.Configuration
import polyglue.generated.modes.Envelope
import polyglue.generated.modes.Mode

internal class KotlinConfiguration : Configuration {
    override fun configure(input: Envelope): Envelope = input

    override fun invalidResult(): Mode = Mode.Current

    override fun invalidFlags(): Access = Access.Read
}
