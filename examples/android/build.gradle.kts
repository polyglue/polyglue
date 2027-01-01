plugins {
    id("com.android.application") version "9.5.2"
}

// Each module keeps its generated code beside its YAML, and the app has one support folder.
val modules = listOf("audio", "collections", "greetings", "inventory", "linked-modules/kitchen", "linked-modules/pantry", "meter", "native", "native-arrays", "native-async", "native-optional", "native-result", "native-values", "nominal", "paired", "player", "registry", "schedule", "shelter", "subscriptions", "templates")
val support = "generated/support"

dependencies {
    implementation("org.jetbrains.kotlinx:kotlinx-coroutines-core:1.10.2")
}

dependencyLocking {
    lockAllConfigurations()
}

android {
    namespace = "polyglue.example"
    compileSdk = 36
    ndkVersion = "30.0.16248370"

    defaultConfig {
        applicationId = "polyglue.example"
        minSdk = 26
        targetSdk = 36
        testInstrumentationRunner = "polyglue.example.CalculatorInstrumentation"
        ndk {
            abiFilters.add(providers.gradleProperty("polyglueAbi").get())
        }
    }

    externalNativeBuild {
        cmake {
            path = file("CMakeLists.txt")
            version = "4.1.2"
        }
    }

    // The generated Java models of the shop module are Java 17 sealed classes.
    compileOptions {
        sourceCompatibility = JavaVersion.VERSION_17
        targetCompatibility = JavaVersion.VERSION_17
    }

    // Kotlin needs the runtime in the jvm folder, which is Java. The shop module declares Java and Kotlin, so its Java code holds the models both use, and the java folder of the support holds what the Java bindings need.
    // The app code of the shelter holds the implementations the IDL names, because the generated bindings create them.
    sourceSets.named("main") {
        kotlin.directories.addAll(modules.map { "../$it/generated/kotlin" })
        kotlin.directories.addAll(listOf("$support/kotlin", "../shelter/app"))
        java.directories.addAll(listOf("../paired/generated/java", "$support/jvm", "$support/java"))
    }

    sourceSets.named("androidTest") {
        kotlin.directories.addAll(listOf("../audio/android", "../registry/android", "../player/android", "../templates/android", "../greetings/android", "../subscriptions/android", "../collections/android", "../schedule/android", "../inventory/android", "../linked-modules/android", "../meter/android", "../shelter/android", "../paired/kotlin"))
        java.directories.add("../paired/java")
    }
}
