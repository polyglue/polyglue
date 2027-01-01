plugins {
    kotlin("jvm") version "2.4.21"
    application
}

// Each module keeps its generated code beside its YAML, and the app has one support folder.
val modules = listOf("../domain/generated", "../repository/generated")
val support = "../../generated/support"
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
        kotlin.srcDirs(modules.map { "$it/kotlin" })
        kotlin.srcDirs("$support/kotlin", "accounts")
    }
}

// Both modules declare Java and Kotlin, so their Java code holds the models both use, and the java folder of the support holds what the Java bindings need.
sourceSets.named("main") {
    java.srcDirs(modules.map { "$it/java" })
    java.srcDirs("$support/jvm", "$support/java")
}

application {
    mainClass = "accounts.sample.AccountsCheckKt"
    applicationDefaultJvmArgs = listOf("-Xcheck:jni", "-Djava.library.path=${libraryPath.absolutePath}")
}
