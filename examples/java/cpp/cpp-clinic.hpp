#ifndef POLYGLUE_EXAMPLE_CPP_CLINIC_HPP
#define POLYGLUE_EXAMPLE_CPP_CLINIC_HPP

#include <cstdint>
#include <ledger/Clinic.hpp>
#include <ledger/Kennel.hpp>
#include <optional>
#include <string>
#include <thread>
#include <utility>
#include <vector>

namespace app::ledger {

// Keeps a slow treatment pending until the check drops it, and completes rounds with a stream.
class CppClinic final : public Clinic {
   public:
    using Rounds = decltype(std::declval<Kennel&>().names());

    CppClinic() = default;
    CppClinic(const CppClinic&) = delete;
    CppClinic& operator=(const CppClinic&) = delete;

    ~CppClinic() override {
        for (auto& worker : storedWorkers) {
            worker.join();
        }
    }

    void treat(std::string name, polyglue::Completion<std::string> completion) override {
        if (name != "slow") {
            (void)completion.complete("treated " + name);
            return;
        }

        storedPending.emplace(std::move(completion));
    }

    bool waiting() override {
        return storedPending.has_value();
    }

    void drop() override {
        if (storedPending) {
            (void)storedPending->complete(std::string("dropped"));
        }

        storedPending.reset();
    }

    // Completes with a stream whose rounds a worker thread sends as Java asks for them.
    void rounds(std::int32_t count, polyglue::Completion<Rounds> completion) override {
        auto [producer, source] = Rounds::create(2);

        storedWorkers.emplace_back([count, producer = std::move(producer)]() mutable {
            for (std::int32_t index = 0; index < count; ++index) {
                if (producer.send("round " + std::to_string(index)) != polyglue::Status::Ok) {
                    return;
                }
            }

            (void)producer.end();
        });

        (void)completion.complete(std::move(source));
    }

   private:
    std::vector<std::thread> storedWorkers;
    std::optional<polyglue::Completion<std::string>> storedPending;
};

}  // namespace app::ledger

#endif
