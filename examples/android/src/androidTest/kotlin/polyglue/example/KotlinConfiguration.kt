package polyglue.example

import polyglue.example.modes_bindings.Access
import polyglue.example.modes_bindings.Configuration
import polyglue.example.modes_bindings.Envelope
import polyglue.example.modes_bindings.Mode

internal class KotlinConfiguration : Configuration {
    override fun configure(input: Envelope): Envelope = input

    override fun invalidResult(): Mode = Mode.Current

    override fun invalidFlags(): Access = Access.Read

    override fun select(mode: Mode, access: Access): Mode = if (access == Access.None) Mode.Current else mode
}
