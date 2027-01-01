#ifndef POLYGLUE_JNI_REFERENCE_HPP
#define POLYGLUE_JNI_REFERENCE_HPP

#include <polyglue/jni/binding.hpp>
#include <polyglue/jni/handle.hpp>
#include <polyglue/owner.hpp>
#include <utility>

namespace polyglue::jni {

// A ticket that names an object of an interface: the owner behind a generated proxy, or the ticket of a weak reference.
template <typename Owner>
class Reference final : public Handle<Owner> {
   public:
    Reference(Owner owner, const Binding& binding) noexcept : Handle<Owner>(std::move(owner)), storedBinding(binding) {}

    const Binding& binding() const noexcept { return storedBinding; }

   private:
    const Binding& storedBinding;
};

}  // namespace polyglue::jni

#endif
