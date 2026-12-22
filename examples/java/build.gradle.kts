plugins {
    java
    application
}

val ledgerJavaBundle = file(providers.gradleProperty("polyglueLedgerJavaBundle").get())
val pantryJavaBundle = file(providers.gradleProperty("polygluePantryJavaBundle").get())
val cameraJavaBundle = file(providers.gradleProperty("polyglueCameraJavaBundle").get())
val subscriptionsJavaBundle = file(providers.gradleProperty("polyglueSubscriptionsJavaBundle").get())
val libraryPath = file(providers.gradleProperty("polyglueLibraryPath").get())

java {
    toolchain {
        languageVersion = JavaLanguageVersion.of(17)
    }
}

sourceSets {
    main {
        java.srcDirs(ledgerJavaBundle.resolve("java"), pantryJavaBundle.resolve("java"), cameraJavaBundle.resolve("java"), subscriptionsJavaBundle.resolve("java"), ledgerJavaBundle.resolve("support/jvm"), ledgerJavaBundle.resolve("support/java"), "../camera/java", "../subscriptions/java")
    }
}

tasks.withType<JavaCompile>().configureEach {
    options.compilerArgs.addAll(listOf("-Xlint:all", "-Werror"))
}

application {
    mainClass = "polyglue.example.LedgerChecks"
    applicationDefaultJvmArgs = listOf("-Xcheck:jni", "-Djava.library.path=${libraryPath.absolutePath}")
}

// Runs a check with an empty library path, so the first call meets a missing app binary.
val emptyLibraryPath = layout.buildDirectory.dir("missing-binary")

tasks.register<JavaExec>("checkMissingBinary") {
    classpath = sourceSets.main.get().runtimeClasspath
    mainClass = "polyglue.example.MissingBinaryCheck"
    jvmArgs("-Djava.library.path=${emptyLibraryPath.get().asFile.absolutePath}")
    doFirst { emptyLibraryPath.get().asFile.mkdirs() }
}

// Loads and unloads the app in a class loader of its own.
tasks.register<JavaExec>("checkUnload") {
    classpath = sourceSets.main.get().runtimeClasspath
    mainClass = "polyglue.example.UnloadCheck"
    jvmArgs("-Xcheck:jni", "-Djava.library.path=${libraryPath.absolutePath}")
}
