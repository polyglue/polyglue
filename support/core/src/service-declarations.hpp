#ifndef POLYGLUE_SERVICE_DECLARATIONS_HPP
#define POLYGLUE_SERVICE_DECLARATIONS_HPP

#include <polyglue/error-details.h>
#include <polyglue/service.h>

#include <condition_variable>
#include <cstdint>
#include <mutex>
#include <polyglue/status.hpp>
#include <string>
#include <thread>
#include <unordered_map>
#include <vector>

#include "service-key.hpp"

namespace polyglue {

// The implementations the IDL names, declared by the generated glue while the app binary loads. The table lives outside the process runtime, so a declaration never creates it.
// Each service is created at most once per process: on the first call through its empty slot, by the creator its language bound, outside every lock.
class ServiceDeclarations {
   public:
    static ServiceDeclarations& instance();

    Status declare(const ServiceKey& key, std::uint32_t language, std::string implementation, abi::ServiceFunction function);
    Status bind(std::uint32_t language, void* host, abi::ServiceCreator create);

    // Runs the creator of a declared service whose slot is empty. Created reports whether a creator ran and returned Ok, so the caller can check that it filled the slot. A failure fills message with what happened and what to do.
    Status create(const ServiceKey& key, bool& created, std::string& message);

    // The implementation declared for a service, for the message of a creator that returned without setting it.
    std::string implementation(const std::string& identity);

    // Lets the next call through the empty slot create the service again, after the host that created it left. A creation still running is reported as InvalidState.
    Status reset(const ServiceKey& key);

    // A set before the first call through the slot settles the service, so the application's own implementation is never replaced.
    void settle(const std::string& identity);

   private:
    enum class Phase { notStarted,
                       running,
                       done };

    struct Declaration {
        std::uint32_t language = 0;
        std::string implementation;
        // A creator linked into the app binary, which replaces the creator a host binds for the language.
        abi::ServiceFunction function = nullptr;
    };

    struct Service {
        ServiceKey key;
        std::vector<Declaration> declarations;
        Phase phase = Phase::notStarted;
        // Glue built from another contract declared this service, so its first call reports the mismatch instead of creating anything.
        bool incompatible = false;
        std::thread::id creator;
        // Why the one creation failed, repeated to every later call that finds the slot empty.
        std::string failure;
    };

    // One running creation. Its end settles the service and wakes the callers that wait for it on every path, without an allocation.
    struct Creation {
        ServiceDeclarations& declarations;
        Service& service;
        Status reported = Status::InternalError;
        abi::ErrorDetails* details = nullptr;
        std::string failure{};

        ~Creation();
    };

    struct Creator {
        void* host = nullptr;
        abi::ServiceCreator create = nullptr;
    };

    static bool knownLanguage(std::uint32_t language) noexcept;
    static std::string languageName(std::uint32_t language);
    static std::string unboundAdvice(std::uint32_t language);
    static std::string describe(const std::string& identity, const Declaration& declaration);

    std::mutex storedMutex;
    std::condition_variable storedSettled;
    std::unordered_map<std::string, Service> services;
    std::unordered_map<std::uint32_t, Creator> creators;
};

}  // namespace polyglue

#endif
