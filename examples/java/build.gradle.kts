plugins {
    java
    application
}

// Each module keeps its generated code beside its YAML, and the app has one support folder.
val modules = listOf(".", "pantry", "../camera", "../subscriptions")
val support = "generated/support"
val libraryPath = file(providers.gradleProperty("polyglueLibraryPath").get())

java {
    toolchain {
        languageVersion = JavaLanguageVersion.of(17)
    }
}

sourceSets.named("main") {
    java.srcDirs(modules.map { "$it/generated/java" })
    java.srcDirs("$support/jvm", "$support/java")
    java.srcDirs("../camera/java", "../subscriptions/java")
}

tasks.withType<JavaCompile>().configureEach {
    options.compilerArgs.addAll(listOf("-Xlint:all", "-Werror"))
}

application {
    mainClass = "polyglue.example.LedgerChecks"
    applicationDefaultJvmArgs = listOf("-Xcheck:jni", "-Djava.library.path=${libraryPath.absolutePath}")
}

// Loads and unloads the app in a class loader of its own.
tasks.register<JavaExec>("checkUnload") {
    classpath = sourceSets.main.get().runtimeClasspath
    mainClass = "polyglue.example.UnloadCheck"
    jvmArgs("-Xcheck:jni", "-Djava.library.path=${libraryPath.absolutePath}")
}
