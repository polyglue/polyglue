#ifndef POLYGLUE_EXAMPLE_CPP_PACKER_HPP
#define POLYGLUE_EXAMPLE_CPP_PACKER_HPP

#include <cstdint>
#include <map>
#include <memory>
#include <optional>
#include <polyglue/runtime-error.hpp>
#include <string>
#include <utility>
#include <variant>
#include <vector>

#include "cpp-recorder.hpp"
#include "ledger.hpp"

namespace app::ledger {

// Calls the Java lambdas it receives within their declared lifetimes, keeps only the retained one, and drives a Java sorter with C++ lambdas.
class CppPacker final : public Packer {
   public:
    int32_t pack(int32_t count, Progress progress) override {
        int32_t done = 0;

        while (done < count && progress(done + 1, count)) {
            ++done;
        }

        return done;
    }

    void keep(Progress progress) override {
        storedKept = std::move(progress);
    }

    bool fire(int32_t done) override {
        return storedKept(done, done);
    }

    void forget() override {
        storedKept = nullptr;
    }

    // A one-shot label admits one call, so the second call reports InvalidState.
    std::string once(Label label, std::string text) override {
        auto first = label(text);

        try {
            (void)label(text);
            return "invoked twice";
        } catch (const polyglue::RuntimeError& error) {
            return error.status() == polyglue::Status::InvalidState ? first : "unexpected status";
        }
    }

    // Passes C++ lambdas to a Java sorter as scoped callbacks and reports the first broken expectation.
    std::string check(std::shared_ptr<Sorter> sorter) override {
        auto calls = std::make_shared<int32_t>(0);
        // clang-format off
        const auto sorted = sorter->sort(5, [calls](int32_t done, int32_t total) { return ++*calls < 3 && done <= total; });
        // clang-format on

        if (sorted != 2 || *calls != 3) {
            return "scoped progress stopped at " + std::to_string(sorted);
        }

        // clang-format off
        const auto named = sorter->name([](std::string value) { return value + "!"; }, "go");
        // clang-format on

        if (named != "go!") {
            return "scoped label returned " + named;
        }

        const auto hired = sorter->hire([](const std::string&) { return std::make_shared<CppRecorder>(); });

        if (hired != 5) {
            return "hired notifier answered " + std::to_string(hired);
        }

        // C++ owns the label a Java sorter returns, so it works after the call and through a copy.
        const auto tag = sorter->tagger("#");
        const auto copied = tag;
        const auto tagged = tag("a") + copied("b");
        if (tagged != "#a#b") {
            return "returned label gave " + tagged;
        }

        // A Java sorter takes an absent and a present optional label.
        const auto relabeled = sorter->relabel("x", std::nullopt) + sorter->relabel("y", [](std::string value) { return value + "?"; });
        if (relabeled != "xy?") {
            return "optional label gave " + relabeled;
        }

        // A Java sorter calls a C++ survey lambda with a Java progress lambda, and a C++ brand lambda that returns a C++ label.
        // clang-format off
        const auto surveyed = sorter->survey(4, [](int32_t count, Progress progress) {
            int32_t accepted = 0;

            for (int32_t done = 1; done <= count; ++done) {
                accepted += progress(done, count) ? 1 : 0;
            }

            return accepted;
        });
        // clang-format on

        if (surveyed != 2) {
            return "survey counted " + std::to_string(surveyed);
        }

        const auto branded = sorter->brand([](std::string prefix) { return [prefix](std::string value) { return prefix + value; }; });

        if (branded != "<x") {
            return "brand gave " + branded;
        }

        // C++ reads Java labels inside a parcel, a list and a result, and hands Java a parcel of C++ labels that it keeps.
        const auto parcel = sorter->parcel("j");
        const auto labels = sorter->labels({"a", "b"});
        const auto attempted = sorter->attempt("t");
        const auto declined = sorter->attempt("");
        const auto wrapped = sorter->wrap(Parcel{"cpp", [](std::string value) { return value + "!"; }, std::nullopt});
        const auto read = parcel.label("x") + (parcel.spare ? (*parcel.spare)("y") : "") + labels[0]("x") + labels[1]("x") + attempted.value()("x");
        const auto gathered = read + wrapped + sorter->rewrap("z") + (declined.isSuccess() ? "" : "-");
        if (gathered != "jxy?axbxtxw!z!-") {
            return "parcels gave " + gathered;
        }

        // C++ reads Java labels inside a variant and a map, and hands Java C++ labels in both.
        const auto tagOf = sorter->tagOf("v");
        const auto* namedTag = std::get_if<Tag::Named>(&tagOf.value);
        const auto boards = sorter->boards({"m", "n"});
        const auto board = sorter->board({{"b", [](std::string value) { return value + "2"; }}, {"a", [](std::string value) { return value + "1"; }}});
        const auto keyed = (namedTag != nullptr ? namedTag->value("x") : "") + sorter->tag(Tag{Tag::Named{[](std::string value) { return value + "#"; }}}) + sorter->tag(Tag{Tag::Plain{"p"}}) + boards.at("m")("x") + boards.at("n")("x") + board;
        return keyed == "vxt#mxnxk1k2" ? "ok" : "variants and maps gave " + keyed;
    }

