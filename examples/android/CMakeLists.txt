cmake_minimum_required(VERSION 3.25)
project(polyglue_android_checks LANGUAGES C CXX)

add_subdirectory("${POLYGLUE_KOTLIN_BUNDLE}/support" support)
include("${POLYGLUE_KOTLIN_BUNDLE}/support/jni/jni-target.cmake")
add_library(nominal-fixture OBJECT ../nominal/household-interop.cpp)
target_include_directories(nominal-fixture PRIVATE "${POLYGLUE_NOMINAL_CPP_BUNDLE}")
target_link_libraries(nominal-fixture PRIVATE polyglue::cpp)
target_compile_options(nominal-fixture PRIVATE -Wall -Wextra -Werror)

add_library(values-fixture OBJECT ../native-values/values-interop.cpp)
target_include_directories(values-fixture PRIVATE "${POLYGLUE_VALUES_CPP_BUNDLE}")
target_link_libraries(values-fixture PRIVATE polyglue::cpp)
target_compile_options(values-fixture PRIVATE -Wall -Wextra -Werror)

add_library(audio-fixture OBJECT audio-fixture.cpp)
target_include_directories(audio-fixture PRIVATE "${POLYGLUE_AUDIO_CPP_BUNDLE}")
target_link_libraries(audio-fixture PRIVATE polyglue::cpp polyglue::jni)
target_compile_options(audio-fixture PRIVATE -Wall -Wextra -Werror)

add_library(async-fixture OBJECT async-fixture.cpp ../native-async/managed-fixture.cpp)
target_include_directories(async-fixture PRIVATE "${POLYGLUE_ASYNC_CPP_BUNDLE}")
target_link_libraries(async-fixture PRIVATE polyglue::cpp polyglue::jni)
target_compile_options(async-fixture PRIVATE -Wall -Wextra -Werror)

add_library(result-fixture OBJECT result-fixture.cpp ../native-result/managed-fixture.cpp ../native-result/login-provider.cpp)
target_include_directories(result-fixture PRIVATE "${POLYGLUE_RESULT_CPP_BUNDLE}")
target_link_libraries(result-fixture PRIVATE polyglue::cpp polyglue::jni)
target_compile_options(result-fixture PRIVATE -Wall -Wextra -Werror)

add_library(optional-fixture OBJECT optional-fixture.cpp ../native-optional/managed-fixture.cpp)
target_include_directories(optional-fixture PRIVATE "${POLYGLUE_OPTIONAL_CPP_BUNDLE}")
target_link_libraries(optional-fixture PRIVATE polyglue::cpp polyglue::jni)
target_compile_options(optional-fixture PRIVATE -Wall -Wextra -Werror)

add_library(array-fixture OBJECT array-fixture.cpp ../native-arrays/array-provider.cpp)
target_include_directories(array-fixture PRIVATE "${POLYGLUE_ARRAY_CPP_BUNDLE}")
target_link_libraries(array-fixture PRIVATE polyglue::cpp polyglue::jni)
target_compile_options(array-fixture PRIVATE -Wall -Wextra -Werror)

add_library(registry-fixture OBJECT registry-fixture.cpp ../registry/native/services-core.cpp)
target_include_directories(registry-fixture PRIVATE "${POLYGLUE_REGISTRY_CPP_BUNDLE}" ../registry/native)
target_link_libraries(registry-fixture PRIVATE polyglue::cpp polyglue::jni)
target_compile_options(registry-fixture PRIVATE -Wall -Wextra -Werror)

add_library(player-fixture OBJECT player-fixture.cpp ../player/native/player-core.cpp)
target_include_directories(player-fixture PRIVATE "${POLYGLUE_PLAYER_CPP_BUNDLE}" ../player/native)
target_link_libraries(player-fixture PRIVATE polyglue::cpp polyglue::jni)
target_compile_options(player-fixture PRIVATE -Wall -Wextra -Werror)

