#ifndef POLYGLUE_WASM_CREATION_HPP
#define POLYGLUE_WASM_CREATION_HPP

#include <polyglue/error-details.h>
#include <polyglue/service.h>

#include <cstdint>
#include <cstring>

namespace polyglue::wasm {

// Creates the JavaScript or Dart Web implementation the IDL names, the first time a call reaches its empty service slot. The generated JavaScript of each module declares the creator of each of its services when the app imports the module.
class Creation {
   public:
    // One generated declaration, constructed while the app binary loads. A declaration that cannot be recorded leaves its service without one, so its first call fails with MissingService.
    class Declaration {
       public:
        Declaration(abi::ServiceKey key, std::uint32_t language, const char* implementation) noexcept;
    };

    static Status bind() noexcept;

   private:
    static abi::Status POLYGLUE_CALL createJavaScript(void* host, abi::ServiceKey key, abi::BytesView implementation, abi::ErrorDetails** details);

    static abi::Status POLYGLUE_CALL createDart(void* host, abi::ServiceKey key, abi::BytesView implementation, abi::ErrorDetails** details);
};

}  // namespace polyglue::wasm

#endif
