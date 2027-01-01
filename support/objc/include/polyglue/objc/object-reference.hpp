#pragma once

#import <Foundation/Foundation.h>

#include <polyglue/objc/binding.hpp>
#include <polyglue/owner.hpp>
#include <utility>

// An object of another language, which a generated class stands for.
@protocol PolyGlueObject <NSObject>
- (instancetype)initWithOwner:(polyglue::detail::Owner&&)owner binding:(const polyglue::objc::Binding&)binding;
- (polyglue::abi::Token)token;
- (const polyglue::objc::Binding&)binding;
@end

namespace polyglue::objc {

// The native part of such an object, which lives as long as the object.
class ObjectReference {
   public:
    ObjectReference() = default;
    ObjectReference(detail::Owner&& owner, const Binding& binding) noexcept : storedOwner(std::move(owner)), storedBinding(&binding) {}

    abi::Token token() const noexcept { return storedOwner.token(); }
    const Binding& binding() const noexcept { return *storedBinding; }

   private:
    detail::Owner storedOwner;
    const Binding* storedBinding = nullptr;
};

}  // namespace polyglue::objc

// clang-format off
// The methods of the protocol in a class with the variable storedReference. A macro, because Objective-C cannot add an instance variable to a class through a template.
#define POLYGLUE_OBJC_OBJECT \
    - (instancetype)initWithOwner:(polyglue::detail::Owner &&)owner binding:(const polyglue::objc::Binding &)binding { \
        self = [super init]; \
        if (self != nil) { \
            storedReference = polyglue::objc::ObjectReference(std::move(owner), binding); \
        } \
        return self; \
    } \
    - (polyglue::abi::Token)token { return storedReference.token(); } \
    - (const polyglue::objc::Binding &)binding { return storedReference.binding(); }
// clang-format on