    int32_t reach(Reach reach) override {
        return reach(std::make_shared<CppRecorder>());
    }

    int32_t make(Make make) override {
        return make("audit")->deliver("hello");
    }

    int32_t survey(int32_t count, Survey survey) override {
        return survey(count, [](int32_t done, int32_t total) { return done < total; });
    }

    std::string wrap(Parcel parcel) override {
        const auto wrapped = parcel.label("a") + (parcel.spare ? (*parcel.spare)("b") : "");
        storedParcel = std::move(parcel);
        return wrapped;
    }

    std::string rewrap(std::string text) override { return storedParcel ? storedParcel->label(text) : ""; }

    Parcel parcel(std::string prefix) override {
        return Parcel{"cpp", [prefix](std::string value) { return prefix + value; }, [](std::string value) { return value + "?"; }};
    }

    std::string tag(Tag tag) override {
        std::string tagged;

        if (const auto* plain = std::get_if<Tag::Plain>(&tag.value)) {
            tagged = plain->value;
        } else if (const auto* named = std::get_if<Tag::Named>(&tag.value)) {
            tagged = named->value("a");
        } else if (const auto* spare = std::get_if<Tag::Spare>(&tag.value)) {
            tagged = spare->value ? (*spare->value)("s") : "-";
        } else if (const auto* many = std::get_if<Tag::Many>(&tag.value)) {
            tagged = tally(many->value);
        }

        storedTag = std::move(tag);
        return tagged;
    }

    std::string retag(std::string text) override {
        const auto* named = storedTag ? std::get_if<Tag::Named>(&storedTag->value) : nullptr;
        return named != nullptr ? named->value(text) : "";
    }

    Tag tagOf(std::string prefix) override {
        return Tag{Tag::Named{[prefix](std::string value) { return prefix + value; }}};
    }

    std::string board(std::map<std::string, Label> labels) override {
        std::string boarded;

        for (const auto& [key, label] : labels) {
            boarded += label(key);
        }

        return boarded;
    }

    std::map<std::string, Label> boards(std::vector<std::string> prefixes) override {
        std::map<std::string, Label> boards;

        for (const auto& prefix : prefixes) {
            boards.emplace(prefix, [prefix](std::string value) { return prefix + value; });
        }

        return boards;
    }

    std::string tally(std::vector<Label> labels) override {
        std::string tallied;

        for (const auto& label : labels) {
            tallied += label("x");
        }

        return tallied;
    }

    std::vector<Label> labels(std::vector<std::string> prefixes) override {
        std::vector<Label> labels;

        for (const auto& prefix : prefixes) {
            labels.push_back([prefix](std::string value) { return prefix + value; });
        }

        return labels;
    }

    polyglue::Result<Label, Decline> attempt(std::string prefix) override {
        if (prefix.empty()) {
            return polyglue::Result<Label, Decline>::failure(Decline::Blocked);
        }

        return polyglue::Result<Label, Decline>::success([prefix](std::string value) { return prefix + value; });
    }

    std::string brand(Brand brand) override {
        const auto label = brand("#");
        return label("a") + label("b");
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

   private:
    Progress storedKept;
    std::optional<Parcel> storedParcel;
    std::optional<Tag> storedTag;
};

}  // namespace app::ledger

#endif
