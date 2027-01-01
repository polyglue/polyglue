#include "service-declarations.hpp"

#include <algorithm>
#include <iterator>
#include <polyglue/status.hpp>
#include <utility>

namespace polyglue {

// The declarations are never destroyed, like the runtime, because exit handlers and static destructors of the app may still call or set a service.
ServiceDeclarations& ServiceDeclarations::instance() {
    static auto* const declarations = new ServiceDeclarations();
    return *declarations;
}

Status ServiceDeclarations::declare(const ServiceKey& key, std::uint32_t language, std::string implementation, abi::ServiceFunction function, abi::ServiceDispatch dispatch) {
    if (!knownLanguage(language) || implementation.empty()) {
        return Status::InvalidArgument;
    }

    const std::lock_guard lock(storedMutex);
    auto& service = services.try_emplace(key.identity, Service{key, {}, Phase::notStarted, false, {}, {}}).first->second;

    if (!service.key.sameContract(key) || service.key.tableSize != key.tableSize) {
        service.incompatible = true;
        return service.key.sameContract(key) ? Status::IncompatibleAbi : Status::IncompatibleContract;
    }

    // Two copies of the same bridge declare the same implementation, which is one declaration.
    for (const auto& declaration : service.declarations) {
        if (declaration.language == language && declaration.implementation == implementation) {
            return declaration.function == function ? Status::Ok : Status::InvalidState;
        }
    }

    service.declarations.push_back(Declaration{language, std::move(implementation), function, dispatch});
    return Status::Ok;
}

Status ServiceDeclarations::bind(std::uint32_t language, void* host, abi::ServiceCreator create) {
    if (!knownLanguage(language) || create == nullptr) {
        return Status::InvalidArgument;
    }

    const std::lock_guard lock(storedMutex);
    creators.insert_or_assign(language, Creator{host, create});
    return Status::Ok;
}

// The move happens before the creation starts. A caller on the thread of the dispatch then creates the service itself, instead of waiting for a creation that waits for its thread.
Status ServiceDeclarations::create(const ServiceKey& key, bool& created, std::string& message) {
    const auto dispatch = pendingDispatch(key.identity);

    if (dispatch == nullptr) {
        return createHere(key, created, message);
    }

    Dispatched call{*this, key, created, message};
    dispatch(Dispatched::run, &call);

    if (call.failure != nullptr) {
        std::rethrow_exception(call.failure);
    }

    return call.status;
}

void ServiceDeclarations::Dispatched::run(void* data) noexcept {
    auto& call = *static_cast<Dispatched*>(data);

    try {
        call.status = call.declarations.createHere(call.key, call.created, call.message);
    } catch (...) {
        call.failure = std::current_exception();
    }
}

abi::ServiceDispatch ServiceDeclarations::pendingDispatch(const std::string& identity) {
    const std::lock_guard lock(storedMutex);
    const auto found = services.find(identity);

    if (found == services.end() || found->second.phase != Phase::notStarted) {
        return nullptr;
    }

    const auto candidates = available(found->second);
    return candidates.size() == 1 ? candidates.front().dispatch : nullptr;
}

std::vector<ServiceDeclarations::Declaration> ServiceDeclarations::available(const Service& service) const {
    std::vector<Declaration> found;
    // clang-format off
    std::copy_if(service.declarations.begin(), service.declarations.end(), std::back_inserter(found), [this](const Declaration& declaration) { return declaration.function != nullptr || creators.contains(declaration.language); });
    // clang-format on
    return found;
}

Status ServiceDeclarations::createHere(const ServiceKey& key, bool& created, std::string& message) {
    created = false;
    std::unique_lock lock(storedMutex);
    const auto found = services.find(key.identity);

    if (found == services.end() || found->second.declarations.empty()) {
        return Status::Ok;
    }

    auto& service = found->second;
    const auto candidates = available(service);
    const auto& first = candidates.empty() ? service.declarations.front() : candidates.front();

    if (service.incompatible || !service.key.agrees(key)) {
        message = "The implementation of " + key.identity + " was declared by bindings generated from another version of the IDL. Generate every binding of the app from the same IDL and rebuild the app binary";
        return Status::IncompatibleContract;
    }

    if (service.phase == Phase::running && service.creator == std::this_thread::get_id()) {
        message = "Creating " + describe(key.identity, first) + " called " + key.identity + " again before the creation finished. Do not call a service from the constructor of its own implementation";
        return Status::ReentrantWait;
    }

    // Another thread is creating the service, so this call waits once for it, as a function-local static does.
    if (service.phase == Phase::running) {
        storedSettled.wait(lock, [&service] { return service.phase != Phase::running; });
    }

    if (service.phase == Phase::done) {
        if (service.failure.empty()) {
            return Status::Ok;
        }

        message = service.failure + ". A failed creation is not retried, so set the service in its slot, or fix the implementation and restart the app";
        return Status::MissingService;
    }

    // Two running languages that both name an implementation leave no rule to choose between them.
    if (candidates.size() > 1) {
        message = key.identity + " names its implementation in more than one language: " + describe(key.identity, first);

        for (std::size_t index = 1; index < candidates.size(); ++index) {
            message += " and " + languageName(candidates[index].language) + " class " + candidates[index].implementation;
        }

        message += ". The app can create only one, so keep one implementation annotation or use only one of these languages in the app";
        return Status::InvalidState;
    }

    const auto declaration = first;

    if (candidates.empty()) {
        message = "Nothing in this process can create " + describe(key.identity, declaration) + " yet. " + unboundAdvice(declaration.language);
        return Status::NotReady;
    }

    const auto bound = declaration.function == nullptr ? creators.at(declaration.language) : Creator{};
    const auto host = bound.host;
    const auto create = bound.create;
    service.phase = Phase::running;
    service.creator = std::this_thread::get_id();
    lock.unlock();

    Creation creation{*this, service};
    const abi::ServiceKey abiKey{{reinterpret_cast<const std::uint8_t*>(key.identity.data()), key.identity.size()}, service.key.contract, service.key.tableSize};
    const abi::BytesView implementation{reinterpret_cast<const std::uint8_t*>(declaration.implementation.data()), declaration.implementation.size()};
    creation.reported = static_cast<Status>(declaration.function != nullptr ? declaration.function(&creation.details) : create(host, abiKey, implementation, &creation.details));

    // The creation settles when it leaves this scope, so a failed allocation here still wakes every caller that waits for it.
    if (creation.reported != Status::Ok) {
        const auto reported = creation.reported;
        const auto text = creation.details == nullptr ? abi::BytesView{nullptr, 0} : polyglue_error_details_message(creation.details);
        creation.failure = text.size == 0 ? "Creating " + describe(key.identity, declaration) + " failed with " + polyglue_status_name(reported) : std::string(reinterpret_cast<const char*>(text.data), static_cast<std::size_t>(text.size));
        message = creation.failure;
        return reported == Status::MissingService || reported == Status::NotReady || reported == Status::IncompatibleContract || reported == Status::ResourceExhausted ? reported : Status::ProviderFailed;
    }

    created = true;
    return Status::Ok;
}

// A failed creator is not retried, so later calls find the slot empty and fail with MissingService and the same explanation. A creator that is not ready yet, such as a JavaScript module the app has not imported, lets a later call try again.
ServiceDeclarations::Creation::~Creation() {
    polyglue_error_details_destroy(details);

    {
        const std::lock_guard lock(declarations.storedMutex);
        service.phase = reported == Status::NotReady ? Phase::notStarted : Phase::done;
        service.creator = {};
        service.failure.clear();

        if (reported != Status::NotReady) {
            service.failure.swap(failure);
        }
    }

    declarations.storedSettled.notify_all();
}

std::string ServiceDeclarations::implementation(const std::string& identity) {
    const std::lock_guard lock(storedMutex);
    const auto found = services.find(identity);
    return found == services.end() || found->second.declarations.empty() ? std::string() : describe(identity, found->second.declarations.front());
}

Status ServiceDeclarations::reset(const ServiceKey& key) {
    const std::lock_guard lock(storedMutex);
    const auto found = services.find(key.identity);

    if (found == services.end()) {
        return Status::Ok;
    }

    if (found->second.phase == Phase::running) {
        return Status::InvalidState;
    }

    found->second.phase = Phase::notStarted;
    found->second.failure.clear();
    return Status::Ok;
}

void ServiceDeclarations::settle(const std::string& identity) {
    const std::lock_guard lock(storedMutex);
    const auto found = services.find(identity);

    if (found != services.end() && found->second.phase == Phase::notStarted) {
        found->second.phase = Phase::done;
    }
}

bool ServiceDeclarations::knownLanguage(std::uint32_t language) noexcept {
    return language >= abi::serviceLanguageKotlin && language <= abi::serviceLanguageCsharp;
}

std::string ServiceDeclarations::languageName(std::uint32_t language) {
    switch (language) {
        case abi::serviceLanguageKotlin:
            return "Kotlin";
        case abi::serviceLanguageJava:
            return "Java";
        case abi::serviceLanguageSwift:
            return "Swift";
        case abi::serviceLanguageObjc:
            return "Objective-C";
        case abi::serviceLanguageDart:
            return "Dart";
        case abi::serviceLanguageJavascript:
            return "JavaScript";
        case abi::serviceLanguagePython:
            return "Python";
        default:
            return "C#";
    }
}

// Each host binds its creator when it loads the app binary, so the advice names what that host must do first.
std::string ServiceDeclarations::unboundAdvice(std::uint32_t language) {
    if (language == abi::serviceLanguageKotlin || language == abi::serviceLanguageJava) {
        return "The JVM binds the creator when it loads the app binary, so load it from the JVM with System.loadLibrary before the first call, or set the service in its slot";
    }

    if (language == abi::serviceLanguageCsharp) {
        return "C# binds the creator on its first PolyGlue call, so make a PolyGlue call from C# before native code uses this service, or set the service in its slot";
    }

    if (language == abi::serviceLanguageDart) {
        return "Dart binds the creator when an isolate first uses the module, so use the module from Dart before native code calls this service, or set the service in its slot";
    }

    return "JavaScript binds the creator when PolyGlue.load() finishes, so await PolyGlue.load() before native code calls this service, or set the service in its slot";
}

std::string ServiceDeclarations::describe(const std::string& identity, const Declaration& declaration) {
    return "the " + languageName(declaration.language) + " class " + declaration.implementation + " named for " + identity;
}

}  // namespace polyglue
