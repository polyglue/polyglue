#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <devices/DeviceService.hpp>
#include <devices/Downloader.hpp>
#include <memory>
#include <polyglue/host-attachment.hpp>
#include <polyglue/host-object.hpp>
#include <polyglue/object.hpp>
#include <polyglue/owner.hpp>
#include <polyglue/runtime-call.hpp>
#include <polyglue/runtime.hpp>
#include <polyglue/service-registry.hpp>
#include <polyglue/weak-ref.hpp>
#include <source_location>
#include <string>
#include <utility>

namespace devices::example {

class BatteryDevice final : public DeviceService {
   public:
    explicit BatteryDevice(std::string name) : storedName(std::move(name)) {}

    std::string deviceName() override { return storedName; }

    std::int32_t batteryLevel() override { return 100; }

   private:
    const std::string storedName;
};

class EchoDownloader final : public Downloader {
   public:
    void fetch(std::string url, polyglue::Completion<std::string> completion) override { (void)completion.complete("downloaded " + url); }
};

// A device that another language of the app implements, such as Kotlin.
class HostDevice final : public DeviceService, public polyglue::detail::HostObject {
   public:
    explicit HostDevice(int& calls) : storedCalls(calls) {}

    std::string deviceName() override {
        ++storedCalls;
        return {};
    }

    std::int32_t batteryLevel() override { return ++storedCalls; }

   private:
    int& storedCalls;
};

// The service of another host of the app, such as the JVM, which has an attachment of its own.
class ForeignDevice {
   public:
    explicit ForeignDevice(polyglue::detail::HostAttachment& host) {
        polyglue::detail::RuntimeCall runtime;
        polyglue::abi::Token scope{};
        runtime.require(host.scope(nullptr, scope));
        storedOwner = Object::host(std::make_shared<HostDevice>(storedCalls), scope);
        runtime.require(polyglue_service_set(Object::key(), storedOwner.token(), runtime.details()));
    }

    ForeignDevice(const ForeignDevice&) = delete;
    ForeignDevice& operator=(const ForeignDevice&) = delete;

    std::shared_ptr<DeviceService> receive() const { return Object::open(storedOwner.token()); }

    int calls() const noexcept { return storedCalls; }

   private:
    using Object = polyglue::detail::Object<DeviceService>;

    int storedCalls = 0;
    polyglue::detail::Owner storedOwner;
};

class RegistryExample {
   public:
    void run() {
        lastSetWins();
        callAsyncService();
        closeEndsHeldReferences();
        closeWaitsForItsObjects();
        std::puts("C++ service slots passed");
    }

   private:
    static void check(bool condition, std::source_location location = std::source_location::current()) {
        if (!condition) {
            std::fprintf(stderr, "Check failed at line %u\n", static_cast<unsigned>(location.line()));
            std::abort();
        }
    }

    static polyglue::Status failure(auto&& action) {
        try {
            action();
        } catch (const polyglue::RuntimeError& error) {
            return error.status();
        }

        return polyglue::Status::Ok;
    }

    // A service obtained before any layer sets it reaches whichever implementation was set last, and clearing never restores an earlier one.
    void lastSetWins() {
        const auto device = polyglue::ServiceRegistry::get<DeviceService>();
        check(!polyglue::ServiceRegistry::contains<DeviceService>());
        check(failure([&] { device->deviceName(); }) == polyglue::Status::MissingService);

        polyglue::ServiceRegistry::set<DeviceService>(std::make_shared<BatteryDevice>("core"));
        check(polyglue::ServiceRegistry::contains<DeviceService>());
        check(device->deviceName() == "core");

        polyglue::ServiceRegistry::set<DeviceService>(std::make_shared<BatteryDevice>("platform"));
        check(device->deviceName() == "platform");

        polyglue::ServiceRegistry::clear<DeviceService>();
        check(failure([&] { device->deviceName(); }) == polyglue::Status::MissingService);
    }

    void callAsyncService() {
        polyglue::ServiceRegistry::set<Downloader>(std::make_shared<EchoDownloader>());
        const auto downloader = polyglue::ServiceRegistry::get<Downloader>();
        check(downloader->fetch("a.txt").get() == "downloaded a.txt");
        polyglue::ServiceRegistry::clear<Downloader>();
    }

    // Closing C++ ends every reference C++ still holds, so none of them reaches another language again, and a later use attaches C++ again.
    void closeEndsHeldReferences() {
        polyglue::detail::HostAttachment host([](void*) noexcept -> std::uint8_t { return 1; });

        {
            const ForeignDevice foreign(host);
            const auto device = foreign.receive();
            const auto service = polyglue::ServiceRegistry::get<DeviceService>();
            const auto downloader = polyglue::ServiceRegistry::get<Downloader>();
            const polyglue::WeakRef<DeviceService> weak(device);
            check(device->batteryLevel() == 1 && service->batteryLevel() == 2 && weak.lock() != nullptr);

            polyglue::ServiceRegistry::close(std::chrono::milliseconds(0));
            check(failure([&] { device->batteryLevel(); }) == polyglue::Status::ClosedAttachment);
            check(failure([&] { service->batteryLevel(); }) == polyglue::Status::ClosedAttachment);
            check(failure([&] { downloader->fetch("a.txt").get(); }) == polyglue::Status::ClosedAttachment);
            check(failure([&] { weak.lock(); }) == polyglue::Status::ClosedAttachment);
            check(failure([&] { polyglue::WeakRef<DeviceService>{device}; }) == polyglue::Status::ClosedAttachment);
            check(foreign.calls() == 2);

            check(foreign.receive()->batteryLevel() == 3 && polyglue::ServiceRegistry::contains<DeviceService>());
            check(failure([&] { device->batteryLevel(); }) == polyglue::Status::ClosedAttachment);
        }

        check(host.close(0) == polyglue::Status::Ok);
    }

    // Closing C++ takes its services at once and waits for the objects other languages still hold.
    void closeWaitsForItsObjects() {
        check(failure([] { polyglue::ServiceRegistry::close(std::chrono::milliseconds(-1)); }) == polyglue::Status::InvalidArgument);
        const auto battery = std::make_shared<BatteryDevice>("kept");
        polyglue::ServiceRegistry::set<Downloader>(std::make_shared<EchoDownloader>());
        auto held = polyglue::detail::Object<DeviceService>::bind(battery);

        check(failure([] { polyglue::ServiceRegistry::close(std::chrono::milliseconds(0)); }) == polyglue::Status::DrainPending);
        check(!polyglue::ServiceRegistry::contains<Downloader>());
        check(failure([&] { polyglue::ServiceRegistry::set<DeviceService>(battery); }) == polyglue::Status::ClosedAttachment);

        held = {};
        polyglue::ServiceRegistry::close(std::chrono::milliseconds(0));
        polyglue::ServiceRegistry::set<DeviceService>(battery);
        polyglue::ServiceRegistry::close(std::chrono::milliseconds(0));
        check(!polyglue::ServiceRegistry::contains<DeviceService>());
    }
};

}  // namespace devices::example

int main() {
    devices::example::RegistryExample example;
    example.run();
    return 0;
}
