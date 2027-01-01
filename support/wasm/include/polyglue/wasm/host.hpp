#ifndef POLYGLUE_WASM_HOST_HPP
#define POLYGLUE_WASM_HOST_HPP

#include <polyglue/error-details.h>
#include <polyglue/service.h>
#include <polyglue/wire.h>

#include <cstdint>
#include <polyglue/host-attachment.hpp>
#include <polyglue/status.hpp>

namespace polyglue::wasm {

// One program of the page, which is its JavaScript or a program of Dart Web. Each has its own attachment and its own objects, and stays as long as the page. The address of its functions, which native code keeps with each object, tells the objects of this program from the ones of another.
class Host final : public abi::WireHost {
   public:
    Host() noexcept : abi::WireHost{Host::callObject, Host::dropObject} {}
    Host(const Host&) = delete;
    Host& operator=(const Host&) = delete;

    detail::HostAttachment& attachment() noexcept { return storedAttachment; }

    // Creates the class the IDL names for a service, the first time a call reaches its empty slot.
    static abi::Status POLYGLUE_CALL create(void* host, abi::ServiceKey key, abi::BytesView implementation, abi::ErrorDetails** details) noexcept;

   private:
    static abi::Status POLYGLUE_CALL callObject(abi::WireRequest* request) noexcept;
    static void POLYGLUE_CALL dropObject(void* object) noexcept;

    // Every call of the instance runs on the one thread of the page.
    static std::uint8_t POLYGLUE_CALL isCurrent(void*) noexcept { return 1; }

    detail::HostAttachment storedAttachment{isCurrent};
};

}  // namespace polyglue::wasm

#endif
