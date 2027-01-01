plugins {
    id("com.android.library") version "9.5.2"
}

dependencies {
    api("org.jetbrains.kotlinx:kotlinx-coroutines-core:1.10.2")
    coreLibraryDesugaring("com.android.tools:desugar_jdk_libs:2.1.5")
}

dependencyLocking {
    lockAllConfigurations()
}

android {
    namespace = "polyglue.example.schedule"
    compileSdk = 36
    ndkVersion = "30.0.16248370"

    defaultConfig {
        minSdk = 21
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

    // The dates of the schedule need java.time, which Android has from API 26. Desugaring brings it to the older devices minSdk allows.
    compileOptions {
        isCoreLibraryDesugaringEnabled = true
        sourceCompatibility = JavaVersion.VERSION_11
        targetCompatibility = JavaVersion.VERSION_11
    }

    // Kotlin needs the runtime in the jvm folder, which is Java.
    sourceSets.named("main") {
        kotlin.directories.addAll(listOf("../../schedule/generated/kotlin", "../../booking/generated/kotlin", "generated/support/kotlin"))
        java.directories.add("generated/support/jvm")
    }
}
