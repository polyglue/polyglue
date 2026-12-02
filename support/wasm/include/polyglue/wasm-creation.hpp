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
        Declaration(polyglue_service_key key, std::uint32_t language, const char* implementation) noexcept;
    };

    static polyglue_status bind() noexcept;

   private:
    static polyglue_status POLYGLUE_CALL createJavaScript(void* host, polyglue_service_key key, polyglue_bytes_view implementation, polyglue_error_details** details);

    static polyglue_status POLYGLUE_CALL createDart(void* host, polyglue_service_key key, polyglue_bytes_view implementation, polyglue_error_details** details);
};

}  // namespace polyglue::wasm

#endif
