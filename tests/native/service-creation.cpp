#include <polyglue/abi.h>
#include <polyglue/bridge.h>
#include <polyglue/error-details.h>
#include <polyglue/executor.h>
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
        abi::AbiHeader header;
    };

    void run() {
        check(polyglue_service_bind_creator(abi::serviceLanguageKotlin, this, create, nullptr) == Status::Ok);
        check(polyglue_runtime_context(&context, nullptr) == Status::Ok);
        rejectsMalformedDeclarations();
        createsOnceForConcurrentCallers();
        reportsReentrantCreation();
        keepsAnImplementationSetFirst();
        neverRecreatesAClearedService();
        createsAfterAClearOfTheEmptySlot();
        reportsAFailedCreatorOnce();
        endsAnAsyncOperationWithTheFailedCreation();
        releasesAFailedCreationThatNeverStarts();
        keepsTheArgumentsOfACreationThatIsNotReady();
        reportsAFailedCreationToALease();
        reportsAnEmptySlotAfterCreation();
        waitsForABoundCreator();
        createsWithTheLanguageThatRuns();
        createsThroughALinkedFunction();
        createsOnTheThreadOfTheDispatch();
        createsAgainAfterAReset();
        retriesACreatorThatWasNotReady();
    }

   private:
    static constexpr auto concurrent = "creation.Concurrent";
    static constexpr auto reentrant = "creation.Reentrant";
    static constexpr auto presetName = "creation.Preset";
    static constexpr auto cleared = "creation.Cleared";
    static constexpr auto untouched = "creation.Untouched";
    static constexpr auto failing = "creation.Failing";
    static constexpr auto empty = "creation.Empty";
    static constexpr auto unbound = "creation.Unbound";
    static constexpr auto conflicting = "creation.Conflicting";
    static constexpr auto silent = "creation.Silent";
    static constexpr auto unfit = "creation.Unfit";
    static constexpr auto unleased = "creation.Unleased";
    static constexpr auto unstarted = "creation.Unstarted";
    static constexpr auto awaited = "creation.Awaited";
    static constexpr auto unimported = "creation.Unimported";
    static constexpr auto linked = "creation.Linked";
    static constexpr auto owned = "creation.Owned";
    static constexpr auto recreated = "creation.Recreated";
    static constexpr auto waiting = "creation.Waiting";

    static void check(bool condition, std::source_location location = std::source_location::current()) {
        if (!condition) {
            std::fprintf(stderr, "service-creation failed at line %u\n", static_cast<unsigned>(location.line()));
            std::abort();
        }
    }

    static abi::ServiceKey key(const char* identity) {
        return {{reinterpret_cast<const std::uint8_t*>(identity), std::strlen(identity)}, {{7}}, sizeof(Table)};
    }

    static abi::BytesView text(const char* value) {
        return {reinterpret_cast<const std::uint8_t*>(value), std::strlen(value)};
    }

    static abi::Status POLYGLUE_CALL create(void* host, abi::ServiceKey key, abi::BytesView implementation, abi::ErrorDetails** details) {
        auto& test = *static_cast<ServiceCreation*>(host);
        const std::string identity(reinterpret_cast<const char*>(key.identity.data), key.identity.size);
        check(std::string(reinterpret_cast<const char*>(implementation.data), implementation.size) == "app.Implementation");
        return test.created(identity, details);
    }

    static void POLYGLUE_CALL destroy(void*) {}

    // A creator linked into the binary, as Swift and Objective-C generate, reaches its service without a host.
    static abi::Status POLYGLUE_CALL createLinked(abi::ErrorDetails** details) {
        return active->created(linked, details);
    }

    static abi::Status POLYGLUE_CALL createOwned(abi::ErrorDetails** details) {
        check(std::this_thread::get_id() == active->owner);
        return active->created(owned, details);
    }

    // Hands the call to the owner thread, as the main queue does, and waits until it ran.
    static void POLYGLUE_CALL dispatchToOwner(abi::Notify run, void* data) {
        if (std::this_thread::get_id() == active->owner) {
            run(data);
            return;
        }

        active->queuedData = data;
        active->queued.store(run);
        active->queued.notify_one();
        active->queued.wait(run);
    }

    static abi::Status POLYGLUE_CALL createOther(abi::ErrorDetails**) {
        return Status::InternalError;
    }

    abi::Status created(const std::string& identity, abi::ErrorDetails** details) {
        creations.fetch_add(1);

        if (identity == concurrent) {
            // Holding the creation open lets every other caller reach the wait.
            std::this_thread::sleep_for(std::chrono::milliseconds(50));
        }

        if (identity == reentrant) {
            abi::Token reference{};
            abi::ProviderCall call{};
            check(polyglue_service_get(key(reentrant), &reference, nullptr) == Status::Ok);
            abi::ErrorDetails* inner = nullptr;
            check(polyglue_provider_enter(reference, {{7}}, sizeof(Table), &call, &inner) == Status::ReentrantWait);
            check(message(inner, reentrant).find("called creation.Reentrant again before the creation finished. Do not call a service from the constructor") != std::string::npos);
            check(polyglue_provider_release(reference, nullptr) == Status::Ok);
        }

        if (identity == failing) {
            check(polyglue_error_details_create(Status::ProviderFailed, text(failing), text("create"), text("Creating app.Implementation failed: the kennel has no door"), details) == Status::Ok);
            return Status::ProviderFailed;
        }

        if (identity == silent) {
            return Status::ProviderFailed;
        }

        if (identity == awaited || identity == unstarted || identity == unleased) {
            check(polyglue_error_details_create(Status::ProviderFailed, text(identity.c_str()), text("create"), text("Creating app.Implementation failed: the kennel is full"), details) == Status::Ok);
            return Status::ProviderFailed;
        }

        if (identity == unfit) {
            check(polyglue_error_details_create(Status::IncompatibleContract, text(unfit), text("create"), text("app.Implementation does not implement the interface"), details) == Status::Ok);
            return Status::IncompatibleContract;
        }

        if (identity == waiting && !waitingReady) {
            check(polyglue_error_details_create(Status::NotReady, text(waiting), text("create"), text("The module that declares app.Implementation was not imported yet"), details) == Status::Ok);
            return Status::NotReady;
        }

        if (identity == empty) {
            return Status::Ok;
        }

        return set(identity.c_str());
    }

    abi::Status set(const char* identity) {
        const abi::ProviderDescriptor descriptor = {{abi::abiVersion, sizeof(abi::ProviderDescriptor)}, {{7}}, &table.header, nullptr, destroy, 0, nullptr};
        abi::Token owner{};
        const auto status = polyglue_provider_create(context, &descriptor, &owner, nullptr);

        if (status != Status::Ok) {
            return status;
        }

        const auto published = polyglue_service_set(key(identity), owner, nullptr);
        check(polyglue_provider_release(owner, nullptr) == Status::Ok);
        return published;
    }

    void declare(const char* identity, std::uint32_t language = abi::serviceLanguageKotlin) {
        check(polyglue_service_declare(key(identity), language, text("app.Implementation"), nullptr) == Status::Ok);
    }

    abi::Status call(const char* identity) {
        abi::ErrorDetails* details = nullptr;
        const auto status = call(identity, &details);
        polyglue_error_details_destroy(details);
        return status;
    }

    abi::Status call(const char* identity, abi::ErrorDetails** details) {
        abi::Token reference{};
        abi::ProviderCall call{};
        check(polyglue_service_get(key(identity), &reference, nullptr) == Status::Ok);
        const auto status = polyglue_provider_enter(reference, {{7}}, sizeof(Table), &call, details);

        if (status == Status::Ok) {
            check(polyglue_provider_leave(call.pin, nullptr) == Status::Ok);
        }

        check(polyglue_provider_release(reference, nullptr) == Status::Ok);
        return status;
    }

    // The details of a failed creation name the service as the operation and creation as the phase, and the message says what happened.
    static std::string message(abi::ErrorDetails* details, const char* identity) {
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

    void expect(const char* identity, Status status, const char* fragment, std::source_location location = std::source_location::current()) {
        abi::ErrorDetails* details = nullptr;
        check(call(identity, &details) == status, location);
        check(details != nullptr && polyglue_error_details_code(details) == status, location);
        check(message(details, identity).find(fragment) != std::string::npos, location);
    }

    void rejectsMalformedDeclarations() {
        check(polyglue_service_declare(key(concurrent), 0, text("app.Implementation"), nullptr) == Status::InvalidArgument);
        check(polyglue_service_declare(key(concurrent), abi::serviceLanguageKotlin, {nullptr, 0}, nullptr) == Status::InvalidArgument);
        check(polyglue_service_bind_creator(abi::serviceLanguageKotlin, this, nullptr, nullptr) == Status::InvalidArgument);
        declare(concurrent);
        static constexpr auto mismatched = "creation.Mismatched";
        declare(mismatched);
        check(polyglue_service_declare({{reinterpret_cast<const std::uint8_t*>(mismatched), std::strlen(mismatched)}, {{8}}, sizeof(Table)}, abi::serviceLanguageKotlin, text("app.Implementation"), nullptr) == Status::IncompatibleContract);
        expect(mismatched, Status::IncompatibleContract, "was declared by bindings generated from another version of the IDL. Generate every binding of the app from the same IDL");
    }

    void createsOnceForConcurrentCallers() {
        creations.store(0);
        std::uint8_t present = 1;
        abi::Token reference{};
        check(polyglue_service_get(key(concurrent), &reference, nullptr) == Status::Ok);
        check(polyglue_service_contains(key(concurrent), &present, nullptr) == Status::Ok && present == 0);
        check(polyglue_provider_release(reference, nullptr) == Status::Ok);
        check(creations.load() == 0);

        std::atomic<int> succeeded{0};
        std::vector<std::thread> callers;

        for (int index = 0; index < 8; ++index) {
            callers.emplace_back([this, &succeeded] {
                if (call(concurrent) == Status::Ok) {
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
        check(call(reentrant) == Status::Ok && creations.load() == 1);
    }

    void keepsAnImplementationSetFirst() {
        creations.store(0);
        declare(presetName);
        check(set(presetName) == Status::Ok);
        check(call(presetName) == Status::Ok);
        check(polyglue_service_clear(key(presetName), nullptr) == Status::Ok);
        check(call(presetName) == Status::MissingService && creations.load() == 0);
    }

    void neverRecreatesAClearedService() {
        creations.store(0);
        declare(cleared);
        check(call(cleared) == Status::Ok);
        check(polyglue_service_clear(key(cleared), nullptr) == Status::Ok);
        check(call(cleared) == Status::MissingService && creations.load() == 1);
    }

    // A clear before the first call finds an empty slot and does nothing, so the first call still creates the service.
    void createsAfterAClearOfTheEmptySlot() {
        creations.store(0);
        declare(untouched);
        check(polyglue_service_clear(key(untouched), nullptr) == Status::Ok);
        check(call(untouched) == Status::Ok && creations.load() == 1);
    }

    void reportsAFailedCreatorOnce() {
        creations.store(0);
        declare(failing);
        expect(failing, Status::ProviderFailed, "Creating app.Implementation failed: the kennel has no door");
        expect(failing, Status::MissingService, "the kennel has no door. A failed creation is not retried, so set the service in its slot");
        check(creations.load() == 1);
        declare(silent);
        expect(silent, Status::ProviderFailed, "Creating the Kotlin class app.Implementation named for creation.Silent failed with PROVIDER_FAILED");
        declare(unfit);
        expect(unfit, Status::IncompatibleContract, "app.Implementation does not implement the interface");
    }

    static void POLYGLUE_CALL destroyArguments(void* data) {
        ++*static_cast<int*>(data);
    }

    static abi::Status POLYGLUE_CALL neverEntered(const abi::AsyncInvocation*) {
        check(false);
        return Status::InternalError;
    }

    abi::Status prepare(const char* identity, int& destroyed, abi::Payload& arguments, abi::Token& prepared) {
        abi::Token reference{};
        arguments = {&destroyed, destroyArguments, sizeof(destroyed)};
        check(polyglue_service_get(key(identity), &reference, nullptr) == Status::Ok);
        const auto status = polyglue_async_prepare(context, reference, {{7}}, sizeof(Table), {{8}}, neverEntered, &arguments, &prepared, nullptr);
        check(polyglue_provider_release(reference, nullptr) == Status::Ok);
        return status;
    }

    void expectAsync(const char* identity, abi::Status expected, const char* explanation) {
        int destroyed = 0;
        abi::Payload arguments{};
        abi::Token prepared{};
        abi::Token operation{};
        check(prepare(identity, destroyed, arguments, prepared) == Status::Ok && arguments.data == nullptr && destroyed == 1);
        check(polyglue_async_start(prepared, &operation, nullptr) == Status::Ok);
        check(polyglue_async_prepared_release(prepared, nullptr) == Status::Ok);

        abi::AsyncDelivery delivery{};
        check(polyglue_async_delivery_claim(operation, {{8}}, &delivery, nullptr) == Status::Ok && delivery.status == expected);
        abi::ErrorDetails* details = nullptr;
        polyglue_error_details_copy(static_cast<const abi::ErrorDetails*>(delivery.data), &details);
        check(message(details, identity).find(explanation) != std::string::npos);
        check(polyglue_async_delivery_commit(delivery.owner, expected, nullptr) == Status::Ok);
        check(polyglue_async_delivery_release(delivery.owner, nullptr) == Status::Ok);
        check(polyglue_async_operation_release(operation, nullptr) == Status::Ok);
    }

    // An async call starts even when the creation fails, and its caller reads the details of the creation as those of any failed operation.
    void endsAnAsyncOperationWithTheFailedCreation() {
        declare(awaited);
        expectAsync(awaited, Status::ProviderFailed, "Creating app.Implementation failed: the kennel is full");
        expectAsync(awaited, Status::MissingService, "the kennel is full. A failed creation is not retried");
        abi::ContextCounts counts{{abi::abiVersion, sizeof(abi::ContextCounts)}};
        check(polyglue_context_counts_read(context, &counts, nullptr) == Status::Ok && counts.operations == 0 && counts.queuedBytes == 0);
    }

    static std::uint8_t POLYGLUE_CALL isCurrent(void*) {
        return 1;
    }

    // An operation without a provider belongs to no attachment, so a close leaves it alone.
    void releasesAFailedCreationThatNeverStarts() {
        int destroyed = 0;
        abi::Payload arguments{};
        abi::Token prepared{};
        abi::Token attachment{};
        const abi::Executor executor{{abi::abiVersion, sizeof(abi::Executor)}, nullptr, isCurrent, nullptr};
        declare(unstarted);
        check(prepare(unstarted, destroyed, arguments, prepared) == Status::Ok && destroyed == 1);
        check(polyglue_context_attach(context, &executor, abi::entryAnyThread, &attachment, nullptr) == Status::Ok);
        check(polyglue_attachment_close(attachment, nullptr) == Status::Ok && polyglue_attachment_release(attachment, nullptr) == Status::Ok);
        check(polyglue_async_prepared_release(prepared, nullptr) == Status::Ok);
    }

    // No operation can end with NOT_READY, so the prepare reports it and the caller keeps its arguments.
    void keepsTheArgumentsOfACreationThatIsNotReady() {
        int destroyed = 0;
        abi::Payload arguments{};
        abi::Token prepared{};
        declare(unimported, abi::serviceLanguageJavascript);
        check(prepare(unimported, destroyed, arguments, prepared) == Status::NotReady);
        check(prepared.ticket == 0 && arguments.data == &destroyed && destroyed == 0);
    }

    void reportsAFailedCreationToALease() {
        abi::Token reference{};
        abi::Token lease{};
        abi::ErrorDetails* details = nullptr;
        declare(unleased);
        check(polyglue_service_get(key(unleased), &reference, nullptr) == Status::Ok);
        check(polyglue_provider_lease(reference, &lease, &details) == Status::ProviderFailed && lease.ticket == 0);
        check(message(details, unleased).find("the kennel is full") != std::string::npos);
        details = nullptr;
        check(polyglue_provider_weaken(reference, &lease, &details) == Status::MissingService);
        check(message(details, unleased).find("the kennel is full") != std::string::npos);
        details = nullptr;
        check(polyglue_provider_supports(reference, {{7}}, sizeof(Table), &details) == Status::MissingService);
        check(message(details, unleased).find("the kennel is full") != std::string::npos);
        check(polyglue_provider_release(reference, nullptr) == Status::Ok);
    }

    void reportsAnEmptySlotAfterCreation() {
        declare(empty);
        expect(empty, Status::InternalError, "Creating the Kotlin class app.Implementation named for creation.Empty returned without setting the service");
    }

    void waitsForABoundCreator() {
        declare(unbound, abi::serviceLanguageCsharp);
        expect(unbound, Status::NotReady, "Nothing in this process can create the C# class app.Implementation named for creation.Unbound yet. C# binds the creator on its first PolyGlue call, so make a PolyGlue call from C# before native code uses this service, or set the service in its slot");
        static constexpr auto jvm = "creation.Jvm";
        declare(jvm, abi::serviceLanguageJava);
        expect(jvm, Status::NotReady, "load it from the JVM with System.loadLibrary before the first call");
        check(polyglue_service_bind_creator(abi::serviceLanguageCsharp, this, create, nullptr) == Status::Ok);
        check(call(unbound) == Status::Ok);
    }

    // The IDL names one class for each app, and the language that runs creates its own. Two running languages leave no choice.
    void createsWithTheLanguageThatRuns() {
        static constexpr auto shared = "creation.Shared";
        declare(shared, abi::serviceLanguageDart);
        declare(shared);
        check(call(shared) == Status::Ok);
        static constexpr auto waiting = "creation.Waiting";
        declare(waiting, abi::serviceLanguageDart);
        declare(waiting, abi::serviceLanguagePython);
        expect(waiting, Status::NotReady, "Nothing in this process can create the Dart class app.Implementation named for creation.Waiting yet");

        declare(conflicting);
        declare(conflicting);
        declare(conflicting, abi::serviceLanguageJava);
        check(polyglue_service_bind_creator(abi::serviceLanguageJava, this, create, nullptr) == Status::Ok);
        expect(conflicting, Status::InvalidState, "creation.Conflicting names its implementation in more than one language: the Kotlin class app.Implementation named for creation.Conflicting and Java class app.Implementation");
    }

    // No host binds a Swift creator, so a declaration with a linked function creates without one.
    void createsThroughALinkedFunction() {
        active = this;
        creations.store(0);
        check(polyglue_service_declare_function(key(linked), abi::serviceLanguageSwift, text("app.Implementation"), createLinked, nullptr, nullptr) == Status::Ok);
        check(polyglue_service_declare_function(key(linked), abi::serviceLanguageSwift, text("app.Implementation"), createLinked, nullptr, nullptr) == Status::Ok);
        check(polyglue_service_declare_function(key(linked), abi::serviceLanguageSwift, text("app.Implementation"), createOther, nullptr, nullptr) == Status::InvalidState);
        check(call(linked) == Status::Ok && call(linked) == Status::Ok && creations.load() == 1);
    }

    // A worker asks first, and the owner thread asks before it runs the call the worker queued. The owner creates the service itself, so neither thread waits for the other.
    void createsOnTheThreadOfTheDispatch() {
        active = this;
        creations.store(0);
        owner = std::this_thread::get_id();
        check(polyglue_service_declare_function(key(owned), abi::serviceLanguageSwift, text("app.Implementation"), createOwned, dispatchToOwner, nullptr) == Status::Ok);
        std::atomic<abi::Status> answered{Status::InternalError};
        // clang-format off
        std::thread worker([this, &answered] { answered.store(call(owned)); });
        // clang-format on
        queued.wait(nullptr);
        check(call(owned) == Status::Ok && creations.load() == 1);
        queued.load()(queuedData);
        queued.store(nullptr);
        queued.notify_one();
        worker.join();
        check(answered.load() == Status::Ok && creations.load() == 1);
    }

    // A host that leaves, such as a Dart isolate that ends, clears what it set and resets the creation, so the next call creates the implementation again on a host that is still running.
    void createsAgainAfterAReset() {
        creations.store(0);
        declare(recreated);
        check(call(recreated) == Status::Ok);
        check(polyglue_service_clear(key(recreated), nullptr) == Status::Ok);
        check(call(recreated) == Status::MissingService);
        check(polyglue_service_reset_creation(key(recreated), nullptr) == Status::Ok);
        check(call(recreated) == Status::Ok && creations.load() == 2);
        check(polyglue_service_reset_creation(key("creation.Undeclared"), nullptr) == Status::Ok);
    }

    // A creator whose language is not ready yet leaves the creation open, so a later call creates the implementation once the language is ready.
    void retriesACreatorThatWasNotReady() {
        creations.store(0);
        declare(waiting);
        expect(waiting, Status::NotReady, "The module that declares app.Implementation was not imported yet");
        waitingReady = true;
        check(call(waiting) == Status::Ok && call(waiting) == Status::Ok && creations.load() == 2);
    }

    static inline ServiceCreation* active = nullptr;
    std::thread::id owner;
    std::atomic<abi::Notify> queued{nullptr};
    void* queuedData = nullptr;
    bool waitingReady = false;
    const Table table{{abi::abiVersion, sizeof(Table)}};
    std::atomic<int> creations{0};
    abi::Token context{};
};

}  // namespace polyglue::tests

int main() {
    polyglue::tests::ServiceCreation creation;
    creation.run();
    return 0;
}
