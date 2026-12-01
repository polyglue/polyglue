plugins {
    id("com.android.application") version "9.5.2"
}

val kotlinBundle = file(providers.gradleProperty("polyglueKotlinBundle").get())
val cppBundle = file(providers.gradleProperty("polyglueCppBundle").get())
val nominalKotlinBundle = file(providers.gradleProperty("polyglueNominalKotlinBundle").get())
val nominalCppBundle = file(providers.gradleProperty("polyglueNominalCppBundle").get())
val valuesKotlinBundle = file(providers.gradleProperty("polyglueValuesKotlinBundle").get())
val valuesCppBundle = file(providers.gradleProperty("polyglueValuesCppBundle").get())

val audioKotlinBundle = file(providers.gradleProperty("polyglueAudioKotlinBundle").get())
val audioCppBundle = file(providers.gradleProperty("polyglueAudioCppBundle").get())

val asyncKotlinBundle = file(providers.gradleProperty("polyglueAsyncKotlinBundle").get())
val asyncCppBundle = file(providers.gradleProperty("polyglueAsyncCppBundle").get())

val resultKotlinBundle = file(providers.gradleProperty("polyglueResultKotlinBundle").get())
val resultCppBundle = file(providers.gradleProperty("polyglueResultCppBundle").get())

val optionalKotlinBundle = file(providers.gradleProperty("polyglueOptionalKotlinBundle").get())
val optionalCppBundle = file(providers.gradleProperty("polyglueOptionalCppBundle").get())

val arrayKotlinBundle = file(providers.gradleProperty("polyglueArrayKotlinBundle").get())
val arrayCppBundle = file(providers.gradleProperty("polyglueArrayCppBundle").get())

val registryKotlinBundle = file(providers.gradleProperty("polyglueRegistryKotlinBundle").get())
val registryCppBundle = file(providers.gradleProperty("polyglueRegistryCppBundle").get())

val playerKotlinBundle = file(providers.gradleProperty("polygluePlayerKotlinBundle").get())
val playerCppBundle = file(providers.gradleProperty("polygluePlayerCppBundle").get())

