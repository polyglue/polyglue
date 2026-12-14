package polyglue.example

import polyglue.example.shelter.Resident

// A Kotlin resident that a Kotlin flow streams to C++ next to residents C++ admits.
internal class KotlinResident(private val label: String) : Resident {
    override fun name(): String = label
}
