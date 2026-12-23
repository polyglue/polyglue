cmake_minimum_required(VERSION 3.25)
project(PolyGlueNativeTests LANGUAGES C CXX)

enable_testing()
find_package(Threads REQUIRED)
add_subdirectory(../../support support)

add_executable(provider-lifetime provider-lifetime.c)
set_target_properties(provider-lifetime PROPERTIES C_STANDARD 11 C_STANDARD_REQUIRED ON C_EXTENSIONS OFF)
target_link_libraries(provider-lifetime PRIVATE polyglue::runtime)
add_test(NAME provider-lifetime COMMAND provider-lifetime)

add_executable(concurrent-close concurrent-close.cpp)
set_target_properties(concurrent-close PROPERTIES CXX_STANDARD 20 CXX_STANDARD_REQUIRED ON CXX_EXTENSIONS OFF)
target_link_libraries(concurrent-close PRIVATE polyglue::cpp Threads::Threads)
add_test(NAME concurrent-close COMMAND concurrent-close)

add_executable(status-guard status-guard.cpp)
set_target_properties(status-guard PROPERTIES CXX_STANDARD 20 CXX_STANDARD_REQUIRED ON CXX_EXTENSIONS OFF)
target_link_libraries(status-guard PRIVATE polyglue::cpp)
add_test(NAME status-guard COMMAND status-guard)

add_executable(runtime-error runtime-error.cpp)
set_target_properties(runtime-error PROPERTIES CXX_STANDARD 20 CXX_STANDARD_REQUIRED ON CXX_EXTENSIONS OFF)
target_link_libraries(runtime-error PRIVATE polyglue::cpp)
add_test(NAME runtime-error COMMAND runtime-error)

add_executable(async-inline async-inline.c)
set_target_properties(async-inline PROPERTIES C_STANDARD 11 C_STANDARD_REQUIRED ON C_EXTENSIONS OFF)
target_link_libraries(async-inline PRIVATE polyglue::runtime)
add_test(NAME async-inline COMMAND async-inline)

add_executable(async-races async-races.cpp)
set_target_properties(async-races PROPERTIES CXX_STANDARD 20 CXX_STANDARD_REQUIRED ON CXX_EXTENSIONS OFF)
target_link_libraries(async-races PRIVATE polyglue::runtime Threads::Threads)
add_test(NAME async-races COMMAND async-races)

add_executable(async-allocations async-allocations.cpp)
set_target_properties(async-allocations PROPERTIES CXX_STANDARD 20 CXX_STANDARD_REQUIRED ON CXX_EXTENSIONS OFF)
target_link_libraries(async-allocations PRIVATE polyglue::runtime)
add_test(NAME async-allocations COMMAND async-allocations)

add_executable(cancellation cancellation.cpp)
set_target_properties(cancellation PROPERTIES CXX_STANDARD 20 CXX_STANDARD_REQUIRED ON CXX_EXTENSIONS OFF)
target_link_libraries(cancellation PRIVATE polyglue::runtime Threads::Threads)
add_test(NAME cancellation COMMAND cancellation)

add_executable(value-buffer value-buffer.c)
set_target_properties(value-buffer PROPERTIES C_STANDARD 11 C_STANDARD_REQUIRED ON C_EXTENSIONS OFF)
target_link_libraries(value-buffer PRIVATE polyglue::runtime)
add_test(NAME value-buffer COMMAND value-buffer)

add_executable(array-buffer array-buffer.c)
set_target_properties(array-buffer PROPERTIES C_STANDARD 11 C_STANDARD_REQUIRED ON C_EXTENSIONS OFF)
target_link_libraries(array-buffer PRIVATE polyglue::runtime)
add_test(NAME array-buffer COMMAND array-buffer)

add_executable(list-buffer list-buffer.c)
set_target_properties(list-buffer PROPERTIES C_STANDARD 11 C_STANDARD_REQUIRED ON C_EXTENSIONS OFF)
target_link_libraries(list-buffer PRIVATE polyglue::runtime)
add_test(NAME list-buffer COMMAND list-buffer)

add_executable(value-leases value-leases.cpp)
set_target_properties(value-leases PROPERTIES CXX_STANDARD 20 CXX_STANDARD_REQUIRED ON CXX_EXTENSIONS OFF)
target_link_libraries(value-leases PRIVATE polyglue::runtime Threads::Threads)
add_test(NAME value-leases COMMAND value-leases)

