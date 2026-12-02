#include <cstdint>
#include <new>
#include <polyglue/jni-creators.hpp>
#include <polyglue/jni-thread.hpp>
#include <string_view>

namespace polyglue::jni {

// A declaration that cannot be recorded leaves the service without a declared implementation, so its first call fails with MissingService instead of creating something else.
Creators::Declaration::Declaration(polyglue_service_key key, std::uint32_t language, const char* implementation, const char* binding) noexcept {
    const std::string_view name(implementation);

    if (polyglue_service_declare(key, language, {reinterpret_cast<const std::uint8_t*>(name.data()), name.size()}) != POLYGLUE_OK) {
        return;
    }

    try {
        const std::lock_guard lock(mutex());
        entries().push_back(Entry{std::string(reinterpret_cast<const char*>(key.identity.data), static_cast<std::size_t>(key.identity.size)), std::string(name), binding, language, nullptr, nullptr});
    } catch (const std::bad_alloc&) {
        return;
    }
}

// The binding classes are found here, while the class loader that loads the app binary is current. A class that is missing stays unresolved, and its service fails with MissingService naming it.
jint Creators::load(JavaVM* vm, JNIEnv* env) noexcept {
    {
        const std::lock_guard lock(mutex());

        for (auto& entry : entries()) {
            const auto local = env->FindClass(entry.binding.c_str());

            if (local == nullptr) {
                env->ExceptionClear();
                continue;
            }

            const auto method = env->GetStaticMethodID(local, "createImplementation", "()V");
            const auto global = method == nullptr ? nullptr : static_cast<jclass>(env->NewGlobalRef(local));
            env->ExceptionClear();
            env->DeleteLocalRef(local);

            if (global != nullptr) {
                entry.type = global;
                entry.create = method;
            }
        }
    }

    if (polyglue_service_bind_creator(POLYGLUE_SERVICE_LANGUAGE_KOTLIN, vm, createImplementation) != POLYGLUE_OK || polyglue_service_bind_creator(POLYGLUE_SERVICE_LANGUAGE_JAVA, vm, createImplementation) != POLYGLUE_OK) {
        return JNI_ERR;
    }

    return JNI_VERSION_1_6;
}

polyglue_status POLYGLUE_CALL Creators::createImplementation(void* host, polyglue_service_key key, polyglue_bytes_view implementation, polyglue_error_details** details) {
    try {
        const std::string identity(reinterpret_cast<const char*>(key.identity.data), static_cast<std::size_t>(key.identity.size));
        const std::string name(reinterpret_cast<const char*>(implementation.data), static_cast<std::size_t>(implementation.size));
        jclass type = nullptr;
        jmethodID create = nullptr;

        {
            const std::lock_guard lock(mutex());

            for (const auto& entry : entries()) {
                if (entry.identity == identity && entry.implementation == name) {
                    type = entry.type;
                    create = entry.create;
                }
            }
        }

        if (type == nullptr) {
            return fail(POLYGLUE_MISSING_SERVICE, identity, "The class " + name + " named for " + identity + " is not in the app, or its binding was not found when the app binary loaded", details);
        }

        // A thread without a JVM is attached for the creation and detached afterwards.
        const Thread thread(static_cast<JavaVM*>(host));
        const auto env = thread.environment();

        if (env == nullptr) {
            return fail(POLYGLUE_NOT_READY, identity, "The JVM could not attach this thread to create " + name, details);
        }

        env->CallStaticVoidMethod(type, create);
        const auto error = env->ExceptionOccurred();

        if (error == nullptr) {
            return POLYGLUE_OK;
        }

        env->ExceptionClear();
        const auto message = "Creating " + name + " for " + identity + " failed: " + describe(env, error);
        env->DeleteLocalRef(error);
        return fail(POLYGLUE_PROVIDER_FAILED, identity, message, details);
    } catch (const std::bad_alloc&) {
        return POLYGLUE_RESOURCE_EXHAUSTED;
    }
}

polyglue_status Creators::fail(polyglue_status status, const std::string& identity, const std::string& message, polyglue_error_details** details) noexcept {
    const polyglue_bytes_view operation{reinterpret_cast<const std::uint8_t*>(identity.data()), identity.size()};
    const polyglue_bytes_view phase{reinterpret_cast<const std::uint8_t*>("create"), 6};
    const polyglue_bytes_view text{reinterpret_cast<const std::uint8_t*>(message.data()), message.size()};
    polyglue_error_details_create(status, operation, phase, text, details);
    return status;
}

// The text of a Java exception is its toString, which names its class and message.
std::string Creators::describe(JNIEnv* env, jthrowable error) {
    const auto type = env->GetObjectClass(error);
    const auto method = type == nullptr ? nullptr : env->GetMethodID(type, "toString", "()Ljava/lang/String;");
    const auto text = method == nullptr ? nullptr : static_cast<jstring>(env->CallObjectMethod(error, method));

    if (text == nullptr || env->ExceptionCheck()) {
        env->ExceptionClear();
        return "an exception without a description";
    }

    const auto chars = env->GetStringUTFChars(text, nullptr);
    std::string description = chars == nullptr ? "an exception without a description" : chars;

    if (chars != nullptr) {
        env->ReleaseStringUTFChars(text, chars);
    }

    env->DeleteLocalRef(text);
    return description;
}

std::mutex& Creators::mutex() noexcept {
    static std::mutex stored;
    return stored;
}

std::vector<Creators::Entry>& Creators::entries() noexcept {
    static std::vector<Entry> stored;
    return stored;
}

}  // namespace polyglue::jni
