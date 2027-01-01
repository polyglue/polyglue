plugins {
    kotlin("jvm") version "2.4.21"
}

// Each module keeps its generated code beside its YAML, and the project has one support folder.
val generated = listOf("../modules/units/generated", "../modules/roads/generated", "../modules/rails/generated", "../generated")
val support = "../generated/support"

dependencies {
    implementation("org.jetbrains.kotlinx:kotlinx-coroutines-core:1.11.0")
}

dependencyLocking {
    lockAllConfigurations()
}

kotlin {
    jvmToolchain(17)
    sourceSets.named("main") {
        kotlin.srcDirs(generated.map { "$it/kotlin" }, "$support/kotlin", "../kotlin")
    }
}

// Kotlin needs the runtime in the jvm folder, which is Java. The Java code of each module holds the models both languages use, and the java folder of the support holds what the Java bindings need.
sourceSets.named("main") {
    java.srcDirs(generated.map { "$it/java" }, "$support/jvm", "$support/java", "../java")
}

// The process of the pairs starts the JVM with every jar of one folder.
tasks.register<Sync>("installJars") {
    from(tasks.jar, configurations.runtimeClasspath)
    into(providers.gradleProperty("polyglueJars").get())
}
