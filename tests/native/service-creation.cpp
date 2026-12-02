#include <polyglue/abi.h>
#include <polyglue/error-details.h>
#include <polyglue/service.h>

#include <atomic>
#include <chrono>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <source_location>
#include <string>
#include <thread>
#include <vector>

namespace polyglue::tests {

// A service the IDL names an implementation for is created once, by the first call through its empty slot, outside every lock. A set first, a get or a contains never create it, and a cleared or failed service is never created again. Every failure tells the caller what happened and what to do.
class ServiceCreation {
   public:
    struct Table {
        polyglue_abi_header header;
    };

    void run() {
        check(polyglue_service_bind_creator(POLYGLUE_SERVICE_LANGUAGE_KOTLIN, this, create) == POLYGLUE_OK);
        check(polyglue_runtime_context(&context) == POLYGLUE_OK);
        rejectsMalformedDeclarations();
        createsOnceForConcurrentCallers();
        reportsReentrantCreation();
        keepsAnImplementationSetFirst();
        neverRecreatesAClearedService();
        reportsAFailedCreatorOnce();
        reportsAnEmptySlotAfterCreation();
        waitsForABoundCreator();
        rejectsTwoDeclaringLanguages();
        createsThroughALinkedFunction();
        createsAgainAfterAReset();
        retriesACreatorThatWasNotReady();
    }

   private:
    static constexpr auto concurrent = "creation.Concurrent";
    static constexpr auto reentrant = "creation.Reentrant";
    static constexpr auto presetName = "creation.Preset";
    static constexpr auto cleared = "creation.Cleared";
    static constexpr auto failing = "creation.Failing";
    static constexpr auto empty = "creation.Empty";
    static constexpr auto unbound = "creation.Unbound";
    static constexpr auto conflicting = "creation.Conflicting";
    static constexpr auto silent = "creation.Silent";
    static constexpr auto linked = "creation.Linked";
    static constexpr auto recreated = "creation.Recreated";
    static constexpr auto waiting = "creation.Waiting";

    static void check(bool condition, std::source_location location = std::source_location::current()) {
        if (!condition) {
            std::fprintf(stderr, "service-creation failed at line %u\n", static_cast<unsigned>(location.line()));
            std::abort();
        }
    }

    static polyglue_service_key key(const char* identity) {
        return {{reinterpret_cast<const std::uint8_t*>(identity), std::strlen(identity)}, {{7}}, sizeof(Table)};
    }

    static polyglue_bytes_view text(const char* value) {
        return {reinterpret_cast<const std::uint8_t*>(value), std::strlen(value)};
    }

    static polyglue_status POLYGLUE_CALL create(void* host, polyglue_service_key key, polyglue_bytes_view implementation, polyglue_error_details** details) {
        auto& test = *static_cast<ServiceCreation*>(host);
        const std::string identity(reinterpret_cast<const char*>(key.identity.data), key.identity.size);
        check(std::string(reinterpret_cast<const char*>(implementation.data), implementation.size) == "app.Implementation");
        return test.created(identity, details);
    }

    static void POLYGLUE_CALL destroy(void*) {}

    // A creator linked into the binary, as Swift and Objective-C generate, reaches its service without a host.
    static polyglue_status POLYGLUE_CALL createLinked(polyglue_error_details** details) {
        return active->created(linked, details);
    }

    static polyglue_status POLYGLUE_CALL createOther(polyglue_error_details**) {
        return POLYGLUE_INTERNAL_ERROR;
    }

    polyglue_status created(const std::string& identity, polyglue_error_details** details) {
        creations.fetch_add(1);

        if (identity == concurrent) {
            // Holding the creation open lets every other caller reach the wait.
            std::this_thread::sleep_for(std::chrono::milliseconds(50));
        }

        if (identity == reentrant) {
            polyglue_token reference{};
            polyglue_provider_call call{};
            check(polyglue_service_get(key(reentrant), &reference) == POLYGLUE_OK);
            polyglue_error_details* inner = nullptr;
            check(polyglue_provider_enter(reference, {{7}}, sizeof(Table), &call, &inner) == POLYGLUE_REENTRANT_WAIT);
            check(message(inner, reentrant).find("called creation.Reentrant again before the creation finished. Do not call a service from the constructor") != std::string::npos);
            check(polyglue_provider_release(reference) == POLYGLUE_OK);
        }

        if (identity == failing) {
            check(polyglue_error_details_create(POLYGLUE_PROVIDER_FAILED, text(failing), text("create"), text("Creating app.Implementation failed: the kennel has no door"), details) == POLYGLUE_OK);
            return POLYGLUE_PROVIDER_FAILED;
        }

        if (identity == silent) {
            return POLYGLUE_PROVIDER_FAILED;
        }

        if (identity == waiting && !waitingReady) {
            check(polyglue_error_details_create(POLYGLUE_NOT_READY, text(waiting), text("create"), text("The module that declares app.Implementation was not imported yet"), details) == POLYGLUE_OK);
            return POLYGLUE_NOT_READY;
        }

        if (identity == empty) {
            return POLYGLUE_OK;
        }

        return set(identity.c_str());
    }

