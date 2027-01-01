plugins {
    id("com.android.application") version "9.5.2"
}

// The module has no dates, so the app must run on the oldest Android without core library desugaring.
dependencies {
    implementation("org.jetbrains.kotlinx:kotlinx-coroutines-core:1.10.2")
}

dependencyLocking {
    lockAllConfigurations()
}

android {
    namespace = "polyglue.example.oldest"
    compileSdk = 36
    ndkVersion = "30.0.16248370"

    defaultConfig {
        applicationId = "polyglue.example.oldest"
        minSdk = 21
        targetSdk = 36
        ndk {
            abiFilters.addAll(providers.gradleProperty("polyglueAbi").get().split(","))
        }
    }

    externalNativeBuild {
        cmake {
            path = file("CMakeLists.txt")
            version = "4.1.2"
        }
    }

    compileOptions {
        sourceCompatibility = JavaVersion.VERSION_11
        targetCompatibility = JavaVersion.VERSION_11
    }

    buildTypes {
        release {
            isMinifyEnabled = true
            signingConfig = signingConfigs.getByName("debug")
            proguardFiles(getDefaultProguardFile("proguard-android-optimize.txt"), "keep-rules.pro")
        }
    }

    // Kotlin needs the runtime in the jvm folder, which is Java.
    sourceSets.named("main") {
        kotlin.directories.addAll(listOf("generated/kotlin", "generated/support/kotlin"))
        java.directories.add("generated/support/jvm")
    }
}