add_executable(data-loan data-loan.cpp)
set_target_properties(data-loan PROPERTIES CXX_STANDARD 20 CXX_STANDARD_REQUIRED ON CXX_EXTENSIONS OFF)
target_link_libraries(data-loan PRIVATE polyglue::runtime Threads::Threads)
add_test(NAME data-loan COMMAND data-loan)

set_tests_properties(provider-lifetime concurrent-close async-inline async-races async-allocations cancellation value-buffer array-buffer list-buffer value-leases data-loan PROPERTIES TIMEOUT 10)

add_executable(error-details error-details.cpp)
set_target_properties(error-details PROPERTIES CXX_STANDARD 20 CXX_STANDARD_REQUIRED ON CXX_EXTENSIONS OFF)
target_link_libraries(error-details PRIVATE polyglue::runtime)
add_test(NAME error-details COMMAND error-details)

add_executable(context-reference context-reference.c)
set_target_properties(context-reference PROPERTIES C_STANDARD 11 C_STANDARD_REQUIRED ON C_EXTENSIONS OFF)
target_link_libraries(context-reference PRIVATE polyglue::runtime)
add_test(NAME context-reference COMMAND context-reference)

add_executable(attachment-lifecycle attachment-lifecycle.cpp)
set_target_properties(attachment-lifecycle PROPERTIES CXX_STANDARD 20 CXX_STANDARD_REQUIRED ON CXX_EXTENSIONS OFF)
target_link_libraries(attachment-lifecycle PRIVATE polyglue::runtime Threads::Threads)
add_test(NAME attachment-lifecycle COMMAND attachment-lifecycle)

add_executable(host-attachment host-attachment.cpp)
set_target_properties(host-attachment PROPERTIES CXX_STANDARD 20 CXX_STANDARD_REQUIRED ON CXX_EXTENSIONS OFF)
target_link_libraries(host-attachment PRIVATE polyglue::cpp Threads::Threads)
add_test(NAME host-attachment COMMAND host-attachment)

add_executable(executor-affinity executor-affinity.cpp)
set_target_properties(executor-affinity PROPERTIES CXX_STANDARD 20 CXX_STANDARD_REQUIRED ON CXX_EXTENSIONS OFF)
target_link_libraries(executor-affinity PRIVATE polyglue::runtime Threads::Threads)
add_test(NAME executor-affinity COMMAND executor-affinity)

add_executable(weak-provider weak-provider.cpp)
set_target_properties(weak-provider PROPERTIES CXX_STANDARD 20 CXX_STANDARD_REQUIRED ON CXX_EXTENSIONS OFF)
target_link_libraries(weak-provider PRIVATE polyglue::runtime Threads::Threads)
add_test(NAME weak-provider COMMAND weak-provider)
set_tests_properties(weak-provider PROPERTIES TIMEOUT 20)

add_executable(provider-lease provider-lease.c)
set_target_properties(provider-lease PROPERTIES C_STANDARD 11 C_STANDARD_REQUIRED ON C_EXTENSIONS OFF)
target_link_libraries(provider-lease PRIVATE polyglue::runtime)
add_test(NAME provider-lease COMMAND provider-lease)

add_executable(stream-engine stream-engine.cpp)
set_target_properties(stream-engine PROPERTIES CXX_STANDARD 20 CXX_STANDARD_REQUIRED ON CXX_EXTENSIONS OFF)
target_link_libraries(stream-engine PRIVATE polyglue::runtime Threads::Threads)
add_test(NAME stream-engine COMMAND stream-engine)

add_executable(data-ref data-ref.c)
set_target_properties(data-ref PROPERTIES C_STANDARD 11 C_STANDARD_REQUIRED ON C_EXTENSIONS OFF)
target_link_libraries(data-ref PRIVATE polyglue::runtime)
add_test(NAME data-ref COMMAND data-ref)

add_executable(provider-views provider-views.c)
set_target_properties(provider-views PROPERTIES C_STANDARD 11 C_STANDARD_REQUIRED ON C_EXTENSIONS OFF)
target_link_libraries(provider-views PRIVATE polyglue::runtime)
add_test(NAME provider-views COMMAND provider-views)

add_executable(service-slots service-slots.c)
set_target_properties(service-slots PROPERTIES C_STANDARD 11 C_STANDARD_REQUIRED ON C_EXTENSIONS OFF)
target_link_libraries(service-slots PRIVATE polyglue::runtime)
add_test(NAME service-slots COMMAND service-slots)

