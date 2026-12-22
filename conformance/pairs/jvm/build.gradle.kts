plugins {
    kotlin("jvm") version "2.4.21"
    application
}

val javaBundle = file(providers.gradleProperty("polyglueJavaBundle").get())
val kotlinBundle = file(providers.gradleProperty("polyglueKotlinBundle").get())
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
    java.srcDirs(javaBundle.resolve("java"), javaBundle.resolve("support/java"), "../java")
}

apply(from = kotlinBundle.resolve("polyglue-integration.gradle"))

application {
    mainClass = "conformance.pairs.kotlin.PairsCheckKt"
    // The time zone is fourteen hours ahead of UTC, so a date that passes through a local time would change.
    applicationDefaultJvmArgs = listOf("-Xcheck:jni", "-Duser.timezone=Pacific/Kiritimati", "-Djava.library.path=${libraryPath.absolutePath}")
}
