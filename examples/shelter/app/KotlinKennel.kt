package polyglue.example

import polyglue.example.shelter.Kennel

// The IDL names this kennel with @kotlin.implementation, and its constructor fails, so the first call through the empty Kennel slot reports this message.
internal class KotlinKennel : Kennel {
    init {
        throw IllegalStateException("The kennel has no door 🐕")
    }

    override fun open(): String = "open"
}
