plugins {
    kotlin("jvm") version "2.4.21"
    application
}

val shelterKotlinBundle = file(providers.gradleProperty("polyglueShelterKotlinBundle").get())
val greetingsKotlinBundle = file(providers.gradleProperty("polyglueGreetingsKotlinBundle").get())
val cameraKotlinBundle = file(providers.gradleProperty("polyglueCameraKotlinBundle").get())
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
        kotlin.srcDirs("../shelter/android", "../greetings/android", "../camera/kotlin")
    }
}

// Each generated Kotlin bundle adds its sources, and the first one adds the PolyGlue Kotlin support, through its generated Gradle snippet.
listOf(shelterKotlinBundle, greetingsKotlinBundle, cameraKotlinBundle).forEach { bundle -> apply(from = bundle.resolve("polyglue-integration.gradle")) }

application {
    mainClass = "polyglue.example.JvmChecksKt"
    applicationDefaultJvmArgs = listOf("-Xcheck:jni", "-Dpolyglue.fixture=${fixtureLibrary.absolutePath}")
}