val templatesKotlinBundle = file(providers.gradleProperty("polyglueTemplatesKotlinBundle").get())
val greetingsKotlinBundle = file(providers.gradleProperty("polyglueGreetingsKotlinBundle").get())
val greetingsCppBundle = file(providers.gradleProperty("polyglueGreetingsCppBundle").get())
val subscriptionsKotlinBundle = file(providers.gradleProperty("polyglueSubscriptionsKotlinBundle").get())
val subscriptionsCppBundle = file(providers.gradleProperty("polyglueSubscriptionsCppBundle").get())
val collectionsKotlinBundle = file(providers.gradleProperty("polyglueCollectionsKotlinBundle").get())
val collectionsCppBundle = file(providers.gradleProperty("polyglueCollectionsCppBundle").get())
val scheduleKotlinBundle = file(providers.gradleProperty("polyglueScheduleKotlinBundle").get())
val scheduleCppBundle = file(providers.gradleProperty("polyglueScheduleCppBundle").get())
val inventoryKotlinBundle = file(providers.gradleProperty("polyglueInventoryKotlinBundle").get())
val inventoryCppBundle = file(providers.gradleProperty("polyglueInventoryCppBundle").get())
val pantryKotlinBundle = file(providers.gradleProperty("polygluePantryKotlinBundle").get())
val pantryCppBundle = file(providers.gradleProperty("polygluePantryCppBundle").get())
val kitchenKotlinBundle = file(providers.gradleProperty("polyglueKitchenKotlinBundle").get())
val kitchenCppBundle = file(providers.gradleProperty("polyglueKitchenCppBundle").get())
val meterKotlinBundle = file(providers.gradleProperty("polyglueMeterKotlinBundle").get())
val meterCppBundle = file(providers.gradleProperty("polyglueMeterCppBundle").get())
val shelterKotlinBundle = file(providers.gradleProperty("polyglueShelterKotlinBundle").get())
val shelterCppBundle = file(providers.gradleProperty("polyglueShelterCppBundle").get())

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
        externalNativeBuild {
            cmake {
                arguments += listOf("-DPOLYGLUE_KOTLIN_BUNDLE=${kotlinBundle.absolutePath}", "-DPOLYGLUE_CPP_BUNDLE=${cppBundle.absolutePath}", "-DPOLYGLUE_NOMINAL_KOTLIN_BUNDLE=${nominalKotlinBundle.absolutePath}", "-DPOLYGLUE_NOMINAL_CPP_BUNDLE=${nominalCppBundle.absolutePath}", "-DPOLYGLUE_VALUES_KOTLIN_BUNDLE=${valuesKotlinBundle.absolutePath}", "-DPOLYGLUE_VALUES_CPP_BUNDLE=${valuesCppBundle.absolutePath}", "-DPOLYGLUE_AUDIO_KOTLIN_BUNDLE=${audioKotlinBundle.absolutePath}", "-DPOLYGLUE_AUDIO_CPP_BUNDLE=${audioCppBundle.absolutePath}", "-DPOLYGLUE_ASYNC_KOTLIN_BUNDLE=${asyncKotlinBundle.absolutePath}", "-DPOLYGLUE_ASYNC_CPP_BUNDLE=${asyncCppBundle.absolutePath}", "-DPOLYGLUE_RESULT_KOTLIN_BUNDLE=${resultKotlinBundle.absolutePath}", "-DPOLYGLUE_RESULT_CPP_BUNDLE=${resultCppBundle.absolutePath}", "-DPOLYGLUE_OPTIONAL_KOTLIN_BUNDLE=${optionalKotlinBundle.absolutePath}", "-DPOLYGLUE_OPTIONAL_CPP_BUNDLE=${optionalCppBundle.absolutePath}", "-DPOLYGLUE_ARRAY_KOTLIN_BUNDLE=${arrayKotlinBundle.absolutePath}", "-DPOLYGLUE_ARRAY_CPP_BUNDLE=${arrayCppBundle.absolutePath}", "-DPOLYGLUE_REGISTRY_KOTLIN_BUNDLE=${registryKotlinBundle.absolutePath}", "-DPOLYGLUE_REGISTRY_CPP_BUNDLE=${registryCppBundle.absolutePath}", "-DPOLYGLUE_PLAYER_KOTLIN_BUNDLE=${playerKotlinBundle.absolutePath}", "-DPOLYGLUE_PLAYER_CPP_BUNDLE=${playerCppBundle.absolutePath}", "-DPOLYGLUE_GREETINGS_KOTLIN_BUNDLE=${greetingsKotlinBundle.absolutePath}", "-DPOLYGLUE_GREETINGS_CPP_BUNDLE=${greetingsCppBundle.absolutePath}", "-DPOLYGLUE_SUBSCRIPTIONS_KOTLIN_BUNDLE=${subscriptionsKotlinBundle.absolutePath}", "-DPOLYGLUE_SUBSCRIPTIONS_CPP_BUNDLE=${subscriptionsCppBundle.absolutePath}", "-DPOLYGLUE_COLLECTIONS_KOTLIN_BUNDLE=${collectionsKotlinBundle.absolutePath}", "-DPOLYGLUE_COLLECTIONS_CPP_BUNDLE=${collectionsCppBundle.absolutePath}", "-DPOLYGLUE_SCHEDULE_KOTLIN_BUNDLE=${scheduleKotlinBundle.absolutePath}", "-DPOLYGLUE_SCHEDULE_CPP_BUNDLE=${scheduleCppBundle.absolutePath}", "-DPOLYGLUE_INVENTORY_KOTLIN_BUNDLE=${inventoryKotlinBundle.absolutePath}", "-DPOLYGLUE_INVENTORY_CPP_BUNDLE=${inventoryCppBundle.absolutePath}", "-DPOLYGLUE_PANTRY_KOTLIN_BUNDLE=${pantryKotlinBundle.absolutePath}", "-DPOLYGLUE_PANTRY_CPP_BUNDLE=${pantryCppBundle.absolutePath}", "-DPOLYGLUE_KITCHEN_KOTLIN_BUNDLE=${kitchenKotlinBundle.absolutePath}", "-DPOLYGLUE_KITCHEN_CPP_BUNDLE=${kitchenCppBundle.absolutePath}", "-DPOLYGLUE_METER_KOTLIN_BUNDLE=${meterKotlinBundle.absolutePath}", "-DPOLYGLUE_METER_CPP_BUNDLE=${meterCppBundle.absolutePath}", "-DPOLYGLUE_SHELTER_KOTLIN_BUNDLE=${shelterKotlinBundle.absolutePath}", "-DPOLYGLUE_SHELTER_CPP_BUNDLE=${shelterCppBundle.absolutePath}")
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
        kotlin.directories.addAll(listOf(kotlinBundle.resolve("kotlin").absolutePath, kotlinBundle.resolve("support/kotlin").absolutePath, nominalKotlinBundle.resolve("kotlin").absolutePath, valuesKotlinBundle.resolve("kotlin").absolutePath, audioKotlinBundle.resolve("kotlin").absolutePath, audioKotlinBundle.resolve("support/kotlin-async").absolutePath, asyncKotlinBundle.resolve("kotlin").absolutePath, resultKotlinBundle.resolve("kotlin").absolutePath, optionalKotlinBundle.resolve("kotlin").absolutePath, arrayKotlinBundle.resolve("kotlin").absolutePath, registryKotlinBundle.resolve("kotlin").absolutePath, playerKotlinBundle.resolve("kotlin").absolutePath, templatesKotlinBundle.resolve("kotlin").absolutePath, greetingsKotlinBundle.resolve("kotlin").absolutePath, subscriptionsKotlinBundle.resolve("kotlin").absolutePath, collectionsKotlinBundle.resolve("kotlin").absolutePath, scheduleKotlinBundle.resolve("kotlin").absolutePath, inventoryKotlinBundle.resolve("kotlin").absolutePath, pantryKotlinBundle.resolve("kotlin").absolutePath, kitchenKotlinBundle.resolve("kotlin").absolutePath, meterKotlinBundle.resolve("kotlin").absolutePath, shelterKotlinBundle.resolve("kotlin").absolutePath))
    }

    sourceSets.named("androidTest") {
        kotlin.directories.addAll(listOf("../audio/android", "../registry/android", "../player/android", "../templates/android", "../greetings/android", "../subscriptions/android", "../collections/android", "../schedule/android", "../inventory/android", "../linked-modules/android", "../meter/android", "../shelter/android"))
    }
}
