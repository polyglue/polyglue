plugins {
    kotlin("jvm") version "2.4.21"
}

// The directory of the generated bundles, one per target and module, such as java-pairs.
val bundles = file(providers.gradleProperty("polyglueBundles").get())
val modules = listOf("units", "roads", "rails", "pairs")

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

// The process of the pairs starts the JVM with every jar of one folder.
tasks.register<Sync>("installJars") {
    from(tasks.jar, configurations.runtimeClasspath)
    into(providers.gradleProperty("polyglueJars").get())
}
