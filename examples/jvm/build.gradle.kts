plugins {
    kotlin("jvm") version "2.4.21"
    application
}

val shelterKotlinBundle = file(providers.gradleProperty("polyglueShelterKotlinBundle").get())
val greetingsKotlinBundle = file(providers.gradleProperty("polyglueGreetingsKotlinBundle").get())
val cameraKotlinBundle = file(providers.gradleProperty("polyglueCameraKotlinBundle").get())
val transportKotlinBundle = file(providers.gradleProperty("polyglueTransportKotlinBundle").get())
val blockingKotlinBundle = file(providers.gradleProperty("polyglueBlockingKotlinBundle").get())
val shopKotlinBundle = file(providers.gradleProperty("polyglueShopKotlinBundle").get())
val shopJavaBundle = file(providers.gradleProperty("polyglueShopJavaBundle").get())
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
        kotlin.srcDirs("../shelter/app", "../shelter/android", "../greetings/android", "../camera/kotlin", "../http/transport/kotlin", "../http/blocking/kotlin", "../paired/kotlin")
    }
}

// The shop module declares Java and Kotlin, so its Java bundle adds the models both use, the Java bindings and the Java adapters of the runtime.
sourceSets.named("main") {
    java.srcDirs(shopJavaBundle.resolve("java"), shopJavaBundle.resolve("support/java"), "../paired/java")
}

// Each generated Kotlin bundle adds its sources, and the first one adds the PolyGlue Kotlin support, through its generated Gradle snippet.
listOf(shelterKotlinBundle, greetingsKotlinBundle, cameraKotlinBundle, transportKotlinBundle, blockingKotlinBundle, shopKotlinBundle).forEach { bundle -> apply(from = bundle.resolve("polyglue-integration.gradle")) }

application {
    mainClass = "polyglue.example.JvmChecksKt"
    applicationDefaultJvmArgs = listOf("-Xcheck:jni", "-Djava.library.path=${libraryPath.absolutePath}")
}

// Runs a check with an empty library path, so the first call meets a missing app binary.
val emptyLibraryPath = layout.buildDirectory.dir("missing-binary")

tasks.register<JavaExec>("checkMissingBinary") {
    classpath = sourceSets.main.get().runtimeClasspath
    mainClass = "polyglue.example.MissingBinaryCheckKt"
    jvmArgs("-Djava.library.path=${emptyLibraryPath.get().asFile.absolutePath}")
    doFirst { emptyLibraryPath.get().asFile.mkdirs() }
}
