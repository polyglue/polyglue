#pragma once

#import <Foundation/Foundation.h>

#include <polyglue/failure.hpp>
#include <polyglue/runtime-error.hpp>
#include <polyglue/status.hpp>
#include <string_view>

namespace polyglue::objc {

// Turns the errors of the runtime into NSError and back.
class Failures {
   public:
    Failures() = delete;

    static NSError* error(const RuntimeError& failure);

    // What an implementation reported. An error of PolyGlue keeps its status, its operation and its phase.
    static RuntimeError provider(NSError* error, std::string_view operation);

    // What the handler of an exception is handling, which can be an exception of Objective-C.
    static RuntimeError current(std::string_view operation, std::string_view phase) noexcept;

    [[noreturn]] static void refuse(std::string_view message);

    // Refuses a call of a method that needs a newer system than the running one.
    [[noreturn]] static void unavailable();

    // Runs a call for Objective-C and reports its failure. A success clears the error of an earlier call.
    template <typename Call>
    static BOOL run(std::string_view operation, NSError * __autoreleasing * error, const Call& call) noexcept {
        try {
            call();

            if (error != nullptr) {
                *error = nil;
            }

            return YES;
        } catch (...) {
            return report(current(operation, "call"), error);
        }
    }

    // Converts what an implementation gave. A value that is not valid is its fault, and not the one of the caller that waits for it.
    template <typename Conversion>
    static auto result(const Conversion& conversion) {
        try {
            return conversion();
        } catch (const RuntimeError& failure) {
            if (failure.status() != Status::InvalidArgument) {
                throw;
            }

            throw detail::Failure::make(Status::InvalidDescriptor, "", "provider", failure.details().empty() ? "The value is not valid for its type" : failure.what());
        }
    }

   private:
    static BOOL report(const RuntimeError& failure, NSError * __autoreleasing * error) noexcept;
    static Status status(NSError* error);
};

}  // namespace polyglue::objc
