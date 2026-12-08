#ifndef SERVICES_SERVICES_CORE_HPP
#define SERVICES_SERVICES_CORE_HPP

#include <polyglue/abi.h>

#include <string>

namespace services::example {

// The C++ core sets its own services at startup and uses the services other layers set.
class ServicesCore {
   public:
    static polyglue::Status start();
    static polyglue::Status playMedia(const std::string& url);
};

}  // namespace services::example

#endif
