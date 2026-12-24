#pragma once

#include <memory>
#include <optional>
#include <string>
#include <thread>
#include <utility>
#include <vector>

#include "cancellation-warning.hpp"
#include "clinic.hpp"

namespace clinic {

// Reads the token of a checkup, keeps a slow treatment pending with its token until Dart cancels it or the check drops it, and hands a Dart nurse tokens it cancels later and calls the nurse when Dart cancels.
class CppClinic final : public Clinic::Provider {
   public:
    CppClinic() = default;
    CppClinic(const CppClinic&) = delete;
    CppClinic& operator=(const CppClinic&) = delete;

    ~CppClinic() override {
        for (auto& worker : workers) {
            worker.join();
        }
    }

    std::string checkup(std::string name, polyglue::CancellationToken cancellation) override {
        return cancellation.requested() ? "late " + name : "checked " + name;
    }

    void treat(std::string name, polyglue::CancellationToken cancellation, polyglue::Completion<std::string> completion) override {
        if (name != "slow") {
            (void)completion.complete("treated " + name);
            return;
        }

        token.emplace(std::move(cancellation));
        pending.emplace(std::move(completion));
    }

    bool waiting() override {
        return pending.has_value();
    }

    void drop() override {
        if (pending) {
            (void)pending->complete(std::string("dropped"));
        }

        pending.reset();
        token.reset();
    }

    std::string consult(std::shared_ptr<Nurse> nurse) override {
        polyglue::CancellationSource source;
        auto answer = nurse->triage("rex", source.token());
        source.cancel();
        return answer;
    }

    // The nurse answers on the isolate, so a worker thread waits for it while the isolate stays free.
    void page(std::shared_ptr<Nurse> nurse, polyglue::Completion<std::string> completion) override {
        workers.emplace_back([nurse = std::move(nurse), completion = std::move(completion)]() mutable {
            polyglue::CancellationSource source;
            auto answer = nurse->watch("max", source.token()).get();
            source.cancel();
            (void)completion.complete(std::move(answer));
        });
    }

    void warn(std::shared_ptr<Nurse> nurse, polyglue::CancellationToken cancellation) override {
        warning = std::make_unique<CancellationWarning>(std::move(nurse), std::move(cancellation));
    }

    std::string warned() override {
        const auto ended = std::exchange(warning, nullptr);
        return ended == nullptr ? std::string() : ended->text();
    }

   private:
    std::unique_ptr<CancellationWarning> warning;
    std::vector<std::thread> workers;
    std::optional<polyglue::CancellationToken> token;
    std::optional<polyglue::Completion<std::string>> pending;
};

}  // namespace clinic
