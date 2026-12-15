#ifndef TASKS_CPP_POST_OFFICE_HPP
#define TASKS_CPP_POST_OFFICE_HPP

#include <atomic>
#include <cstdint>
#include <map>
#include <memory>
#include <optional>
#include <polyglue/data-ref.hpp>
#include <polyglue/service-registry.hpp>
#include <span>
#include <string>
#include <tasks.hpp>
#include <tuple>
#include <utility>
#include <variant>
#include <vector>

#include "cpp-stamp.hpp"

namespace app::tasks {

// The post office completes some operations at once and keeps others until flush. It calls the JavaScript courier asynchronously and the callbacks JavaScript passes.
class CppPostOffice final : public PostOffice::Provider {
   public:
    CppPostOffice() noexcept {
        ++storedOpened;
    }

    // The post offices C++ has opened, so a check can prove that shared() opens one post office and create() opens a new one each time.
    static int32_t opened() noexcept {
        return storedOpened.load();
    }

    void twice(int64_t value, polyglue::Completion<int64_t> completion) override {
        (void)completion.complete(value * 2);
    }

    void describe(Parcel parcel, polyglue::Completion<std::string> completion) override {
        (void)completion.complete(parcel.name + ":" + std::to_string(parcel.size));
    }

    void later(int32_t value, polyglue::Completion<int32_t> completion) override {
        storedPending.emplace_back(value, std::move(completion));
    }

    void refuse(polyglue::Completion<void> completion) override {
        (void)completion.fail(polyglue::Status::InvalidState, "The post office is closed");
    }

    // Completes every pending operation with its value plus one, in the order they started.
    int32_t flush() override {
        auto pending = std::move(storedPending);
        storedPending.clear();

        for (auto& [value, completion] : pending) {
            (void)completion.complete(value + 1);
        }

        return static_cast<int32_t>(pending.size());
    }

    void send(Parcel parcel, int32_t code) override {
        const auto courier = polyglue::ServiceRegistry::get<Courier>();
        storedDelivery.emplace(courier->deliver(std::move(parcel)));
        storedCheck.emplace(courier->check(code));
    }

    // A courier passed as a reference stays with the post office until its delivery is collected.
    void dispatch(std::shared_ptr<Courier> courier, Parcel parcel) override {
        storedDelivery.emplace(courier->deliver(std::move(parcel)));
        storedCourier = std::move(courier);
    }

    std::shared_ptr<Courier> forward(std::shared_ptr<Courier> courier) override {
        return courier;
    }

    // Completes with a slice of the photo JavaScript passed, which shares its bytes.
    void develop(polyglue::DataRef photo, polyglue::Completion<polyglue::DataRef> completion) override {
        (void)completion.complete(photo.slice(1, photo.size() - 1));
    }

    void album(Proof proof, polyglue::Completion<std::vector<Proof>> completion) override {
        Proof copy{proof.photo.slice(1, proof.photo.size() - 1), proof.caption + " copy"};
        (void)completion.complete(std::vector<Proof>{std::move(proof), std::move(copy)});
    }

    void mountWith(std::shared_ptr<Lab> lab) override {
        const std::vector<std::uint8_t> dawn{7};
        const std::vector<std::uint8_t> dusk{8, 9};
        storedMount.emplace(lab->mount({Proof{polyglue::DataRef::copy(dawn), "dawn"}, Proof{polyglue::DataRef::copy(dusk), "dusk"}}));
        storedMounter = std::move(lab);
    }

    void tally(int32_t steps, Progress progress, polyglue::Completion<int32_t> completion) override {
        storedTally.emplace(steps, std::move(progress), std::move(completion));
    }

    // Calls the kept progress function for each step, after the call that started the tally returned, and completes the tally with the steps done.
    int32_t settle() override {
        if (!storedTally) {
            throw polyglue::RuntimeError(polyglue::Status::NotReady);
        }

        auto [steps, progress, completion] = std::move(*storedTally);
        storedTally.reset();
        int32_t done = 0;

        while (done < steps && progress(done + 1, steps)) {
            ++done;
        }

        (void)completion.complete(done);
        return done;
    }

