plugins {
    kotlin("jvm") version "2.4.21"
    application
}

// The directory of the generated bundles, one per target and module, such as java-pairs.
val bundles = file(providers.gradleProperty("polyglueBundles").get())
val modules = listOf("units", "roads", "rails", "pairs")
val libraryPath = file(providers.gradleProperty("polyglueLibraryPath").get())

dependencies {
    implementation("org.jetbrains.kotlinx:kotlinx-coroutines-core:1.11.0")
}

dependencyLocking {
    lockAllConfigurations()
}

kotlin {
    jvmToolchain(17)
    sourceSets.named("main") {
        kotlin.srcDirs("../kotlin")
    }
}

sourceSets.named("main") {
    java.srcDirs(modules.map { bundles.resolve("java-$it/java") }, bundles.resolve("java-pairs/support/java"), "../java")
}

apply(from = bundles.resolve("kotlin-pairs/polyglue-integration.gradle"))

application {
    mainClass = "conformance.pairs.kotlin.PairsCheckKt"
    // The time zone is fourteen hours ahead of UTC, so a date that passes through a local time would change.
    applicationDefaultJvmArgs = listOf("-Xcheck:jni", "-Duser.timezone=Pacific/Kiritimati", "-Djava.library.path=${libraryPath.absolutePath}")
}
