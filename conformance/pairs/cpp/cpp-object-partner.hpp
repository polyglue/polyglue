#ifndef CONFORMANCE_PAIRS_CPP_OBJECT_PARTNER_HPP
#define CONFORMANCE_PAIRS_CPP_OBJECT_PARTNER_HPP

#include <exception>
#include <memory>
#include <string>
#include <thread>
#include <utility>

#include "cpp-counter.hpp"
#include "cpp-named-counter.hpp"
#include "pairs.hpp"

namespace conformance::pairs {

// The partner that C++ implements for interface references and callbacks.
class CppObjectPartner final : public ObjectPartner {
   public:
    std::shared_ptr<Counter> createCounter(std::string label, int32_t start) override {
        return std::make_shared<CppCounter>(std::move(label), start);
    }

    std::shared_ptr<NamedCounter> createNamed(std::string label, std::string owner) override {
        return std::make_shared<CppNamedCounter>(std::move(label), std::move(owner));
    }

    std::shared_ptr<Counter> echoCounter(std::shared_ptr<Counter> counter) override {
        return counter;
    }

    std::shared_ptr<Counter> echoNamed(std::shared_ptr<NamedCounter> counter) override {
        return counter;
    }

    std::string useCounter(std::shared_ptr<Counter> counter, int32_t amount) override {
        const std::string label = counter->label();
        return label + ":" + std::to_string(counter->add(amount));
    }

    std::string useNamed(std::shared_ptr<NamedCounter> counter, int32_t amount) override {
        const std::string label = counter->label() + ":" + counter->owner();
        return label + ":" + std::to_string(counter->add(amount));
    }

    int32_t callScoped(Step step) override {
        const int32_t sum = step(1) + step(2) + step(3);
        storedLateStep = std::move(step);
        return sum;
    }

    bool refusesLateStep() override {
        return refuses(std::exchange(storedLateStep, nullptr));
    }

    void keep(Step step) override {
        storedStep = std::move(step);
    }

    int32_t callKept(int32_t value) override {
        return storedStep(value);
    }

    void forget() override {
        storedStep = nullptr;
    }

    bool callOnce(Step step, int32_t value) override {
        step(value);
        return refuses(step);
    }

    int32_t callFromThread(Step step, int32_t value) override {
        int32_t answer = 0;
        std::exception_ptr failure;
        // clang-format off
        std::thread worker([&] {
            try {
                answer = step(value);
            } catch (...) {
                failure = std::current_exception();
            }
        });
        // clang-format on
        worker.join();

        if (failure) {
            std::rethrow_exception(failure);
        }

        return answer;
    }

    Step createStep(int32_t amount) override {
        return [amount](int32_t value) { return value + amount; };
    }

   private:
    static bool refuses(const Step& step) {
        try {
            step(1);
        } catch (const polyglue::RuntimeError&) {
            return true;
        }

        return false;
    }

    Step storedStep;
    Step storedLateStep;
};

}  // namespace conformance::pairs

#endif