    void traceWith(std::shared_ptr<Tracer> tracer) override {
        storedSteps.clear();
        // clang-format off
        storedTrace.emplace(tracer->trace(3, [this](int32_t done, int32_t) {
            storedSteps += std::to_string(done);
            return done < 2;
        }));
        // clang-format on
        storedTracer = std::move(tracer);
    }

    std::string inspect(Inspect inspect) override {
        return inspect(std::make_shared<CppStamp>("paid"));
    }

    std::string carve(Carve carve) override {
        return carve("void")->mark();
    }

    Progress pacer(int32_t step) override {
        return [step](int32_t done, int32_t total) { return done + step <= total; };
    }

    // C++ owns the label a JavaScript tracer returns, so it works after the call and through a copy.
    std::string taggedWith(std::shared_ptr<Tracer> tracer) override {
        const auto tag = tracer->tagger("#");
        const auto copied = tag;
        return tag("a") + copied("b");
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

    // A JavaScript tracer takes an absent and a present optional label.
    std::string relabeledWith(std::shared_ptr<Tracer> tracer) override {
        return tracer->relabel("a", std::nullopt) + "," + tracer->relabel("b", [](std::string text) { return "[" + text + "]"; });
    }

    int32_t survey(int32_t count, Survey survey) override {
        return survey(count, [](int32_t done, int32_t total) { return done < total; });
    }

    std::string brand(Brand brand) override {
        const auto label = brand("#");
        return label("a") + label("b");
    }

    // A JavaScript tracer calls a C++ survey lambda with a JavaScript progress function, and a C++ brand lambda that returns a C++ label.
    std::string surveyedWith(std::shared_ptr<Tracer> tracer) override {
        // clang-format off
        const auto counted = tracer->survey(4, [](int32_t count, Progress progress) {
            int32_t accepted = 0;

            for (int32_t done = 1; done <= count; ++done) {
                accepted += progress(done, count) ? 1 : 0;
            }

            return accepted;
        });
        // clang-format on
        return std::to_string(counted) + "," + tracer->brand([](std::string prefix) { return [prefix](std::string text) { return prefix + text; }; });
    }

    std::string seal(Envelope envelope) override {
        const auto sealed = envelope.label("a") + (envelope.spare ? (*envelope.spare)("b") : "");
        storedEnvelope = std::move(envelope);
        return sealed;
    }

    std::string reseal(std::string text) override { return storedEnvelope ? storedEnvelope->label(text) : ""; }

    void pacing(int32_t step, polyglue::Completion<Progress> completion) override { (void)completion.complete(pacer(step)); }

    // The one-shot label admits one call, so the second call reports InvalidState.
    void name(Label label, std::string text, polyglue::Completion<std::string> completion) override {
        auto first = label(text);

        try {
            (void)label(text);
            (void)completion.complete(std::string("invoked twice"));
        } catch (const polyglue::RuntimeError& error) {
            (void)completion.complete(error.status() == polyglue::Status::InvalidState ? std::move(first) : std::string("unexpected status"));
        }
    }

    void probe(int32_t count, std::optional<Progress> progress, polyglue::Completion<int32_t> completion) override { (void)completion.complete(maybe(count, std::move(progress))); }

    void post(Envelope envelope, polyglue::Completion<std::string> completion) override {
        auto posted = envelope.label("a");
        storedEnvelope = std::move(envelope);
        (void)completion.complete(std::move(posted));
    }

    // The waiter's async operations run between awaits on the JavaScript side, so C++ keeps their pending results instead of blocking.
    void awaitWith(std::shared_ptr<Waiter> waiter) override {
        storedPacing.emplace(waiter->pacing(2));
        storedLineup.emplace(waiter->lineup({"a", "b"}));
        storedNamed.emplace(waiter->nameLater([](std::string text) { return "<" + text + ">"; }, "file"));
        storedAbsent.emplace(waiter->probe(4, std::nullopt));
        storedPresent.emplace(waiter->probe(4, [](int32_t done, int32_t) { return done % 2 == 1; }));
        storedWaiter = std::move(waiter);
    }

    // C++ owns the JavaScript functions the waiter completed with, and the one-shot and optional C++ callbacks it lent worked until each operation completed.
    std::string awaited() override {
        if (!storedPacing || !storedLineup || !storedNamed || !storedAbsent || !storedPresent || !storedPresent->await_ready()) {
            throw polyglue::RuntimeError(polyglue::Status::NotReady);
        }

        const auto pace = std::exchange(storedPacing, std::nullopt)->get();
        const auto lineup = std::exchange(storedLineup, std::nullopt)->get();
        const auto named = std::exchange(storedNamed, std::nullopt)->get();
        const auto probed = std::to_string(std::exchange(storedAbsent, std::nullopt)->get()) + "," + std::to_string(std::exchange(storedPresent, std::nullopt)->get());
        storedWaiter.reset();
        const auto lined = lineup.size() == 2 && lineup[0]("x") == "ax" && lineup[1]("x") == "bx";
        return std::string(pace(1, 3) && !pace(2, 3) ? "pacing" : "no pacing") + "," + (lined ? "lineup" : "no lineup") + "," + named + "," + probed;
    }

    Envelope envelope(std::string prefix) override {
        return Envelope{"cpp", [prefix](std::string text) { return prefix + text; }, [](std::string text) { return text + "?"; }};
    }

    std::string stack(std::vector<Label> labels) override {
        std::string stacked;

        for (const auto& label : labels) {
            stacked += label("x");
        }

        return stacked;
    }

    std::vector<Label> labels(std::vector<std::string> prefixes) override {
        std::vector<Label> labels;

        for (const auto& prefix : prefixes) {
            labels.push_back([prefix](std::string text) { return prefix + text; });
        }

        return labels;
    }

    polyglue::Result<Label, Refusal> attempt(std::string prefix) override {
        if (prefix.empty()) {
            return polyglue::Result<Label, Refusal>::failure(Refusal::Closed);
        }

        return polyglue::Result<Label, Refusal>::success([prefix](std::string text) { return prefix + text; });
    }

    // C++ reads JavaScript labels inside an envelope, a list and a result, and hands a JavaScript sealer an envelope of C++ labels that it keeps.
    std::string sealedWith(std::shared_ptr<Sealer> sealer) override {
        const auto envelope = sealer->envelope("j");
        const auto labels = sealer->labels({"a", "b"});
        const auto attempted = sealer->attempt("t");
        const auto refused = sealer->attempt("");
        const auto sealed = sealer->seal(Envelope{"cpp", [](std::string text) { return text + "!"; }, std::nullopt});
        const auto read = envelope.label("x") + (envelope.spare ? (*envelope.spare)("y") : "") + labels[0]("x") + labels[1]("x") + attempted.value()("x");
        return read + sealed + sealer->reseal("z") + (refused.isSuccess() ? "" : "-");
    }

    std::string mark(Mark mark) override {
        std::string marked;

        if (const auto* plain = std::get_if<Mark::Plain>(&mark.value)) {
            marked = plain->value;
        } else if (const auto* named = std::get_if<Mark::Named>(&mark.value)) {
            marked = named->value("a");
        } else if (const auto* spare = std::get_if<Mark::Spare>(&mark.value)) {
            marked = spare->value ? (*spare->value)("s") : "-";
        } else if (const auto* many = std::get_if<Mark::Many>(&mark.value)) {
            marked = stack(many->value);
        }

        storedMark = std::move(mark);
        return marked;
    }

    std::string remark(std::string text) override {
        const auto* named = storedMark ? std::get_if<Mark::Named>(&storedMark->value) : nullptr;
        return named != nullptr ? named->value(text) : "";
    }

    Mark markOf(std::string prefix) override {
        return Mark{Mark::Named{[prefix](std::string text) { return prefix + text; }}};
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
            boards.emplace(prefix, [prefix](std::string text) { return prefix + text; });
        }

        return boards;
    }

