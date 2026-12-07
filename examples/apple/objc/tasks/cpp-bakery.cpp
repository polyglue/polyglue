#include "cpp-bakery.hpp"

#include "cpp-receipt.hpp"

#include <memory>
#include <polyglue/runtime-error.hpp>
#include <polyglue/service-registry.hpp>
#include <utility>

std::shared_ptr<objc_tasks::Bakery> objc_tasks::Bakery::shared() {
    static const auto instance = Bakery::wrap(std::make_shared<fixture::CppBakery>());
    return instance;
}

namespace fixture {

void CppBakery::count(objc_tasks::Order order, polyglue::Completion<int32_t> completion) {
    (void)completion.complete(order.size * 2);
}

void CppBakery::repeat(objc_tasks::Order order, polyglue::Completion<objc_tasks::Order> completion) {
    order.name += "!";
    order.size += 1;
    (void)completion.complete(order);
}

void CppBakery::reset(polyglue::Completion<void> completion) {
    (void)completion.complete();
}

void CppBakery::find(std::string name, polyglue::Completion<std::optional<std::string>> completion) {
    if (name == "none") {
        (void)completion.complete(std::optional<std::string>());
        return;
    }

    (void)completion.complete(std::optional<std::string>("found " + name));
}

void CppBakery::open(std::string name, polyglue::Completion<std::shared_ptr<objc_tasks::Receipt>> completion) {
    std::shared_ptr<objc_tasks::Receipt> receipt = std::make_shared<CppReceipt>("receipt " + name);
    (void)completion.complete(std::move(receipt));
}

void CppBakery::flag(bool on, polyglue::Completion<bool> completion) {
    (void)completion.complete(!on);
}

void CppBakery::refuse(polyglue::Completion<int32_t> completion) {
    (void)completion.fail(polyglue::Status::InvalidState, "The bakery is closed");
}

int32_t CppBakery::progress(int32_t steps, objc_tasks::Progress report) {
    for (int32_t step = 1; step <= steps; ++step) {
        report(step, steps);
    }

    return steps;
}

void CppBakery::keep(objc_tasks::Progress report) {
    const std::lock_guard lock(storedLock);
    storedReport = std::move(report);
}

int32_t CppBakery::fire(int32_t done) {
    objc_tasks::Progress report;

    {
        const std::lock_guard lock(storedLock);
        report = storedReport;
    }

    report(done, 100);
    return done;
}

// A one-shot block runs once during the call, and a second call is rejected.
int32_t CppBakery::once(objc_tasks::Progress report) {
    report(1, 1);

    try {
        report(2, 1);
    } catch (const polyglue::RuntimeError&) {
        return 1;
    }

    return 0;
}

std::string CppBakery::apply(objc_tasks::Transform transform, std::string text) {
    return transform(std::move(text)) + "|";
}

int32_t CppBakery::visit(std::shared_ptr<objc_tasks::Taster> taster) {
    objc_tasks::Step step = [](int32_t index) { return index * 10; };
    return taster->taste(step, 3);
}

// The Objective-C baker completes on its own queue, and each failure it reports reaches C++ with its status.
int32_t CppBakery::serve() {
    const auto baker = polyglue::ServiceRegistry::get<objc_tasks::Baker>();
    const objc_tasks::Order order{"a", 3};

    if (baker->bake(order).get() != 6 || baker->label(order).get() != "label a" || baker->maybe("x").get() != std::optional<std::string>("x?") || baker->maybe("none").get().has_value() || baker->ready(true).get()) {
        return -1;
    }

    try {
        (void)baker->maybe("drop").get();
        return -2;
    } catch (const polyglue::RuntimeError& error) {
        if (error.status() != polyglue::Status::ProviderFailed) {
            return -3;
        }
    }

    try {
        baker->reset().get();
        return -4;
    } catch (const polyglue::RuntimeError& error) {
        if (error.status() != polyglue::Status::InvalidState) {
            return -5;
        }
    }

    return 7;
}

}  // namespace fixture
