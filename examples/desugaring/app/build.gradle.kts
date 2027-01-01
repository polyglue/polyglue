plugins {
    id("com.android.application") version "9.5.2"
}

// The app knows the Kotlin bindings only as a prebuilt AAR, so its own build is the one that desugars them.
dependencies {
    implementation(files(providers.gradleProperty("polyglueLibrary").get()))
    implementation("org.jetbrains.kotlinx:kotlinx-coroutines-core:1.10.2")
    coreLibraryDesugaring("com.android.tools:desugar_jdk_libs:2.1.5")
}

dependencyLocking {
    lockAllConfigurations()
}

android {
    namespace = "polyglue.example.desugaring"
    compileSdk = 36

    defaultConfig {
        applicationId = "polyglue.example.desugaring"
        minSdk = 21
        targetSdk = 36
    }

    compileOptions {
        isCoreLibraryDesugaringEnabled = true
        // The generated Java models are Java 17 sealed classes, and the library compiles the shared runtime as Java 11.
        sourceCompatibility = JavaVersion.VERSION_17
        targetCompatibility = JavaVersion.VERSION_17
    }

    buildTypes {
        release {
            isMinifyEnabled = true
            signingConfig = signingConfigs.getByName("debug")
            proguardFiles(getDefaultProguardFile("proguard-android-optimize.txt"), "keep-rules.pro")
        }
    }

    sourceSets.named("main") {
        kotlin.directories.addAll(listOf("../../schedule/android", "../../booking/android"))
        // The library already brings the runtime in the jvm folder of the support, so the app adds only the part for Java.
        java.directories.addAll(listOf("../../booking/generated/java", "generated/support/java"))
    }
}
