plugins {
    kotlin("jvm") version "2.4.21"
    application
}

// Each module keeps its generated code beside its YAML, and the app has one support folder.
val modules = listOf("camera", "greetings", "http/blocking", "http/transport", "paired", "shelter")
val support = "generated/support"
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
        kotlin.srcDirs(modules.map { "../$it/generated/kotlin" })
        kotlin.srcDirs("$support/kotlin")
        kotlin.srcDirs("../shelter/app", "../shelter/android", "../greetings/android", "../camera/kotlin", "../http/transport/kotlin", "../http/blocking/kotlin", "../paired/kotlin")
    }
}

// Kotlin needs the runtime in the jvm folder, which is Java. The shop module declares Java and Kotlin, so its Java code holds the models both use, and the java folder of the support holds what the Java bindings need.
sourceSets.named("main") {
    java.srcDirs("../paired/generated/java")
    java.srcDirs("$support/jvm", "$support/java")
    java.srcDirs("../paired/java")
}

application {
    mainClass = "polyglue.example.JvmChecksKt"
    applicationDefaultJvmArgs = listOf("-Xcheck:jni", "-Djava.library.path=${libraryPath.absolutePath}")
}
