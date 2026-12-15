#pragma once

#import <Foundation/Foundation.h>
#import <polyglue/objc-inherited.h>
#import <polyglue/objc-provider-private.h>

NS_ASSUME_NONNULL_BEGIN

// The service class of a derived generated protocol lends an object as that protocol, so a base module can bind it without naming the protocol.
@protocol PolyGlueObjcLending <NSObject>
+ (nullable PolyGlueObjcProvider *)polyglueLend:(id)value error:(NSError *_Nullable *_Nullable)error;
@end

namespace polyglue {

// Finds the most derived generated protocol below a base protocol that an object implements, including one that a module importing the base declares.
class ObjcInheritance {
   public:
    // Lends the object as its most derived protocol below the base and leaves the provider nil when it implements none. It returns NO only when lending fails.
    static BOOL lend(id value, Protocol *base, PolyGlueObjcProvider *_Nullable __strong *_Nonnull provider, NSError *_Nullable *_Nullable error);

   private:
    static void collect(Protocol *candidate, Protocol *base, Protocol *_Nullable __strong &chosen);
    static BOOL marked(Protocol *candidate);
};

}  // namespace polyglue

NS_ASSUME_NONNULL_END
