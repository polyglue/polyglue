#ifndef SERVICES_SERVICES_HOST_HPP
#define SERVICES_SERVICES_HOST_HPP

#include <polyglue/abi.h>

#include <optional>
#include <polyglue/default-context.hpp>
#include <polyglue/service-registration.hpp>
#include <string>

namespace services::example {

// The C++ layer owns the runtime: it opens the context, makes it the default and registers its own services.
class ServicesHost {
   public:
    static ServicesHost& instance();

    polyglue_status start();
    polyglue_status playMedia(const std::string& url);
    polyglue_status stop();

   private:
    polyglue_token context{};
    std::optional<polyglue::DefaultContext> selection;
    std::optional<polyglue::ServiceRegistration> translator;
};

}  // namespace services::example

#endif
