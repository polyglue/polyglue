#include <polyglue/service.h>

#include <memory>
#include <new>
#include <polyglue/jni-values.hpp>
#include <polyglue/service-registry.hpp>

#include "../native-arrays/array-provider.h"
#include "kotlin-list-provider.h"

namespace polyglue_jni = polyglue::jni;

extern "C" JNIEXPORT jint JNICALL Java_polyglue_generated_arrays_StoreBinding_nativeInvoke(JNIEnv*, jobject, jlongArray, jint, jlongArray, jobjectArray, jlongArray, jobjectArray);
extern "C" JNIEXPORT jint JNICALL Java_polyglue_generated_arrays_ListStoreBinding_nativeInvoke(JNIEnv*, jobject, jlongArray, jint, jlongArray, jobjectArray, jlongArray, jobjectArray);

namespace polyglue::example {

using PackedCall = jint (*)(JNIEnv*, jobject, jlongArray, jint, jlongArray, jobjectArray, jlongArray, jobjectArray);

// Sends packed words straight to the generated JNI call of the current service, so the checks can feed it malformed input.
class PackedCalls {
   public:
    static jint invoke(JNIEnv* env, polyglue_service_key key, PackedCall call, jint operation, jlongArray input, jobjectArray inputBytes, jlongArray output, jobjectArray outputBytes) {
        const auto owner = env->NewLongArray(4);

        if (owner == nullptr) {
            return POLYGLUE_RESOURCE_EXHAUSTED;
        }

        polyglue_token token{};
        const auto found = polyglue_service_get(key, &token);

        if (found != POLYGLUE_OK) {
            return polyglue_jni::Values::statusWord(found);
        }

        const auto status = polyglue_jni::Values::writeToken(env, owner, token) ? call(env, nullptr, owner, operation, input, inputBytes, output, outputBytes) : polyglue_jni::Values::statusWord(POLYGLUE_INTERNAL_ERROR);
        const auto released = polyglue_provider_release(token);
        return released == POLYGLUE_OK ? status : polyglue_jni::Values::statusWord(released);
    }
};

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

extern "C" JNIEXPORT jint JNICALL Java_polyglue_example_ArrayChecks_nativePacked(JNIEnv* env, jobject, jint operation, jlongArray input, jobjectArray inputBytes, jlongArray output, jobjectArray outputBytes) {
    return polyglue::example::PackedCalls::invoke(env, polyglue_arrays_interface_store_service_key(), Java_polyglue_generated_arrays_StoreBinding_nativeInvoke, operation, input, inputBytes, output, outputBytes);
}

extern "C" JNIEXPORT jint JNICALL Java_polyglue_example_ArrayChecks_nativePackedList(JNIEnv* env, jobject, jint operation, jlongArray input, jobjectArray inputBytes, jlongArray output, jobjectArray outputBytes) {
    return polyglue::example::PackedCalls::invoke(env, polyglue_arrays_interface_list_store_service_key(), Java_polyglue_generated_arrays_ListStoreBinding_nativeInvoke, operation, input, inputBytes, output, outputBytes);
}

extern "C" JNIEXPORT jint JNICALL Java_polyglue_example_ArrayChecks_nativeSetCpp(JNIEnv*, jobject) {
    return polyglue_jni::Values::statusWord(polyglue_fixture_array_set_service());
}

extern "C" JNIEXPORT jint JNICALL Java_polyglue_example_ArrayChecks_nativeSetCppLists(JNIEnv*, jobject) {
    try {
        polyglue::ServiceRegistry::set<arrays::ListStore>(std::make_shared<KotlinListProvider>());
        return POLYGLUE_OK;
    } catch (const polyglue::RuntimeError& error) {
        return polyglue_jni::Values::statusWord(polyglue::StatusCode::code(error.status()));
    } catch (const std::bad_alloc&) {
        return POLYGLUE_RESOURCE_EXHAUSTED;
    }
}

extern "C" JNIEXPORT jboolean JNICALL Java_polyglue_example_ArrayChecks_nativeVerify(JNIEnv*, jobject) {
    return polyglue_fixture_array_check_service() ? JNI_TRUE : JNI_FALSE;
}

extern "C" JNIEXPORT jboolean JNICALL Java_polyglue_example_ArrayChecks_nativeVerifyLists(JNIEnv*, jobject) {
    try {
        return polyglue::example::ListChecks::verify() ? JNI_TRUE : JNI_FALSE;
    } catch (...) {
        return JNI_FALSE;
    }
}