add_library(greetings-fixture OBJECT ../greetings/cpp/greeter.cpp "${POLYGLUE_GREETINGS_CPP_BUNDLE}/greetings.cpp")
target_include_directories(greetings-fixture PRIVATE "${POLYGLUE_GREETINGS_CPP_BUNDLE}")
target_link_libraries(greetings-fixture PRIVATE polyglue::cpp)
target_compile_options(greetings-fixture PRIVATE -Wall -Wextra -Werror)

add_library(subscriptions-fixture OBJECT ../subscriptions/cpp/news-feed.cpp ../subscriptions/cpp/battery-monitor.cpp "${POLYGLUE_SUBSCRIPTIONS_CPP_BUNDLE}/subscriptions.cpp")
target_include_directories(subscriptions-fixture PRIVATE "${POLYGLUE_SUBSCRIPTIONS_CPP_BUNDLE}")
target_link_libraries(subscriptions-fixture PRIVATE polyglue::cpp)
target_compile_options(subscriptions-fixture PRIVATE -Wall -Wextra -Werror)

add_library(collections-fixture OBJECT ../collections/cpp/catalog.cpp "${POLYGLUE_COLLECTIONS_CPP_BUNDLE}/collections.cpp")
target_include_directories(collections-fixture PRIVATE "${POLYGLUE_COLLECTIONS_CPP_BUNDLE}")
target_link_libraries(collections-fixture PRIVATE polyglue::cpp)
target_compile_options(collections-fixture PRIVATE -Wall -Wextra -Werror)

add_library(schedule-fixture OBJECT ../schedule/cpp/planner.cpp "${POLYGLUE_SCHEDULE_CPP_BUNDLE}/schedule.cpp")
target_include_directories(schedule-fixture PRIVATE "${POLYGLUE_SCHEDULE_CPP_BUNDLE}")
target_link_libraries(schedule-fixture PRIVATE polyglue::cpp)
target_compile_options(schedule-fixture PRIVATE -Wall -Wextra -Werror)

add_library(inventory-fixture OBJECT ../inventory/cpp/inventory.cpp "${POLYGLUE_INVENTORY_CPP_BUNDLE}/inventory.cpp")
target_include_directories(inventory-fixture PRIVATE "${POLYGLUE_INVENTORY_CPP_BUNDLE}")
target_link_libraries(inventory-fixture PRIVATE polyglue::cpp)
target_compile_options(inventory-fixture PRIVATE -Wall -Wextra -Werror)

add_library(kitchen-fixture OBJECT ../linked-modules/kitchen/cpp/kitchen.cpp "${POLYGLUE_KITCHEN_CPP_BUNDLE}/kitchen.cpp")
target_include_directories(kitchen-fixture PRIVATE "${POLYGLUE_KITCHEN_CPP_BUNDLE}" "${POLYGLUE_PANTRY_CPP_BUNDLE}/include")
target_link_libraries(kitchen-fixture PRIVATE polyglue::cpp)
target_compile_options(kitchen-fixture PRIVATE -Wall -Wextra -Werror)

add_library(meter-fixture OBJECT ../meter/cpp/meter.cpp "${POLYGLUE_METER_CPP_BUNDLE}/meter.cpp" meter-fixture.cpp)
target_include_directories(meter-fixture PRIVATE "${POLYGLUE_METER_CPP_BUNDLE}")
target_link_libraries(meter-fixture PRIVATE polyglue::cpp polyglue::jni)
target_compile_options(meter-fixture PRIVATE -Wall -Wextra -Werror)
add_library(shelter-fixture OBJECT ../shelter/cpp/shelter.cpp "${POLYGLUE_SHELTER_CPP_BUNDLE}/shelter.cpp")
target_include_directories(shelter-fixture PRIVATE "${POLYGLUE_SHELTER_CPP_BUNDLE}")
target_link_libraries(shelter-fixture PRIVATE polyglue::cpp)
target_compile_options(shelter-fixture PRIVATE -Wall -Wextra -Werror)

