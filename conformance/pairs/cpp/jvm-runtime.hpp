#ifndef CONFORMANCE_PAIRS_JVM_RUNTIME_HPP
#define CONFORMANCE_PAIRS_JVM_RUNTIME_HPP

#include <jni.h>

#include <array>
#include <filesystem>
#include <stdexcept>
#include <string>

#include "host-library.hpp"

namespace conformance::pairs {

// Runs the JVM inside the process of the other hosts, with CheckJNI. The build names the library of the JDK, the folder of the jars and the folder of the app binary, so Java opens the binary that is already in the process.
class JvmRuntime {
   public:
    // Calls one action of Java or Kotlin with the name of a host and returns whether it is done. The first call starts the JVM on this thread, which every later call uses too. Java prints a failure.
    static bool run(const std::string& host, const std::string& action, const std::string& other) {
        static JNIEnv* const environment = start();
        require(environment->PushLocalFrame(8) == JNI_OK, "reserve its references");
        const auto type = environment->FindClass("conformance/pairs/kotlin/JvmHost");
        const auto method = type == nullptr ? nullptr : environment->GetStaticMethodID(type, "run", "(Ljava/lang/String;Ljava/lang/String;Ljava/lang/String;)Z");
        const bool done = method != nullptr && environment->CallStaticBooleanMethod(type, method, environment->NewStringUTF(host.c_str()), environment->NewStringUTF(action.c_str()), environment->NewStringUTF(other.c_str())) == JNI_TRUE;
        const bool failed = environment->ExceptionCheck() == JNI_TRUE;

        if (failed) {
            environment->ExceptionDescribe();
        }

        environment->PopLocalFrame(nullptr);
        require(!failed, "run " + action + " of " + host + " with " + other);
        return done;
    }

   private:
    using Create = jint(JNICALL*)(JavaVM**, void**, void*);

    static JNIEnv* start() {
        const HostLibrary library(PAIRS_JVM);
        std::string classes = "-Djava.class.path=" + jars();
        std::string folder = std::string("-Djava.library.path=") + PAIRS_FOLDER;
        // The time zone is fourteen hours ahead of UTC, so a date that passes through a local time would change.
        std::string zone = "-Duser.timezone=Pacific/Kiritimati";
        std::string check = "-Xcheck:jni";
        std::array<JavaVMOption, 4> options{{{classes.data(), nullptr}, {folder.data(), nullptr}, {zone.data(), nullptr}, {check.data(), nullptr}}};
        JavaVMInitArgs arguments{JNI_VERSION_10, static_cast<jint>(options.size()), options.data(), JNI_FALSE};
        JavaVM* machine = nullptr;
        void* environment = nullptr;
        require(library.find<Create>("JNI_CreateJavaVM")(&machine, &environment, &arguments) == JNI_OK, "start");
        return static_cast<JNIEnv*>(environment);
    }

    static std::string jars() {
#ifdef _WIN32
        constexpr char separator = ';';
#else
        constexpr char separator = ':';
#endif
        std::string path;

        for (const auto& entry : std::filesystem::directory_iterator(PAIRS_JAR_FOLDER)) {
            path += (path.empty() ? "" : std::string(1, separator)) + entry.path().string();
        }

        return path;
    }

    static void require(bool condition, const std::string& action) {
        if (!condition) {
            throw std::runtime_error("The JVM could not " + action);
        }
    }
};

}  // namespace conformance::pairs

#endif
