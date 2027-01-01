#ifndef POLYGLUE_JNI_RESULT_CHECK_HPP
#define POLYGLUE_JNI_RESULT_CHECK_HPP

#include <polyglue/failure.hpp>
#include <polyglue/runtime-error.hpp>
#include <polyglue/status.hpp>

namespace polyglue::jni {

// Converts what an implementation gave. A value that is not valid is the fault of the implementation, and not of the caller that waits for it.
class ResultCheck {
   public:
    ResultCheck() = delete;

    template <typename Conversion>
    static auto run(Conversion conversion) {
        try {
            return conversion();
        } catch (const RuntimeError& error) {
            if (error.status() != Status::InvalidArgument) {
                throw;
            }

            throw detail::Failure::make(Status::InvalidDescriptor, "", "provider", error.details().empty() ? "The value is not valid for its type" : error.what());
        }
    }
};

}  // namespace polyglue::jni

#endif
