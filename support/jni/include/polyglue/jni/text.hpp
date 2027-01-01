#ifndef POLYGLUE_JNI_TEXT_HPP
#define POLYGLUE_JNI_TEXT_HPP

#include <jni.h>

#include <polyglue/jni/environment.hpp>
#include <polyglue/jni/local.hpp>
#include <string>
#include <string_view>

namespace polyglue::jni {

// Converts text between the UTF-16 of the JVM and the UTF-8 of C++. The text functions of JNI use another encoding, which differs for a zero and for characters outside the first plane.
class Text {
   public:
    Text() = delete;

    // Fails for half of a surrogate pair, which is not text.
    static std::string read(Environment& env, jstring text);

    // Takes text that is valid UTF-8.
    static Local<jstring> write(const Environment& env, std::string_view text);
};

}  // namespace polyglue::jni

#endif
