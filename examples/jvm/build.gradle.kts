plugins {
    kotlin("jvm") version "2.4.21"
    application
}

val shelterKotlinBundle = file(providers.gradleProperty("polyglueShelterKotlinBundle").get())
val greetingsKotlinBundle = file(providers.gradleProperty("polyglueGreetingsKotlinBundle").get())
val fixtureLibrary = file(providers.gradleProperty("polyglueFixtureLibrary").get())

dependencies {
    implementation("org.jetbrains.kotlinx:kotlinx-coroutines-core:1.11.0")
}

dependencyLocking {
    lockAllConfigurations()
}

kotlin {
    jvmToolchain(17)
    sourceSets.named("main") {
        kotlin.srcDirs(shelterKotlinBundle.resolve("kotlin"), shelterKotlinBundle.resolve("support/kotlin"), shelterKotlinBundle.resolve("support/kotlin-async"), greetingsKotlinBundle.resolve("kotlin"), "../shelter/android", "../greetings/android")
    }
}

application {
    mainClass = "polyglue.example.JvmChecksKt"
    applicationDefaultJvmArgs = listOf("-Xcheck:jni", "-Dpolyglue.fixture=${fixtureLibrary.absolutePath}")
}
