plugins {
    java
    application
}

val ledgerJavaBundle = file(providers.gradleProperty("polyglueLedgerJavaBundle").get())
val fixtureLibrary = file(providers.gradleProperty("polyglueFixtureLibrary").get())

java {
    toolchain {
        languageVersion = JavaLanguageVersion.of(17)
    }
}

sourceSets {
    main {
        java.srcDirs(ledgerJavaBundle.resolve("java"), ledgerJavaBundle.resolve("support/java"))
    }
}

tasks.withType<JavaCompile>().configureEach {
    options.compilerArgs.addAll(listOf("-Xlint:all", "-Werror"))
}

application {
    mainClass = "polyglue.example.LedgerChecks"
    applicationDefaultJvmArgs = listOf("-Xcheck:jni", "-Dpolyglue.fixture=${fixtureLibrary.absolutePath}")
}
