#include <cstdint>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <utility>
#include <variant>
#include <vector>

#include "callbacks.hpp"
#include "cpp-receipt.hpp"

namespace app::callbacks::example {

// Drives a Swift uploader with C++ lambdas and reports the first broken expectation.
class UploaderChecks {
   public:
    static std::string run(const std::shared_ptr<app::callbacks::Uploader>& uploader) {
        auto calls = std::make_shared<int64_t>(0);
        const auto sent = uploader->send(5, [calls](int64_t done, int64_t total) { return ++*calls < 3 && done <= total; });

        if (sent != 2 || *calls != 3) {
            return "scoped progress stopped at " + std::to_string(sent);
        }

        uploader->keep([calls](int64_t done, int64_t) { return ++*calls > 3 && done == 7; });

        if (!uploader->fire(7)) {
            return "retained progress was not kept";
        }

        const auto named = uploader->name([](std::string value) { return value + "!"; }, "go");

        if (named != "go!") {
            return "one-shot label returned " + named;
        }

        const auto settled = uploader->settle(3, [](int64_t total) { return std::make_shared<CppReceipt>(total * 2); });

        if (settled != 6) {
            return "issued receipt read " + std::to_string(settled);
        }

        // C++ owns the label a Swift uploader returns, so it works after the call and through a copy.
        const auto tag = uploader->tagger("#");
        const auto copied = tag;
        const auto tagged = tag("a") + copied("b");

        if (tagged != "#a#b") {
            return "returned label gave " + tagged;
        }

        // A Swift uploader takes an absent and a present optional label.
        const auto relabeled = uploader->relabel("x", std::nullopt) + uploader->relabel("y", [](std::string value) { return value + "?"; });

        if (relabeled != "xy?") {
            return "optional label gave " + relabeled;
        }

        // A Swift uploader keeps a retained optional lambda after the call until it forgets it.
        uploader->follow([](int64_t done, int64_t) { return done == 4; });

        if (!uploader->fire(4)) {
            return "followed progress did not fire";
        }

        uploader->follow(std::nullopt);

        // A Swift uploader calls a C++ survey lambda with a Swift progress closure, and a C++ brand lambda that returns a C++ label.
        // clang-format off
        const auto surveyed = uploader->survey(4, [](int64_t size, app::callbacks::Progress progress) {
            int64_t accepted = 0;

            for (int64_t done = 1; done <= size; ++done) {
                accepted += progress(done, size) ? 1 : 0;
            }

            return accepted;
        });
        // clang-format on

        if (surveyed != 2) {
            return "survey counted " + std::to_string(surveyed);
        }

        const auto branded = uploader->brand([](std::string prefix) { return [prefix](std::string value) { return prefix + value; }; });

        if (branded != "<x") {
            return "brand gave " + branded;
        }

        // C++ reads Swift labels inside a parcel, a list and a result, and hands Swift a parcel of C++ labels that it keeps.
        const auto parcel = uploader->parcel("s");
        const auto labels = uploader->labels({"a", "b"});
        const auto attempted = uploader->attempt("t");
        const auto refused = uploader->attempt("");
        const auto wrapped = uploader->wrap(app::callbacks::Parcel{"cpp", [](std::string value) { return value + "!"; }, std::nullopt});
        const auto read = parcel.label("x") + (parcel.spare ? (*parcel.spare)("y") : "") + labels[0]("x") + labels[1]("x") + attempted.value()("x");
        const auto gathered = read + wrapped + uploader->rewrap("z") + (refused.isSuccess() ? "" : "-");

        if (gathered != "sxy?axbxtxw!z!-") {
            return "parcels gave " + gathered;
        }

        // C++ reads Swift labels inside a variant and a map, and hands Swift C++ labels in both.
        const auto tagOf = uploader->tagOf("v");
        const auto* namedTag = std::get_if<app::callbacks::Tag::Named>(&tagOf.value);
        const auto boards = uploader->boards({"m", "n"});
        const auto board = uploader->board({{"b", [](std::string value) { return value + "2"; }}, {"a", [](std::string value) { return value + "1"; }}});
        const auto keyed = (namedTag != nullptr ? namedTag->value("x") : "") + uploader->tag(app::callbacks::Tag{app::callbacks::Tag::Named{[](std::string value) { return value + "#"; }}}) + uploader->tag(app::callbacks::Tag{app::callbacks::Tag::Plain{"p"}}) + boards.at("m")("x") + boards.at("n")("x") + board;

        if (keyed != "vxt#mxnxk1k2") {
            return "variants and maps gave " + keyed;
        }

        auto steps = std::make_shared<std::string>();
        // clang-format off
        const auto pushed = uploader->push(3, [steps](int64_t done, int64_t) {
            *steps += std::to_string(done);
            return done < 2;
        }).get();
        // clang-format on

        if (pushed != 1 || *steps != "12") {
            return "async progress stopped at " + std::to_string(pushed);
        }

        // C++ owns the Swift closures async Swift operations complete with and lends them a one-shot and an optional C++ callback until each operation completes.
        const auto pace = uploader->pacing(2).get();
        const auto lineup = uploader->lineup({"a", "b"}).get();
        const auto later = uploader->nameLater([](std::string value) { return "<" + value + ">"; }, "file").get();
        const auto probed = std::to_string(uploader->probe(4, std::nullopt).get()) + "," + std::to_string(uploader->probe(4, [](int64_t done, int64_t) { return done % 2 == 1; }).get());
        const auto awaited = std::string(pace(1, 3) && !pace(2, 3) ? "pacing" : "no pacing") + "," + (lineup.size() == 2 && lineup[0]("x") == "ax" && lineup[1]("x") == "bx" ? "lineup" : "no lineup") + "," + later + "," + probed;

        if (awaited != "pacing,lineup,<file>,-1,2") {
            return "async callbacks gave " + awaited;
        }

        return "ok";
    }
};

}  // namespace app::callbacks::example

