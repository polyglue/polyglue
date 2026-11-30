#include <cstdio>
#include <cstdlib>
#include <memory>
#include <polyglue/default-context.hpp>
#include <polyglue/service-registry.hpp>
#include <source_location>
#include <string>
#include <utility>

#include "polyglue-native.hpp"

namespace devices::example {

class BaseDevice final : public DeviceService {
   public:
    std::string deviceName() override { return "base"; }
    std::int32_t batteryLevel() override { return 80; }
};

// An override implements the whole interface and delegates to the provider it replaced through a fixed reference.
class PlatformDevice final : public DeviceService {
   public:
    explicit PlatformDevice(std::shared_ptr<DeviceService> previous) : storedPrevious(std::move(previous)) {}

    std::string deviceName() override { return "platform: " + storedPrevious->deviceName(); }
    std::int32_t batteryLevel() override { return storedPrevious->batteryLevel(); }

   private:
    std::shared_ptr<DeviceService> storedPrevious;
};

class EchoDownloader final : public Downloader::Provider {
   public:
    void fetch(std::string url, polyglue::Completion<std::string> completion) override { (void)completion.complete("downloaded " + url); }
};

class RegistryExample {
   public:
    void run() {
        polyglue_token context{};
        check(polyglue_context_open(&context) == POLYGLUE_OK);

        {
            const auto selection = polyglue::DefaultContext::select(context);
            auto registry = polyglue::ServiceRegistry::global();
            registerAndLookUp(registry);
            overrideAndRestore(registry);
            callAsyncService(registry);
            closeScopedRegistry(context);
        }

        check(polyglue_context_close(context) == POLYGLUE_OK);
        check(polyglue_context_release(context) == POLYGLUE_OK);
        std::puts("C++ service registry passed");
    }

   private:
    static void check(bool condition, std::source_location location = std::source_location::current()) {
        if (!condition) {
            std::fprintf(stderr, "Check failed at line %u\n", static_cast<unsigned>(location.line()));
            std::abort();
        }
    }

    static polyglue_status failure(auto&& action) {
        try {
            action();
        } catch (const polyglue::RuntimeError& error) {
            return error.status();
        }

        return POLYGLUE_OK;
    }

    // A fixed lookup of a C++ provider returns the registered object itself, never a proxy of it.
    void registerAndLookUp(polyglue::ServiceRegistry& registry) {
        check(!registry.contains<DeviceService>());
        check(failure([&] { registry.get<DeviceService>(); }) == POLYGLUE_MISSING_SERVICE);

        const auto base = std::make_shared<BaseDevice>();
        auto registration = registry.registerService<DeviceService>(base);
        check(registry.contains<DeviceService>());
        check(registry.get<DeviceService>() == base);
        check(failure([&] { (void)registry.registerService<DeviceService>(std::make_shared<BaseDevice>()); }) == POLYGLUE_DUPLICATE_REGISTRATION);

        registration.unregister();
        registration.unregister();
        check(!registry.contains<DeviceService>());
    }

    // A dynamic reference follows the active registration on each call, while a fixed one keeps its provider.
    void overrideAndRestore(polyglue::ServiceRegistry& registry) {
        const auto dynamic = registry.get<DeviceService>(polyglue::LookupMode::Dynamic);
        check(failure([&] { dynamic->deviceName(); }) == POLYGLUE_MISSING_SERVICE);

        const auto base = registry.registerService<DeviceService>(std::make_shared<BaseDevice>());
        const auto previous = registry.get<DeviceService>();
        check(dynamic->deviceName() == "base");

        {
            const auto platform = registry.registerService<DeviceService>(std::make_shared<PlatformDevice>(previous), polyglue::RegistrationPolicy::ScopedOverride);
            check(dynamic->deviceName() == "platform: base");
            check(dynamic->batteryLevel() == 80);
        }

        check(dynamic->deviceName() == "base");

        {
            const auto replacement = registry.registerService<DeviceService>(std::make_shared<PlatformDevice>(previous), polyglue::RegistrationPolicy::Replace);
            check(dynamic->deviceName() == "platform: base");
        }

        check(failure([&] { dynamic->deviceName(); }) == POLYGLUE_MISSING_SERVICE);
        check(previous->deviceName() == "base");
    }

    void callAsyncService(polyglue::ServiceRegistry& registry) {
        const auto registration = registry.registerService<Downloader>(std::make_shared<EchoDownloader>());
        const auto fixed = registry.get<Downloader>();
        const auto dynamic = registry.get<Downloader>(polyglue::LookupMode::Dynamic);
        check(fixed->fetch("a.txt").get() == "downloaded a.txt");
        check(dynamic->fetch("b.txt").get() == "downloaded b.txt");
    }

    // A scoped registry is independent of the default one, and closing it ends its lookups.
    void closeScopedRegistry(polyglue_token context) {
        auto scoped = polyglue::ServiceRegistry::create(context);
        const auto registration = scoped.registerService<DeviceService>(std::make_shared<BaseDevice>());
        const auto fixed = scoped.get<DeviceService>();
        check(!polyglue::ServiceRegistry::of(context).contains<DeviceService>());

        scoped.close();
        check(failure([&] { scoped.get<DeviceService>(); }) == POLYGLUE_CLOSED_REGISTRY);
        check(fixed->deviceName() == "base");
    }
};

}  // namespace devices::example

int main() {
    devices::example::RegistryExample example;
    example.run();
    return 0;
}
