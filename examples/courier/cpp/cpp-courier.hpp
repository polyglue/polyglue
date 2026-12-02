#ifndef COURIER_CPP_COURIER_HPP
#define COURIER_CPP_COURIER_HPP

#include "cpp-errand.hpp"
#include "courier.hpp"

#include <atomic>
#include <cstdint>
#include <memory>
#include <polyglue/runtime-error.hpp>
#include <polyglue/service-registry.hpp>
#include <string>
#include <utility>

namespace app::courier {

// The courier waits for the Dart warehouse in its service slot before it completes, so every Dart result crosses back into C++ and on to the caller.
class CppCourier final : public Courier::Provider {
   public:
    CppCourier() noexcept {
        ++storedOpened;
    }

    // The couriers C++ has opened, so a check can prove that shared() opens one courier and create() opens a new one each time.
    static int32_t opened() noexcept {
        return storedOpened.load();
    }

    void deliver(std::string name, polyglue::Completion<Parcel> completion) override {
        CppCourier::fetch(std::move(name), std::move(completion));
    }

    void measure(std::string label, int32_t weight, polyglue::Completion<int32_t> completion) override {
        CppCourier::weigh(Parcel{std::move(label), weight}, std::move(completion));
    }

    // The isolate is inside its call into C++ here, so C++ may call a synchronous Dart method before it waits for an async one.
    void pause(polyglue::Completion<int32_t> completion) override {
        const auto warehouse = polyglue::ServiceRegistry::get<Warehouse>();
        CppCourier::rest(warehouse, warehouse->count(), std::move(completion));
    }

   private:
    static inline std::atomic<int32_t> storedOpened{0};

    static Errand fetch(std::string name, polyglue::Completion<Parcel> completion) {
        try {
            const auto warehouse = polyglue::ServiceRegistry::get<Warehouse>();
            auto parcel = co_await warehouse->fetch(std::move(name));
            parcel.weight *= 2;
            (void)completion.complete(std::move(parcel));
        } catch (const polyglue::RuntimeError& error) {
            (void)completion.fail(error.status());
        }
    }

    static Errand weigh(Parcel parcel, polyglue::Completion<int32_t> completion) {
        try {
            const auto warehouse = polyglue::ServiceRegistry::get<Warehouse>();
            const auto weight = co_await warehouse->weigh(std::move(parcel));
            (void)completion.complete(weight);
        } catch (const polyglue::RuntimeError& error) {
            (void)completion.fail(error.status());
        }
    }

    static Errand rest(std::shared_ptr<Warehouse> warehouse, int32_t count, polyglue::Completion<int32_t> completion) {
        try {
            co_await warehouse->rest();
            (void)completion.complete(count);
        } catch (const polyglue::RuntimeError& error) {
            (void)completion.fail(error.status());
        }
    }
};

}  // namespace app::courier

#endif
