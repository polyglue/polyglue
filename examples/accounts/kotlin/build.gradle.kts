plugins {
    kotlin("jvm") version "2.4.21"
    application
}

val domainJavaBundle = file(providers.gradleProperty("polyglueDomainJavaBundle").get())
val domainKotlinBundle = file(providers.gradleProperty("polyglueDomainKotlinBundle").get())
val repositoryJavaBundle = file(providers.gradleProperty("polyglueRepositoryJavaBundle").get())
val repositoryKotlinBundle = file(providers.gradleProperty("polyglueRepositoryKotlinBundle").get())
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
        kotlin.srcDirs("accounts")
    }
}

// Both modules declare Java and Kotlin, so their Java bundles add the models both use, the Java bindings and the Java adapters of the runtime.
sourceSets.named("main") {
    java.srcDirs(domainJavaBundle.resolve("java"), repositoryJavaBundle.resolve("java"), repositoryJavaBundle.resolve("support/java"))
}

// Each generated Kotlin bundle adds its sources, and the first one adds the PolyGlue Kotlin support, through its generated Gradle snippet.
listOf(domainKotlinBundle, repositoryKotlinBundle).forEach { bundle -> apply(from = bundle.resolve("polyglue-integration.gradle")) }

application {
    mainClass = "accounts.sample.AccountsCheckKt"
    applicationDefaultJvmArgs = listOf("-Xcheck:jni", "-Djava.library.path=${libraryPath.absolutePath}")
}
