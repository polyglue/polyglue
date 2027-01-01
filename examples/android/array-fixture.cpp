#include <jni.h>

#include <memory>
#include <new>
#include <polyglue/service-registry.hpp>

#include "../native-arrays/array-provider.h"
#include "kotlin-list-provider.h"

namespace polyglue::example {

// Checks the current list store service from C++.
class ListChecks {
   public:
    static bool verify() {
        const auto store = polyglue::ServiceRegistry::get<arrays::ListStore>();
        const auto echoed = store->echo(arrays::Series{});
        const auto good = store->inspect(std::vector<float>{1.5f, -2.0f, 1.5f});
        const auto bad = store->inspect(std::nullopt);
        const std::vector<double> inputs{0.5, -8.0, 0.5};
        const std::vector<std::string> names{std::string{"a\0b", 3}, "", std::string{"a\0b", 3}};
        const std::vector<std::vector<std::uint8_t>> blobs{{0, 255}, {}, {0, 255}};
        auto submitted = arrays::Series{};
        submitted.names = names;
        submitted.blobs = blobs;
        const auto transferred = store->transfer("x", submitted).get();
        const auto rejected = store->transfer("x", std::nullopt).get();
        const std::vector<std::vector<std::uint8_t>> expectedError{{0, 255}, {}};
        return echoed.switches == std::vector<bool>{true, false, true} && echoed.exact == std::vector<std::uint64_t>{UINT64_MAX, UINT64_C(9007199254740993)} && !echoed.floats &&
               good.isSuccess() && good.value() == std::vector<float>{1.5f, -2.0f, 1.5f} && !bad.isSuccess() && bad.error() == std::vector<bool>{true, false, true} &&
               store->measure("x", inputs).get() == inputs && store->texts(names) == names &&
               transferred.isSuccess() && transferred.value().names == names && transferred.value().blobs == blobs &&
               !rejected.isSuccess() && rejected.error() == expectedError;
    }
};

}  // namespace polyglue::example

extern "C" JNIEXPORT jint JNICALL Java_polyglue_example_ArrayChecks_nativeSetCpp(JNIEnv*, jobject) {
    return static_cast<jint>(array_provider_set_service());
}

extern "C" JNIEXPORT jint JNICALL Java_polyglue_example_ArrayChecks_nativeSetCppLists(JNIEnv*, jobject) {
    try {
        polyglue::ServiceRegistry::set<arrays::ListStore>(std::make_shared<KotlinListProvider>());
        return static_cast<jint>(polyglue::Status::Ok);
    } catch (const polyglue::RuntimeError& error) {
        return static_cast<jint>(error.status());
    } catch (const std::bad_alloc&) {
        return static_cast<jint>(polyglue::Status::ResourceExhausted);
    }
}

extern "C" JNIEXPORT jboolean JNICALL Java_polyglue_example_ArrayChecks_nativeVerify(JNIEnv*, jobject) {
    return array_provider_check_service() ? JNI_TRUE : JNI_FALSE;
}

extern "C" JNIEXPORT jboolean JNICALL Java_polyglue_example_ArrayChecks_nativeVerifyLists(JNIEnv*, jobject) {
    try {
        return polyglue::example::ListChecks::verify() ? JNI_TRUE : JNI_FALSE;
    } catch (...) {
        return JNI_FALSE;
    }
}