add_executable(service-races service-races.cpp)
set_target_properties(service-races PROPERTIES CXX_STANDARD 20 CXX_STANDARD_REQUIRED ON CXX_EXTENSIONS OFF)
target_link_libraries(service-races PRIVATE polyglue::runtime Threads::Threads)
add_test(NAME service-races COMMAND service-races)

add_executable(service-creation service-creation.cpp)
set_target_properties(service-creation PROPERTIES CXX_STANDARD 20 CXX_STANDARD_REQUIRED ON CXX_EXTENSIONS OFF)
target_link_libraries(service-creation PRIVATE polyglue::runtime Threads::Threads)
add_test(NAME service-creation COMMAND service-creation)

add_executable(record-list-words record-list-words.cpp)
set_target_properties(record-list-words PROPERTIES CXX_STANDARD 20 CXX_STANDARD_REQUIRED ON CXX_EXTENSIONS OFF)
target_link_libraries(record-list-words PRIVATE polyglue::cpp)
add_test(NAME record-list-words COMMAND record-list-words)

add_executable(context-limits context-limits.cpp)
set_target_properties(context-limits PROPERTIES CXX_STANDARD 20 CXX_STANDARD_REQUIRED ON CXX_EXTENSIONS OFF)
target_link_libraries(context-limits PRIVATE polyglue::runtime Threads::Threads)
add_test(NAME context-limits COMMAND context-limits)

add_executable(context-budgets context-budgets.cpp)
set_target_properties(context-budgets PROPERTIES CXX_STANDARD 20 CXX_STANDARD_REQUIRED ON CXX_EXTENSIONS OFF)
target_link_libraries(context-budgets PRIVATE polyglue::runtime Threads::Threads)
add_test(NAME context-budgets COMMAND context-budgets)

add_executable(context-trace context-trace.cpp)
set_target_properties(context-trace PROPERTIES CXX_STANDARD 20 CXX_STANDARD_REQUIRED ON CXX_EXTENSIONS OFF)
target_link_libraries(context-trace PRIVATE polyglue::runtime)
add_test(NAME context-trace COMMAND context-trace)

add_executable(capability-transfer capability-transfer.cpp)
set_target_properties(capability-transfer PROPERTIES CXX_STANDARD 20 CXX_STANDARD_REQUIRED ON CXX_EXTENSIONS OFF)
target_link_libraries(capability-transfer PRIVATE polyglue::runtime Threads::Threads)
add_test(NAME capability-transfer COMMAND capability-transfer)

add_executable(fault-sweep fault-sweep.cpp)
set_target_properties(fault-sweep PROPERTIES CXX_STANDARD 20 CXX_STANDARD_REQUIRED ON CXX_EXTENSIONS OFF)
target_link_libraries(fault-sweep PRIVATE polyglue::runtime)
add_test(NAME fault-sweep COMMAND fault-sweep)
set_tests_properties(fault-sweep PROPERTIES TIMEOUT 60)

add_executable(host-misuse host-misuse.cpp)
set_target_properties(host-misuse PROPERTIES CXX_STANDARD 20 CXX_STANDARD_REQUIRED ON CXX_EXTENSIONS OFF)
target_link_libraries(host-misuse PRIVATE polyglue::runtime)
add_test(NAME host-misuse COMMAND host-misuse)

add_executable(dart-waiter dart-waiter.cpp)
set_target_properties(dart-waiter PROPERTIES CXX_STANDARD 20 CXX_STANDARD_REQUIRED ON CXX_EXTENSIONS OFF)
target_include_directories(dart-waiter PRIVATE ../../support/dart/include)
target_link_libraries(dart-waiter PRIVATE polyglue::cpp Threads::Threads)
add_test(NAME dart-waiter COMMAND dart-waiter)
set_tests_properties(dart-waiter PROPERTIES TIMEOUT 60)

add_executable(dart-crossing dart-crossing.cpp)
set_target_properties(dart-crossing PROPERTIES CXX_STANDARD 20 CXX_STANDARD_REQUIRED ON CXX_EXTENSIONS OFF)
target_include_directories(dart-crossing PRIVATE ../../support/dart/include)
target_link_libraries(dart-crossing PRIVATE polyglue::cpp Threads::Threads)
add_test(NAME dart-crossing COMMAND dart-crossing)
set_tests_properties(dart-crossing PROPERTIES TIMEOUT 60)