    polyglue_status set(const char* identity) {
        const polyglue_provider_descriptor descriptor = {{POLYGLUE_ABI_VERSION, sizeof(polyglue_provider_descriptor)}, {{7}}, &table.header, nullptr, destroy, 0, nullptr};
        polyglue_token owner{};
        const auto status = polyglue_provider_create(context, &descriptor, &owner);

        if (status != POLYGLUE_OK) {
            return status;
        }

        const auto published = polyglue_service_set(key(identity), owner);
        check(polyglue_provider_release(owner) == POLYGLUE_OK);
        return published;
    }

    void declare(const char* identity, std::uint32_t language = POLYGLUE_SERVICE_LANGUAGE_KOTLIN) {
        check(polyglue_service_declare(key(identity), language, text("app.Implementation")) == POLYGLUE_OK);
    }

    polyglue_status call(const char* identity) {
        polyglue_error_details* details = nullptr;
        const auto status = call(identity, &details);
        polyglue_error_details_destroy(details);
        return status;
    }

    polyglue_status call(const char* identity, polyglue_error_details** details) {
        polyglue_token reference{};
        polyglue_provider_call call{};
        check(polyglue_service_get(key(identity), &reference) == POLYGLUE_OK);
        const auto status = polyglue_provider_enter(reference, {{7}}, sizeof(Table), &call, details);

        if (status == POLYGLUE_OK) {
            check(polyglue_provider_leave(call.pin) == POLYGLUE_OK);
        }

        check(polyglue_provider_release(reference) == POLYGLUE_OK);
        return status;
    }

    // The details of a failed creation name the service as the operation and creation as the phase, and the message says what happened.
    static std::string message(polyglue_error_details* details, const char* identity) {
        check(details != nullptr);
        const auto operation = polyglue_error_details_operation(details);
        const auto phase = polyglue_error_details_phase(details);
        const auto text = polyglue_error_details_message(details);
        check(std::string(reinterpret_cast<const char*>(operation.data), operation.size) == identity);
        check(std::string(reinterpret_cast<const char*>(phase.data), phase.size) == "create");
        std::string value(reinterpret_cast<const char*>(text.data), text.size);
        polyglue_error_details_destroy(details);
        return value;
    }

    void expect(const char* identity, polyglue_status status, const char* fragment, std::source_location location = std::source_location::current()) {
        polyglue_error_details* details = nullptr;
        check(call(identity, &details) == status, location);
        check(details != nullptr && polyglue_error_details_code(details) == status, location);
        check(message(details, identity).find(fragment) != std::string::npos, location);
    }

    void rejectsMalformedDeclarations() {
        check(polyglue_service_declare(key(concurrent), 0, text("app.Implementation")) == POLYGLUE_INVALID_ARGUMENT);
        check(polyglue_service_declare(key(concurrent), POLYGLUE_SERVICE_LANGUAGE_KOTLIN, {nullptr, 0}) == POLYGLUE_INVALID_ARGUMENT);
        check(polyglue_service_bind_creator(POLYGLUE_SERVICE_LANGUAGE_KOTLIN, this, nullptr) == POLYGLUE_INVALID_ARGUMENT);
        declare(concurrent);
        static constexpr auto mismatched = "creation.Mismatched";
        declare(mismatched);
        check(polyglue_service_declare({{reinterpret_cast<const std::uint8_t*>(mismatched), std::strlen(mismatched)}, {{8}}, sizeof(Table)}, POLYGLUE_SERVICE_LANGUAGE_KOTLIN, text("app.Implementation")) == POLYGLUE_INCOMPATIBLE_CONTRACT);
        expect(mismatched, POLYGLUE_INCOMPATIBLE_CONTRACT, "was declared by bindings generated from another version of the IDL. Generate every binding of the app from the same IDL");
    }

    void createsOnceForConcurrentCallers() {
        creations.store(0);
        std::uint8_t present = 1;
        polyglue_token reference{};
        check(polyglue_service_get(key(concurrent), &reference) == POLYGLUE_OK);
        check(polyglue_service_contains(key(concurrent), &present) == POLYGLUE_OK && present == 0);
        check(polyglue_provider_release(reference) == POLYGLUE_OK);
        check(creations.load() == 0);

        std::atomic<int> succeeded{0};
        std::vector<std::thread> callers;

        for (int index = 0; index < 8; ++index) {
            callers.emplace_back([this, &succeeded] {
                if (call(concurrent) == POLYGLUE_OK) {
                    succeeded.fetch_add(1);
                }
            });
        }

        for (auto& caller : callers) {
            caller.join();
        }

        check(creations.load() == 1 && succeeded.load() == 8);
    }

    void reportsReentrantCreation() {
        creations.store(0);
        declare(reentrant);
        check(call(reentrant) == POLYGLUE_OK && creations.load() == 1);
    }