std::string app::callbacks::Checker::verify(std::shared_ptr<app::callbacks::Uploader> uploader) {
    return app::callbacks::example::UploaderChecks::run(uploader);
}

int64_t app::callbacks::Checker::weigh(std::shared_ptr<app::callbacks::Uploader> uploader, polyglue::WeakRef<app::callbacks::Receipt> receipt) {
    return uploader->weigh(std::move(receipt));
}

app::callbacks::Watch app::callbacks::Checker::rewatch(std::shared_ptr<app::callbacks::Uploader> uploader, app::callbacks::Watch watch) {
    return uploader->rewatch(std::move(watch));
}

app::callbacks::Crowd app::callbacks::Checker::relayCrowd(std::shared_ptr<app::callbacks::Uploader> uploader, app::callbacks::Crowd crowd) {
    return uploader->regroup(std::move(crowd));
}

// The Swift uploader reverses the line, keeps the rooms that start with a vowel and names the first receipt, and C++ answers with the ones it still reaches.
std::vector<polyglue::WeakRef<app::callbacks::Receipt>> app::callbacks::Checker::roster(std::shared_ptr<app::callbacks::Uploader> uploader, std::vector<polyglue::WeakRef<app::callbacks::Receipt>> receipts, std::map<std::string, polyglue::WeakRef<app::callbacks::Receipt>> named) {
    auto lined = uploader->line(receipts);
    const auto kept = uploader->rooms(std::move(named));
    const auto first = uploader->first(std::move(receipts));
    std::vector<polyglue::WeakRef<app::callbacks::Receipt>> reached;

    if (first.isSuccess() && first.value().lock()) {
        reached.push_back(first.value());
    }

    for (auto& receipt : lined) {
        if (receipt.lock()) {
            reached.push_back(std::move(receipt));
        }
    }

    for (const auto& [name, receipt] : kept) {
        if (receipt.lock()) {
            reached.push_back(receipt);
        }
    }

    return reached;
}
