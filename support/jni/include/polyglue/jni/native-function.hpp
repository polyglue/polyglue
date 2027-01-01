#ifndef POLYGLUE_JNI_NATIVE_FUNCTION_HPP
#define POLYGLUE_JNI_NATIVE_FUNCTION_HPP

#include <jni.h>

#include <polyglue/failure.hpp>
#include <polyglue/jni/environment.hpp>
#include <polyglue/jni/errors.hpp>
#include <string_view>
#include <type_traits>

namespace polyglue::jni {

// The body of a native function of the JVM. A failure becomes the exception the JVM throws once the function returns.
class NativeFunction {
   public:
    NativeFunction() = delete;

    template <typename Body>
    static auto run(JNIEnv* env, Body body, std::string_view operation = {}) noexcept {
        using Result = decltype(body(std::declval<Environment&>()));

        try {
            Environment environment(env);
            return body(environment);
        } catch (...) {
            Errors::raise(env, detail::Failure::current(operation, "call"));

            if constexpr (!std::is_void_v<Result>) {
                return Result{};
            }
        }
    }
};

}  // namespace polyglue::jni

#endif
