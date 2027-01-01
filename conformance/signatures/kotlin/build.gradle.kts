plugins {
    kotlin("jvm") version "2.4.21"
    application
}

val generated = "../generated"
val support = "$generated/support"

dependencies {
    implementation("org.jetbrains.kotlinx:kotlinx-coroutines-core:1.11.0")
    // The official reader of the metadata the Kotlin compiler writes into every class, released with the compiler. Java class files alone lose parameter names, nullability, suspend and type aliases.
    implementation(kotlin("metadata-jvm"))
}

dependencyLocking {
    lockAllConfigurations()
}

kotlin {
    jvmToolchain(17)
    sourceSets.named("main") {
        kotlin.srcDirs("$generated/kotlin", "$support/kotlin", "reader")
    }
}

// The Kotlin bindings need the PolyGlue runtime for the JVM, which is Java.
sourceSets.named("main") {
    java.srcDirs("$support/jvm")
}

application {
    mainClass = "polyglue.example.SignatureReader"
}
