#ifndef POLYGLUE_JNI_DATA_HPP
#define POLYGLUE_JNI_DATA_HPP

#include <jni.h>

#include <memory>
#include <polyglue/data-ref-abi.hpp>
#include <polyglue/jni/environment.hpp>
#include <polyglue/jni/handle.hpp>
#include <polyglue/jni/local.hpp>

namespace polyglue::jni {

// The native part of a PolyGlueData.
class Data {
   public:
    using Reference = Handle<detail::DataOwner>;

    Data() = delete;

    static abi::Token token(const Environment& env, jobject data);

    // A new PolyGlueData with its own reference to the same bytes.
    static Local<jobject> wrap(const Environment& env, abi::Token data);
    static Local<jobject> adopt(const Environment& env, detail::DataOwner owner);

    // A PolyGlueData for a ticket that ends with the call that lends it.
    static Local<jobject> borrow(const Environment& env, abi::Token data);

   private:
    static Local<jobject> create(const Environment& env, std::unique_ptr<Native> data);
};

}  // namespace polyglue::jni

#endif
