#pragma once

#import <Foundation/Foundation.h>
#include <polyglue/service.h>

NS_ASSUME_NONNULL_BEGIN

namespace polyglue {

// Creates the Objective-C class an interface names with @objc.implementation, the first time a call from any language finds its service slot empty.
class ObjcCreators {
   public:
    // Set publishes the new implementation in the slot of its interface and reports why it could not.
    typedef BOOL (^Set)(id implementation, NSError *_Nullable *_Nullable error);

    // The generated glue declares each named class while the app binary loads. A declaration that cannot be recorded leaves the service without one, so its first call fails with MissingService.
    static void declare(polyglue_service_key key, const char *implementation, polyglue_service_function create) noexcept;

    // Looks the class up at run time, so the class lives in the app and the generated module never names it.
    static polyglue_status create(polyglue_error_details *_Nullable *_Nullable details, const char *identity, const char *implementation, Protocol *protocol, Set set);

   private:
    static polyglue_status fail(polyglue_status status, const char *identity, NSString *message, polyglue_error_details *_Nullable *_Nullable details);
};

}  // namespace polyglue

NS_ASSUME_NONNULL_END
