plugins {
    kotlin("jvm") version "2.4.21"
    application
}

val geoKotlinBundle = file(providers.gradleProperty("polyglueGeoKotlinBundle").get())
val geoJavaBundle = file(providers.gradleProperty("polyglueGeoJavaBundle").get())
val libraryPath = file(providers.gradleProperty("polyglueLibraryPath").get())

dependencies {
    implementation("org.jetbrains.kotlinx:kotlinx-coroutines-core:1.11.0")
}

dependencyLocking {
    lockAllConfigurations()
}

// The app's own GeoPoint class and its adapter sit beside the checks, and the generated Kotlin bundle adds its bindings and the PolyGlue Kotlin support.
kotlin {
    jvmToolchain(17)
    sourceSets.named("main") {
        kotlin.srcDirs("app", "kotlin")
    }
}

// The module declares Java and Kotlin, so its Java bundle adds the models both use, the Java bindings and the Java adapters of the runtime.
sourceSets.named("main") {
    java.srcDirs(geoJavaBundle.resolve("java"), geoJavaBundle.resolve("support/java"), "java")
}

apply(from = geoKotlinBundle.resolve("polyglue-integration.gradle"))

application {
    mainClass = "geo.sample.GeoCheckKt"
    applicationDefaultJvmArgs = listOf("-Xcheck:jni", "-Djava.library.path=${libraryPath.absolutePath}")
}