    std::string markedWith(std::shared_ptr<Sealer> sealer) override {
        const auto markOf = sealer->markOf("v");
        const auto* named = std::get_if<Mark::Named>(&markOf.value);
        const auto boards = sealer->boards({"m", "n"});
        const auto board = sealer->board({{"b", [](std::string text) { return text + "2"; }}, {"a", [](std::string text) { return text + "1"; }}});
        return (named != nullptr ? named->value("x") : "") + sealer->mark(Mark{Mark::Named{[](std::string text) { return text + "#"; }}}) + sealer->mark(Mark{Mark::Plain{"p"}}) + boards.at("m")("x") + boards.at("n")("x") + board;
    }

    std::string stampWith(std::shared_ptr<Tracer> tracer) override {
        return tracer->stamp([](std::string text) { return std::make_shared<CppStamp>(text + "!"); });
    }

    // The steps the tracer did and the steps it reported to the C++ callback.
    std::string traced() override {
        if (!storedTrace || !storedTrace->await_ready()) {
            throw polyglue::RuntimeError(polyglue::Status::NotReady);
        }

        auto trace = std::move(*storedTrace);
        storedTrace.reset();
        storedTracer.reset();
        return std::to_string(trace.get()) + ":" + storedSteps;
    }

    // The caption and bytes of the proof the lab mounted.
    std::string mounted() override {
        if (!storedMount || !storedMount->await_ready()) {
            throw polyglue::RuntimeError(polyglue::Status::NotReady);
        }

        auto mount = std::move(*storedMount);
        storedMount.reset();
        storedMounter.reset();
        const auto proof = mount.get();

        if (!proof) {
            return "none";
        }

        std::string result = proof->caption + ":";
        // clang-format off
        proof->photo.read([&](std::span<const std::uint8_t> bytes) {
            for (const auto byte : bytes) {
                result += std::to_string(byte);
            }
        });
        // clang-format on
        return result;
    }

