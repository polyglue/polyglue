#ifndef POLYGLUE_JNI_ERROR_TYPE_HPP
#define POLYGLUE_JNI_ERROR_TYPE_HPP

#include <polyglue/jni/class-lookup.hpp>
#include <polyglue/jni/environment.hpp>
#include <polyglue/jni/member-lookup.hpp>
#include <string>

namespace polyglue::jni {

// The members of PolyGlueRuntimeError that native code uses.
struct ErrorType {
    const ClassLookup type{"polyglue/support/PolyGlueRuntimeError"};
    // clang-format off
    const StaticMethodLookup of{type, "of", [](const Environment&) { return std::string("(Ljava/lang/Throwable;)Lpolyglue/support/PolyGlueRuntimeError;"); }};
    const StaticMethodLookup make{type, "make", [](const Environment&) { return std::string("(ILjava/lang/String;Ljava/lang/String;Ljava/lang/String;)Lpolyglue/support/PolyGlueRuntimeError;"); }};
    const MethodLookup code{type, "code", [](const Environment&) { return std::string("()I"); }};
    const MethodLookup operation{type, "operation", textSignature};
    const MethodLookup phase{type, "phase", textSignature};
    const MethodLookup message{type, "getMessage", textSignature};
    // clang-format on

    static std::string textSignature(const Environment&) { return "()Ljava/lang/String;"; }

    static const ErrorType& get() {
        static const ErrorType stored;
        return stored;
    }
};

}  // namespace polyglue::jni

#endif
