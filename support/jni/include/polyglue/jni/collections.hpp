#ifndef POLYGLUE_JNI_COLLECTIONS_HPP
#define POLYGLUE_JNI_COLLECTIONS_HPP

#include <jni.h>

#include <cstddef>
#include <polyglue/jni/environment.hpp>
#include <polyglue/jni/local.hpp>

namespace polyglue::jni {

// Reads and builds the collections of the JVM.
class Collections {
   public:
    Collections() = delete;

    // The elements of any list or set, or the entries of a map.
    static Local<jobjectArray> elements(const Environment& env, jobject collection);
    static Local<jobjectArray> entries(const Environment& env, jobject map);

    template <typename Read>
    static void each(const Environment& env, const Local<jobjectArray>& elements, Read read) {
        const auto count = env->GetArrayLength(elements.get());

        for (jsize index = 0; index < count; ++index) {
            const auto element = env.own(env->GetObjectArrayElement(elements.get(), index));
            read(element.get());
        }
    }

    static Local<jobject> key(const Environment& env, jobject entry);
    static Local<jobject> value(const Environment& env, jobject entry);

    static Local<jobject> list(const Environment& env, std::size_t size);
    static Local<jobject> set(const Environment& env, std::size_t size);
    static Local<jobject> map(const Environment& env, std::size_t size);
    static void add(const Environment& env, jobject collection, jobject element);
    static void put(const Environment& env, jobject map, jobject key, jobject value);
};

}  // namespace polyglue::jni

#endif
