plugins {
    kotlin("jvm") version "2.4.21"
    application
}

val generated = "../generated"
val support = "$generated/support"
val libraryPath = file(providers.gradleProperty("polyglueLibraryPath").get())

dependencies {
    implementation("org.jetbrains.kotlinx:kotlinx-coroutines-core:1.11.0")
}

dependencyLocking {
    lockAllConfigurations()
}

// The app's own GeoPoint class and its adapter sit beside the checks.
kotlin {
    jvmToolchain(17)
    sourceSets.named("main") {
        kotlin.srcDirs("$generated/kotlin", "$support/kotlin", "app", "kotlin")
    }
}

// The module declares Java and Kotlin, so its Java code holds the models both use, and the java folder of the support holds what the Java bindings need.
sourceSets.named("main") {
    java.srcDirs("$generated/java", "$support/jvm", "$support/java", "java")
}

application {
    mainClass = "geo.sample.GeoCheckKt"
    applicationDefaultJvmArgs = listOf("-Xcheck:jni", "-Djava.library.path=${libraryPath.absolutePath}")
}