    // Hands a JavaScript lab a shared photo to develop, and keeps the lab and the pending result until developed() reads it.
    void order(std::shared_ptr<Lab> lab) override {
        const std::vector<std::uint8_t> photo{5, 6};
        storedDevelopment.emplace(lab->develop(polyglue::DataRef::copy(photo)));
        storedLab = std::move(lab);
    }

    std::string developed() override {
        if (!storedDevelopment || !storedDevelopment->await_ready()) {
            throw polyglue::RuntimeError(polyglue::Status::NotReady);
        }

        auto development = std::move(*storedDevelopment);
        storedDevelopment.reset();
        storedLab.reset();
        std::string result;
        // clang-format off
        development.get().read([&](std::span<const std::uint8_t> bytes) {
            for (const auto byte : bytes) {
                result += std::to_string(byte);
            }
        });
        // clang-format on
        return result;
    }

    void greet(std::vector<Visit> visits, polyglue::Completion<std::optional<Visit>> completion) override {
        (void)completion.complete(visits.empty() ? std::optional<Visit>() : std::optional<Visit>(visits.back()));
    }

    void host(std::shared_ptr<Lab> lab, std::shared_ptr<Customer> customer) override {
        storedWelcome.emplace(lab->welcome(Visit{std::move(customer), "hi"}));
        storedHost = std::move(lab);
    }

