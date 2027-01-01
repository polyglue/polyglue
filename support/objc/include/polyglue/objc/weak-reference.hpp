#pragma once

#import <polyglue/objc/weak-ref.h>

#include <polyglue/objc/binding.hpp>
#include <polyglue/owner.hpp>

// The native part of a weak reference.
@interface PolyGlueWeakRef ()
- (instancetype)initWithWeak:(polyglue::detail::WeakOwner&&)weak binding:(const polyglue::objc::Binding&)binding;
- (polyglue::abi::Token)token;
@end
