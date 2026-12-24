plugins {
    kotlin("jvm") version "2.4.21"
    application
}

val kotlinBundle = file(providers.gradleProperty("polyglueKotlinBundle").get())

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
        kotlin.srcDirs("reader")
    }
}

// The generated bundle adds its sources and the PolyGlue Kotlin support through its generated Gradle snippet.
apply(from = kotlinBundle.resolve("polyglue-integration.gradle"))

application {
    mainClass = "polyglue.example.SignatureReader"
}
