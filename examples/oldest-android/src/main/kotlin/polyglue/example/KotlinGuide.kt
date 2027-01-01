package polyglue.example

import polyglue.example.trips.Guide

// The IDL names this class, so only native code asks for it.
class KotlinGuide : Guide {
    override fun welcome(): String = "Welcome aboard"
}
