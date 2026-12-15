#ifndef APP_LEDGER_CPP_SCHEDULER_HPP
#define APP_LEDGER_CPP_SCHEDULER_HPP

#include <cstdint>
#include <ledger.hpp>
#include <map>
#include <memory>
#include <optional>
#include <polyglue/runtime-error.hpp>
#include <polyglue/status.hpp>
#include <string>
#include <utility>
#include <variant>
#include <vector>

#include "cpp-stamp.hpp"

namespace app::ledger {

// Calls the C# functions it receives within their declared lifetimes, and keeps only the retained one.
class CppScheduler final : public Scheduler {
   public:
    std::string inspect(Inspect inspect) override {
        return inspect(std::make_shared<CppStamp>("paid"));
    }

    std::string carve(Carve carve) override {
        return carve("void")->mark();
    }

    int32_t survey(int32_t count, Survey survey) override {
        return survey(count, [](int32_t done, int32_t total) { return done < total; });
    }

    std::string seal(Envelope envelope) override {
        const auto sealed = envelope.caption("a") + (envelope.spare ? (*envelope.spare)("b") : "");
        storedEnvelope = std::move(envelope);
        return sealed;
    }

    std::string reseal(std::string title) override { return storedEnvelope ? storedEnvelope->caption(title) : ""; }

    Envelope envelope(std::string prefix) override {
        return Envelope{"cpp", [prefix](std::string title) { return prefix + title; }, [](std::string title) { return title + "?"; }};
    }

    std::string stamp(Seal seal) override {
        std::string stamped;

        if (const auto* plain = std::get_if<Seal::Plain>(&seal.value)) {
            stamped = plain->value;
        } else if (const auto* caption = std::get_if<Seal::Captioned>(&seal.value)) {
            stamped = caption->value("a");
        } else if (const auto* spare = std::get_if<Seal::Spare>(&seal.value)) {
            stamped = spare->value ? (*spare->value)("s") : "-";
        } else if (const auto* many = std::get_if<Seal::Many>(&seal.value)) {
            stamped = stack(many->value);
        }

        storedSeal = std::move(seal);
        return stamped;
    }

    std::string restamp(std::string title) override {
        const auto* caption = storedSeal ? std::get_if<Seal::Captioned>(&storedSeal->value) : nullptr;
        return caption != nullptr ? caption->value(title) : "";
    }

    Seal sealOf(std::string prefix) override {
        return Seal{Seal::Captioned{[prefix](std::string title) { return prefix + title; }}};
    }

    std::string board(std::map<std::string, Caption> captions) override {
        std::string boarded;

        for (const auto& [key, caption] : captions) {
            boarded += caption(key);
        }

        return boarded;
    }

    std::map<std::string, Caption> boards(std::vector<std::string> prefixes) override {
        std::map<std::string, Caption> boards;

        for (const auto& prefix : prefixes) {
            boards.emplace(prefix, [prefix](std::string title) { return prefix + title; });
        }

        return boards;
    }

    std::string stack(std::vector<Caption> captions) override {
        std::string stacked;

        for (const auto& caption : captions) {
            stacked += caption("x");
        }

        return stacked;
    }

    std::vector<Caption> captions(std::vector<std::string> prefixes) override {
        std::vector<Caption> captions;

        for (const auto& prefix : prefixes) {
            captions.push_back([prefix](std::string title) { return prefix + title; });
        }

        return captions;
    }

    polyglue::Result<Caption, Refusal> attempt(std::string prefix) override {
        if (prefix.empty()) {
            return polyglue::Result<Caption, Refusal>::failure(Refusal::Overdrawn);
        }

        return polyglue::Result<Caption, Refusal>::success([prefix](std::string title) { return prefix + title; });
    }

    std::string brand(Brand brand) override {
        const auto caption = brand("#");
        return caption("a") + caption("b");
    }

    int32_t maybe(int32_t count, std::optional<Progress> progress) override {
        if (!progress) {
            return -1;
        }

        int32_t accepted = 0;

        for (int32_t done = 1; done <= count; ++done) {
            accepted += (*progress)(done, count) ? 1 : 0;
        }

        return accepted;
    }

    Progress pacer(int32_t step) override {
        return [step](int32_t done, int32_t total) { return done + step <= total; };
    }

    int32_t run(int32_t steps, Progress progress) override {
        int32_t done = 0;

        while (done < steps && progress(done + 1, steps)) {
            ++done;
        }

        return done;
    }

    void keep(Progress progress) override { kept = std::move(progress); }

    bool fire(int32_t done) override { return kept(done, done); }

    // A one-shot caption admits one call, so the second call reports InvalidState.
    std::string once(Caption caption, std::string title) override {
        auto first = caption(title);

        try {
            (void)caption(title);
            return "called twice";
        } catch (const polyglue::RuntimeError& error) {
            return error.status() == polyglue::Status::InvalidState ? first : "unexpected status";
        }
    }

    void escape(Progress progress) override { escaped = std::move(progress); }

    // A scoped callback kept past its call is stale, so calling it reports the status instead of reaching C#.
    int32_t late() override {
        try {
            (void)escaped(1, 1);
            return 0;
        } catch (const polyglue::RuntimeError& error) {
            return static_cast<int32_t>(error.status());
        }
    }

   private:
    Progress kept;
    Progress escaped;
    std::optional<Envelope> storedEnvelope;
    std::optional<Seal> storedSeal;
};

}  // namespace app::ledger

#endif
