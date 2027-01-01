#pragma once

#import <Foundation/Foundation.h>

#include <memory>
#include <polyglue/objc/attachment.hpp>
#include <polyglue/objc/binding.hpp>
#include <polyglue/objc/convert.hpp>
#include <polyglue/objc/weak-reference.hpp>
#include <polyglue/weak-ref-abi.hpp>

namespace polyglue::objc {

// Passes the objects of one interface to and from Objective-C.
template <typename T>
class InterfaceType : public Binding {
   public:
    // C++ calls an object of Objective-C through the runtime, and it gets the object behind a reference itself.
    virtual std::shared_ptr<T> read(id object) const = 0;

    // The object of Objective-C itself when it implements the interface, and a reference otherwise. The reference has the most derived interface of the object, so a cast reaches it.
    virtual id write(const std::shared_ptr<T>& object) const = 0;

   protected:
    ~InterfaceType() = default;
};

// The generated file of an interface sets its type while the app binary loads.
template <typename T>
struct Interface {
    static inline const InterfaceType<T>* type = nullptr;
};

template <typename T>
struct Convert<std::shared_ptr<T>> : ConvertObject<Convert<std::shared_ptr<T>>, id> {
    using Value = std::shared_ptr<T>;

    static Value read(id value, Limits&) { return Interface<T>::type->read(value); }
    static id write(const Value& value, Limits&) { return Interface<T>::type->write(value); }
};

template <typename T>
struct Convert<WeakRef<T>> : ConvertObject<Convert<WeakRef<T>>, PolyGlueWeakRef*> {
    using Value = WeakRef<T>;

    static Value read(id value, Limits&) {
        Values::require(value, [PolyGlueWeakRef class]);
        return detail::WeakRefAbi::retain<T>([static_cast<PolyGlueWeakRef*>(value) token]);
    }

    static PolyGlueWeakRef* write(const Value& value, Limits&) {
        auto weak = detail::WeakRefAbi::bind(value);
        Attachment::hold(weak.token());
        return [[PolyGlueWeakRef alloc] initWithWeak:std::move(weak) binding:*Interface<T>::type];
    }
};

}  // namespace polyglue::objc
