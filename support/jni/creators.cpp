#include <cstdint>
#include <new>
#include <polyglue/jni-creators.hpp>
#include <polyglue/jni-thread.hpp>
#include <string_view>

namespace polyglue::jni {

// A declaration that cannot be recorded leaves the service without a declared implementation, so its first call fails with MissingService instead of creating something else.
Creators::Declaration::Declaration(abi::ServiceKey key, std::uint32_t language, const char* implementation, const char* binding) noexcept {
    const std::string_view name(implementation);

    if (polyglue_service_declare(key, language, {reinterpret_cast<const std::uint8_t*>(name.data()), name.size()}, nullptr) != Status::Ok) {
        return;
    }

    try {
        const std::lock_guard lock(mutex());
        entries().push_back(Entry{std::string(reinterpret_cast<const char*>(key.identity.data), static_cast<std::size_t>(key.identity.size)), std::string(name), binding, language, key, nullptr, nullptr});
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
            const auto type = method == nullptr ? nullptr : env->NewWeakGlobalRef(local);
            env->ExceptionClear();
            env->DeleteLocalRef(local);

            // The app binary loads again after the JVM unloaded the class loader it served. Its classes and what they created are gone, so the first call creates the service again.
            if (type != nullptr) {
                if (entry.type != nullptr) {
                    env->DeleteWeakGlobalRef(entry.type);
                    (void)polyglue_service_reset_creation(entry.key, nullptr);
                }

                entry.type = type;
                entry.create = method;
            }
        }
    }

    if (polyglue_service_bind_creator(abi::serviceLanguageKotlin, vm, createImplementation, nullptr) != Status::Ok || polyglue_service_bind_creator(abi::serviceLanguageJava, vm, createImplementation, nullptr) != Status::Ok) {
        return JNI_ERR;
    }

    return JNI_VERSION_1_6;
}

abi::Status POLYGLUE_CALL Creators::createImplementation(void* host, abi::ServiceKey key, abi::BytesView implementation, abi::ErrorDetails** details) {
    try {
        const std::string identity(reinterpret_cast<const char*>(key.identity.data), static_cast<std::size_t>(key.identity.size));
        const std::string name(reinterpret_cast<const char*>(implementation.data), static_cast<std::size_t>(implementation.size));
        // A thread without a JVM is attached for the creation and detached afterwards.
        const Thread thread(static_cast<JavaVM*>(host));
        const auto env = thread.environment();

        if (env == nullptr) {
            return fail(Status::NotReady, identity, "The JVM could not attach this thread to create " + name, details);
        }

        jclass type = nullptr;
        jmethodID create = nullptr;

        {
            const std::lock_guard lock(mutex());

            for (const auto& entry : entries()) {
                if (entry.type != nullptr && entry.identity == identity && entry.implementation == name) {
                    type = static_cast<jclass>(env->NewLocalRef(entry.type));
                    create = entry.create;
                }
            }
        }

        if (type == nullptr) {
            return fail(Status::MissingService, identity, "The class " + name + " named for " + identity + " is not in the app, its binding was not found when the app binary loaded, or the JVM unloaded it", details);
        }

        env->CallStaticVoidMethod(type, create);
        env->DeleteLocalRef(type);
        const auto error = env->ExceptionOccurred();

        if (error == nullptr) {
            return Status::Ok;
        }

        env->ExceptionClear();
        const auto message = "Creating " + name + " for " + identity + " failed: " + describe(env, error);
        env->DeleteLocalRef(error);
        return fail(Status::ProviderFailed, identity, message, details);
    } catch (const std::bad_alloc&) {
        return Status::ResourceExhausted;
    }
}

Status Creators::fail(Status status, const std::string& identity, const std::string& message, abi::ErrorDetails** details) noexcept {
    const abi::BytesView operation{reinterpret_cast<const std::uint8_t*>(identity.data()), identity.size()};
    const abi::BytesView phase{reinterpret_cast<const std::uint8_t*>("create"), 6};
    const abi::BytesView text{reinterpret_cast<const std::uint8_t*>(message.data()), message.size()};
    polyglue_error_details_create(status, operation, phase, text, details);
    return status;
}

// The text of a Java exception is its toString, which names its class and message. JNI reads a string as modified UTF-8, which is not the text of the ABI, so Java encodes it.
std::string Creators::describe(JNIEnv* env, jthrowable error) {
    const std::string missing = "an exception without a description";
    const auto text = static_cast<jstring>(callObject(env, error, "toString", "()Ljava/lang/String;", nullptr));
    const auto charset = text == nullptr ? nullptr : env->NewStringUTF("UTF-8");
    const auto encoded = charset == nullptr ? nullptr : static_cast<jbyteArray>(callObject(env, text, "getBytes", "(Ljava/lang/String;)[B", charset));

    if (encoded == nullptr) {
        env->ExceptionClear();
        return missing;
    }

    std::string description(static_cast<std::size_t>(env->GetArrayLength(encoded)), '\0');
    env->GetByteArrayRegion(encoded, 0, static_cast<jsize>(description.size()), reinterpret_cast<jbyte*>(description.data()));
    env->DeleteLocalRef(encoded);
    env->DeleteLocalRef(charset);
    env->DeleteLocalRef(text);
    return description;
}

// Calls a method that returns an object. A failure of the method gives null.
jobject Creators::callObject(JNIEnv* env, jobject target, const char* name, const char* signature, jstring argument) noexcept {
    const auto type = env->GetObjectClass(target);
    const auto method = env->GetMethodID(type, name, signature);
    const auto result = method == nullptr ? nullptr : env->CallObjectMethod(target, method, argument);
    env->DeleteLocalRef(type);

    if (env->ExceptionCheck()) {
        env->ExceptionClear();
        return nullptr;
    }

    return result;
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
