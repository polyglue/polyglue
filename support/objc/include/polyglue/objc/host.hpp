#pragma once

#import <Foundation/Foundation.h>

#include <polyglue/objc/host-calls.hpp>

namespace polyglue::objc {

// The base of the generated class that stands for an object of Objective-C that implements an interface. It declares nothing but its constructor, because a name of its own would hide a method of the IDL.
template <typename T>
class Host : public T, public HostCalls {
   public:
    explicit Host(id object) noexcept : HostCalls(object) {}
};

}  // namespace polyglue::objc
