#ifndef POLYGLUE_BRIDGE_DECLARATION_HPP
#define POLYGLUE_BRIDGE_DECLARATION_HPP

#include <polyglue/service.h>

#include <cstdint>
#include <polyglue/object.hpp>
#include <string_view>

namespace polyglue::bridge {

// Names the class of a language that implements an interface, while the program loads. The first call through the empty service slot creates it, on the host of that language. A declaration that cannot be recorded leaves its service without one, so its first call fails with MissingService.
template <typename T>
class Declaration {
   public:
    Declaration(std::uint32_t language, std::string_view implementation) noexcept {
        (void)polyglue_service_declare(detail::Object<T>::key(), language, {reinterpret_cast<const std::uint8_t*>(implementation.data()), implementation.size()}, nullptr);
    }
};

}  // namespace polyglue::bridge

#endif
