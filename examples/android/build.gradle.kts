plugins {
    id("com.android.application") version "9.5.2"
}

val kotlinBundle = file(providers.gradleProperty("polyglueKotlinBundle").get())
val cppBundle = file(providers.gradleProperty("polyglueCppBundle").get())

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
        externalNativeBuild {
            cmake {
                arguments += listOf("-DPOLYGLUE_KOTLIN_BUNDLE=${kotlinBundle.absolutePath}", "-DPOLYGLUE_CPP_BUNDLE=${cppBundle.absolutePath}")
            }
        }
    }

    externalNativeBuild {
        cmake {
            path = file("CMakeLists.txt")
            version = "4.1.2"
        }
    }

    sourceSets.named("main") {
        kotlin.directories.addAll(listOf(kotlinBundle.resolve("kotlin").absolutePath, kotlinBundle.resolve("support/kotlin").absolutePath))
    }
}