    void keepsAnImplementationSetFirst() {
        creations.store(0);
        declare(presetName);
        check(set(presetName) == POLYGLUE_OK);
        check(call(presetName) == POLYGLUE_OK);
        check(polyglue_service_clear(key(presetName)) == POLYGLUE_OK);
        check(call(presetName) == POLYGLUE_MISSING_SERVICE && creations.load() == 0);
    }

    void neverRecreatesAClearedService() {
        creations.store(0);
        declare(cleared);
        check(call(cleared) == POLYGLUE_OK);
        check(polyglue_service_clear(key(cleared)) == POLYGLUE_OK);
        check(call(cleared) == POLYGLUE_MISSING_SERVICE && creations.load() == 1);
    }

    void reportsAFailedCreatorOnce() {
        creations.store(0);
        declare(failing);
        expect(failing, POLYGLUE_PROVIDER_FAILED, "Creating app.Implementation failed: the kennel has no door");
        expect(failing, POLYGLUE_MISSING_SERVICE, "the kennel has no door. A failed creation is not retried, so set the service in its slot");
        check(creations.load() == 1);
        declare(silent);
        expect(silent, POLYGLUE_PROVIDER_FAILED, "Creating the Kotlin class app.Implementation named for creation.Silent failed with PROVIDER_FAILED");
    }

    void reportsAnEmptySlotAfterCreation() {
        declare(empty);
        expect(empty, POLYGLUE_INTERNAL_ERROR, "Creating the Kotlin class app.Implementation named for creation.Empty returned without setting the service");
    }

    void waitsForABoundCreator() {
        declare(unbound, POLYGLUE_SERVICE_LANGUAGE_CSHARP);
        expect(unbound, POLYGLUE_NOT_READY, "Nothing in this process can create the C# class app.Implementation named for creation.Unbound yet. C# binds the creator on its first PolyGlue call, so make a PolyGlue call from C# before native code uses this service, or set the service in its slot");
        static constexpr auto jvm = "creation.Jvm";
        declare(jvm, POLYGLUE_SERVICE_LANGUAGE_JAVA);
        expect(jvm, POLYGLUE_NOT_READY, "load it from the JVM with System.loadLibrary before the first call");
        check(polyglue_service_bind_creator(POLYGLUE_SERVICE_LANGUAGE_CSHARP, this, create) == POLYGLUE_OK);
        check(call(unbound) == POLYGLUE_OK);
    }

    void rejectsTwoDeclaringLanguages() {
        declare(conflicting);
        declare(conflicting);
        declare(conflicting, POLYGLUE_SERVICE_LANGUAGE_JAVA);
        expect(conflicting, POLYGLUE_INVALID_STATE, "creation.Conflicting names its implementation in more than one language: the Kotlin class app.Implementation named for creation.Conflicting and Java class app.Implementation");
    }

    // No host binds a Swift creator, so a declaration with a linked function creates without one.
    void createsThroughALinkedFunction() {
        active = this;
        creations.store(0);
        check(polyglue_service_declare_function(key(linked), POLYGLUE_SERVICE_LANGUAGE_SWIFT, text("app.Implementation"), createLinked) == POLYGLUE_OK);
        check(polyglue_service_declare_function(key(linked), POLYGLUE_SERVICE_LANGUAGE_SWIFT, text("app.Implementation"), createLinked) == POLYGLUE_OK);
        check(polyglue_service_declare_function(key(linked), POLYGLUE_SERVICE_LANGUAGE_SWIFT, text("app.Implementation"), createOther) == POLYGLUE_INVALID_STATE);
        check(call(linked) == POLYGLUE_OK && call(linked) == POLYGLUE_OK && creations.load() == 1);
    }

    // A host that leaves, such as a Dart isolate that ends, clears what it set and resets the creation, so the next call creates the implementation again on a host that is still running.
    void createsAgainAfterAReset() {
        creations.store(0);
        declare(recreated);
        check(call(recreated) == POLYGLUE_OK);
        check(polyglue_service_clear(key(recreated)) == POLYGLUE_OK);
        check(call(recreated) == POLYGLUE_MISSING_SERVICE);
        check(polyglue_service_reset_creation(key(recreated)) == POLYGLUE_OK);
        check(call(recreated) == POLYGLUE_OK && creations.load() == 2);
        check(polyglue_service_reset_creation(key("creation.Undeclared")) == POLYGLUE_OK);
    }

    // A creator whose language is not ready yet leaves the creation open, so a later call creates the implementation once the language is ready.
    void retriesACreatorThatWasNotReady() {
        creations.store(0);
        declare(waiting);
        expect(waiting, POLYGLUE_NOT_READY, "The module that declares app.Implementation was not imported yet");
        waitingReady = true;
        check(call(waiting) == POLYGLUE_OK && call(waiting) == POLYGLUE_OK && creations.load() == 2);
    }

    static inline ServiceCreation* active = nullptr;
    bool waitingReady = false;
    const Table table{{POLYGLUE_ABI_VERSION, sizeof(Table)}};
    std::atomic<int> creations{0};
    polyglue_token context{};
};

}  // namespace polyglue::tests

int main() {
    polyglue::tests::ServiceCreation creation;
    creation.run();
    return 0;
}
