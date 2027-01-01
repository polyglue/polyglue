#ifndef COURIER_CPP_COURIER_HPP
#define COURIER_CPP_COURIER_HPP

#include <courier/Courier.hpp>
#include <courier/Parcel.hpp>
#include <courier/Warehouse.hpp>

#include <atomic>
#include <cstdint>
#include <memory>
#include <polyglue/service-registry.hpp>
#include <polyglue/task.hpp>
#include <string>
#include <utility>

namespace app::courier {

// The courier waits for the Dart warehouse in its service slot before it completes, so every Dart result crosses back into C++ and on to the caller.
class CppCourier final : public Courier {
   public:
    CppCourier() noexcept {
        ++storedOpened;
    }

    // The couriers C++ has opened, so a check can prove that shared() opens one courier and create() opens a new one each time.
    static int32_t opened() noexcept {
        return storedOpened.load();
    }

    void deliver(std::string name, polyglue::Completion<Parcel> completion) override {
        fetch(std::move(name)).start(std::move(completion));
    }

    void measure(std::string label, int32_t weight, polyglue::Completion<int32_t> completion) override {
        weigh(Parcel{std::move(label), weight}).start(std::move(completion));
    }

    // The isolate is inside its call into C++ here, so C++ may call a synchronous Dart method before it waits for an async one.
    void pause(polyglue::Completion<int32_t> completion) override {
        const auto warehouse = polyglue::ServiceRegistry::get<Warehouse>();
        rest(warehouse, warehouse->count()).start(std::move(completion));
    }

   private:
    static inline std::atomic<int32_t> storedOpened{0};

    static polyglue::Task<Parcel> fetch(std::string name) {
        const auto warehouse = polyglue::ServiceRegistry::get<Warehouse>();
        auto parcel = co_await warehouse->fetch(std::move(name));
        parcel.weight *= 2;
        co_return parcel;
    }

    static polyglue::Task<int32_t> weigh(Parcel parcel) {
        const auto warehouse = polyglue::ServiceRegistry::get<Warehouse>();
        co_return co_await warehouse->weigh(std::move(parcel));
    }

    static polyglue::Task<int32_t> rest(std::shared_ptr<Warehouse> warehouse, int32_t count) {
        co_await warehouse->rest();
        co_return count;
    }
};

}  // namespace app::courier

#endif