add_library(shop-fixture OBJECT ../paired/cpp/cart.cpp "${POLYGLUE_SHOP_CPP_BUNDLE}/shop.cpp")
target_include_directories(shop-fixture PRIVATE "${POLYGLUE_SHOP_CPP_BUNDLE}" ../paired/cpp)
target_link_libraries(shop-fixture PRIVATE polyglue::cpp)
target_compile_options(shop-fixture PRIVATE -Wall -Wextra -Werror)

# The kitchen header includes the pantry header through the pantry bundle's include prefix.
set_source_files_properties("${POLYGLUE_KITCHEN_KOTLIN_BUNDLE}/kitchen-kotlin.cpp" PROPERTIES INCLUDE_DIRECTORIES "${POLYGLUE_PANTRY_KOTLIN_BUNDLE}/include")

# The app binary takes the name polyglue.yaml gives it, so the generated support loads it on the first call.
add_library(android_checks SHARED
    "${POLYGLUE_KOTLIN_BUNDLE}/calculator-kotlin.cpp"
    "${POLYGLUE_NOMINAL_KOTLIN_BUNDLE}/household-kotlin.cpp"
    "${POLYGLUE_VALUES_KOTLIN_BUNDLE}/messages-kotlin.cpp"
    "${POLYGLUE_AUDIO_KOTLIN_BUNDLE}/playback-kotlin.cpp"
    "${POLYGLUE_ASYNC_KOTLIN_BUNDLE}/async-example-kotlin.cpp"
    "${POLYGLUE_RESULT_KOTLIN_BUNDLE}/auth-kotlin.cpp"
    "${POLYGLUE_OPTIONAL_KOTLIN_BUNDLE}/preferences-kotlin.cpp"
    "${POLYGLUE_ARRAY_KOTLIN_BUNDLE}/arrays-kotlin.cpp"
    "${POLYGLUE_REGISTRY_KOTLIN_BUNDLE}/services-kotlin.cpp"
    "${POLYGLUE_PLAYER_KOTLIN_BUNDLE}/player-kotlin.cpp"
    "${POLYGLUE_GREETINGS_KOTLIN_BUNDLE}/greetings-kotlin.cpp"
    "${POLYGLUE_SUBSCRIPTIONS_KOTLIN_BUNDLE}/subscriptions-kotlin.cpp"
    "${POLYGLUE_COLLECTIONS_KOTLIN_BUNDLE}/collections-kotlin.cpp"
    "${POLYGLUE_SCHEDULE_KOTLIN_BUNDLE}/schedule-kotlin.cpp"
    "${POLYGLUE_INVENTORY_KOTLIN_BUNDLE}/inventory-kotlin.cpp"
    "${POLYGLUE_PANTRY_KOTLIN_BUNDLE}/pantry-kotlin.cpp"
    "${POLYGLUE_KITCHEN_KOTLIN_BUNDLE}/kitchen-kotlin.cpp"
    "${POLYGLUE_METER_KOTLIN_BUNDLE}/meter-kotlin.cpp"
    "${POLYGLUE_SHELTER_KOTLIN_BUNDLE}/shelter-kotlin.cpp"
    "${POLYGLUE_SHOP_KOTLIN_BUNDLE}/shop-kotlin.cpp"
    "${POLYGLUE_SHOP_JAVA_BUNDLE}/shop-java.cpp"
    ../native/calculator-interop.cpp
    calculator-fixture.cpp
    nominal-fixture.cpp
    values-fixture.cpp
)
target_include_directories(android_checks PRIVATE
    "${POLYGLUE_CPP_BUNDLE}"
    ../native
)
target_link_libraries(android_checks PRIVATE polyglue::cpp polyglue::jni nominal-fixture values-fixture audio-fixture async-fixture result-fixture optional-fixture array-fixture registry-fixture player-fixture greetings-fixture subscriptions-fixture collections-fixture schedule-fixture inventory-fixture kitchen-fixture meter-fixture shelter-fixture shop-fixture)
target_compile_options(android_checks PRIVATE -Wall -Wextra -Werror)
