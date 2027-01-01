#ifndef POLYGLUE_SERVICE_DECLARATIONS_HPP
#define POLYGLUE_SERVICE_DECLARATIONS_HPP

#include <polyglue/error-details.h>
#include <polyglue/service.h>

#include <condition_variable>
#include <cstdint>
#include <exception>
#include <mutex>
#include <polyglue/status.hpp>
#include <string>
#include <thread>
#include <unordered_map>
#include <vector>

#include "service-key.hpp"

namespace polyglue {

// The implementations the IDL names, declared by the generated bridge while the app binary loads. The table lives outside the process runtime, so a declaration never creates it.
// Each service is created at most once per process: on the first call through its empty slot, by the creator its language bound, outside every lock.
class ServiceDeclarations {
   public:
    static ServiceDeclarations& instance();

    Status declare(const ServiceKey& key, std::uint32_t language, std::string implementation, abi::ServiceFunction function, abi::ServiceDispatch dispatch);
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
        // Moves the creation to the thread the implementation must be created on. Null creates it on the calling thread.
        abi::ServiceDispatch dispatch = nullptr;
    };

    struct Service {
        ServiceKey key;
        std::vector<Declaration> declarations;
        Phase phase = Phase::notStarted;
        // Bridge built from another contract declared this service, so its first call reports the mismatch instead of creating anything.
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

    // One creation that moves to the thread its declaration names. No exception crosses the dispatch, so it carries the exception back.
    struct Dispatched {
        ServiceDeclarations& declarations;
        const ServiceKey& key;
        bool& created;
        std::string& message;
        Status status = Status::InternalError;
        std::exception_ptr failure{};

        static void POLYGLUE_CALL run(void* data) noexcept;
    };

    struct Creator {
        void* host = nullptr;
        abi::ServiceCreator create = nullptr;
    };

    // The implementations this process can create, which are the ones of the languages whose host runs. The IDL can name one for each app that uses it.
    std::vector<Declaration> available(const Service& service) const;

    // The dispatch of a service that waits for its first call, or null when the calling thread goes on by itself.
    abi::ServiceDispatch pendingDispatch(const std::string& identity);
    Status createHere(const ServiceKey& key, bool& created, std::string& message);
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