    // The number of customers the lab answered with, times ten, plus the steps the first one accepts.
    int32_t welcomed() override {
        if (!storedWelcome || !storedWelcome->await_ready()) {
            throw polyglue::RuntimeError(polyglue::Status::NotReady);
        }

        auto welcome = std::move(*storedWelcome);
        storedWelcome.reset();
        storedHost.reset();
        const auto customers = welcome.get();
        return static_cast<int32_t>(customers.size()) * 10 + customers.front()->watch([](int32_t done, int32_t) { return done < 2; });
    }

    std::string collect() override {
        if (!storedDelivery || !storedDelivery->await_ready()) {
            throw polyglue::RuntimeError(polyglue::Status::NotReady);
        }

        auto delivery = std::move(*storedDelivery);
        storedDelivery.reset();
        storedCourier.reset();
        return delivery.get();
    }

    // The status the JavaScript courier's check failed with, or zero when it succeeded.
    int32_t failure() override {
        if (!storedCheck || !storedCheck->await_ready()) {
            throw polyglue::RuntimeError(polyglue::Status::NotReady);
        }

        auto check = std::move(*storedCheck);
        storedCheck.reset();

        try {
            check.get();
            return 0;
        } catch (const polyglue::RuntimeError& error) {
            return static_cast<int32_t>(error.status());
        }
    }

    // Reports each step until the callback answers false and returns how many steps it accepted.
    int32_t count(int32_t steps, Progress progress) override {
        int32_t done = 0;

        while (done < steps && progress(done + 1, steps)) {
            ++done;
        }

        return done;
    }

    void keep(Progress progress) override {
        storedProgress = std::move(progress);
    }

    bool fire(int32_t done) override {
        if (!storedProgress) {
            throw polyglue::RuntimeError(polyglue::Status::InvalidState);
        }

        return storedProgress(done, 100);
    }

    std::string once(Label label, std::string text) override {
        return label(std::move(text));
    }

    // Passes the JavaScript customer a scoped callback that counts its calls and a retained one that adds a hundred per call.
    int32_t serve(std::shared_ptr<Customer> customer) override {
        auto calls = std::make_shared<int32_t>(0);
        const Progress scoped = [calls](int32_t done, int32_t total) {
            *calls += 1;
            return done < total;
        };
        const auto steps = customer->watch(scoped);
        customer->hold([calls](int32_t done, int32_t) {
            *calls += 100;
            return done > 0;
        });
        return steps * 1000 + *calls;
    }

   private:
    std::optional<Envelope> storedEnvelope;
    std::optional<Mark> storedMark;
    std::vector<std::pair<int32_t, polyglue::Completion<int32_t>>> storedPending;
    std::optional<polyglue::Future<std::string>> storedDelivery;
    std::optional<polyglue::Future<void>> storedCheck;
    std::optional<polyglue::Future<polyglue::DataRef>> storedDevelopment;
    std::shared_ptr<Lab> storedLab;
    std::optional<polyglue::Future<std::vector<std::shared_ptr<Customer>>>> storedWelcome;
    std::shared_ptr<Lab> storedHost;
    std::optional<polyglue::Future<std::optional<Proof>>> storedMount;
    std::shared_ptr<Lab> storedMounter;
    std::optional<std::tuple<int32_t, Progress, polyglue::Completion<int32_t>>> storedTally;
    std::optional<polyglue::Future<int32_t>> storedTrace;
    std::shared_ptr<Tracer> storedTracer;
    std::optional<polyglue::Future<Progress>> storedPacing;
    std::optional<polyglue::Future<std::vector<Label>>> storedLineup;
    std::optional<polyglue::Future<std::string>> storedNamed;
    std::optional<polyglue::Future<int32_t>> storedAbsent;
    std::optional<polyglue::Future<int32_t>> storedPresent;
    std::shared_ptr<Waiter> storedWaiter;
    std::string storedSteps;
    std::shared_ptr<Courier> storedCourier;
    Progress storedProgress;
    static inline std::atomic<int32_t> storedOpened{0};
};

}  // namespace app::tasks

#endif
