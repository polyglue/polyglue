#include <chrono>
#include <cstdint>
#include <map>
#include <polyglue/cancellation-source.hpp>
#include <polyglue/data-ref.hpp>
#include <polyglue/service-registry.hpp>
#include <span>
#include <string>
#include <vector>

#include "../../jvm/live-objects.hpp"
#include "cpp-clinic.hpp"
#include "cpp-darkroom.hpp"
#include "cpp-kennel.hpp"
#include "cpp-kitchen.hpp"
#include "cpp-ledger.hpp"
#include "cpp-packer.hpp"
#include "cpp-recorder.hpp"
#include "cpp-refuge.hpp"
#include "cpp-statistics.hpp"

std::shared_ptr<app::ledger::Ledger> app::ledger::Ledger::create(std::string owner) {
    return std::make_shared<CppLedger>(std::move(owner));
}

std::shared_ptr<app::ledger::Clinic> app::ledger::Clinic::create() {
    return Clinic::wrap(std::make_shared<CppClinic>());
}

// Lends a Java lambda a photo to tint and a shared negative, and reads the print it returns, so buffers reach a Java callback and come back.
std::string app::ledger::Darkroom::tint(Tint tint) {
    std::vector<std::uint8_t> photo{1, 2, 3};
    const std::vector<std::uint8_t> negative{9};
    const auto printed = tint(photo, polyglue::DataRef::copy(negative));
    std::string result = std::to_string(photo[0]) + std::to_string(photo[1]) + std::to_string(photo[2]) + ":";
    // clang-format off
    printed.read([&](std::span<const std::uint8_t> bytes) {
        for (const auto byte : bytes) {
            result += std::to_string(byte);
        }
    });
    // clang-format on
    return result;
}

// Hands a Java retoucher and a Java lambda a snapshot that holds a shared photo, and reads the snapshots they return, so a DataRef inside a record reaches Java and comes back.
std::string app::ledger::Darkroom::frame(std::shared_ptr<Retoucher> retoucher, Mount mount) {
    const std::vector<std::uint8_t> photo{5, 6};
    // clang-format off
    const auto describe = [](const Snapshot& snapshot) {
        std::string result = snapshot.label + ":";
        snapshot.photo.read([&](std::span<const std::uint8_t> bytes) {
            for (const auto byte : bytes) {
                result += std::to_string(byte);
            }
        });
        return result;
    };
    // clang-format on
    const auto framed = retoucher->frame(Snapshot{"dawn", polyglue::DataRef::copy(photo)});
    const auto mounted = mount(Snapshot{"dusk", polyglue::DataRef::copy(photo)});
    return describe(framed) + "|" + describe(mounted);
}

// Hands a Java retoucher a list, an optional and a result that hold shared photos, and reads what it returns, so a DataRef inside a collection reaches Java and comes back.
std::string app::ledger::Darkroom::collect(std::shared_ptr<Retoucher> retoucher) {
    std::string result;
    // clang-format off
    const auto append = [&](const polyglue::DataRef& data) {
        data.read([&](std::span<const std::uint8_t> bytes) {
            for (const auto byte : bytes) {
                result += std::to_string(byte);
            }
        });
    };
    // clang-format on
    const std::vector<std::uint8_t> first{1};
    const std::vector<std::uint8_t> second{2};
    const std::vector<std::uint8_t> extra{3};

    for (const auto& gathered : retoucher->gather({polyglue::DataRef::copy(first), polyglue::DataRef::copy(second)}, polyglue::DataRef::copy(extra))) {
        append(gathered);
    }

    result += "|";
    const auto chosen = retoucher->choose(polyglue::DataRef::copy(extra));

    if (chosen.isSuccess()) {
        append(chosen.value());
    } else {
        result += chosen.error();
    }

    return result;
}

// Hands a Java retoucher an album of shared photos and reads the album it returns, so a DataRef inside a map reaches Java and comes back.
std::string app::ledger::Darkroom::catalog(std::shared_ptr<Retoucher> retoucher) {
    const std::vector<std::uint8_t> dawn{5};
    const std::vector<std::uint8_t> dusk{6};
    std::string result;

    for (const auto& [name, photo] : retoucher->shelve({{"dawn", polyglue::DataRef::copy(dawn)}, {"dusk", polyglue::DataRef::copy(dusk)}})) {
        result += (result.empty() ? "" : "|") + name + ":";
        // clang-format off
        photo.read([&](std::span<const std::uint8_t> bytes) {
            for (const auto byte : bytes) {
                result += std::to_string(byte);
            }
        });
        // clang-format on
    }

    return result;
}

std::shared_ptr<app::ledger::Darkroom> app::ledger::Darkroom::create() {
    return std::make_shared<CppDarkroom>();
}

// Lends a Java retoucher views of a photo, pins a shared photo with it and reads the photo it prints, so buffers reach a Java implementation and come back.
std::string app::ledger::Darkroom::retouch(std::shared_ptr<Retoucher> retoucher) {
    std::vector<std::uint8_t> photo{1, 2, 3};
    const auto measured = retoucher->measure(photo);
    retoucher->brighten(photo);
    retoucher->pin(polyglue::DataRef::copy(photo));
    std::string printed;
    // clang-format off
    retoucher->print(2).read([&](std::span<const std::uint8_t> bytes) {
        for (const auto byte : bytes) {
            printed += std::to_string(byte);
        }
    });
    // clang-format on
    return std::to_string(measured) + ":" + std::to_string(photo[0]) + std::to_string(photo[1]) + std::to_string(photo[2]) + ":" + printed;
}

std::shared_ptr<app::ledger::Kitchen> app::ledger::Kitchen::create() {
    return std::make_shared<CppKitchen>();
}

std::shared_ptr<app::ledger::Kennel> app::ledger::Kennel::create() {
    return std::make_shared<CppKennel>();
}

std::int32_t app::ledger::Kennel::walking() {
    return CppKennel::walking();
}

std::shared_ptr<app::ledger::Packer> app::ledger::Packer::create() {
    return std::make_shared<CppPacker>();
}

std::shared_ptr<app::ledger::Refuge> app::ledger::Refuge::create() {
    return std::make_shared<CppRefuge>();
}

std::shared_ptr<app::ledger::Statistics> app::ledger::Statistics::create() {
    return std::make_shared<CppStatistics>();
}

std::int32_t app::ledger::Ledger::alive() {
    return CppLedger::alive();
}

std::shared_ptr<app::ledger::Bank> app::ledger::Bank::create() {
    return Bank::wrap(std::make_shared<CppBank>());
}

std::shared_ptr<app::ledger::Bank> app::ledger::Bank::shared() {
    static const auto instance = Bank::wrap(std::make_shared<CppBank>());
    return instance;
}

// Converts the amount and finishes the operation, or fails it with a message the caller receives.
void app::ledger::Bank::convert(std::int64_t cents, std::string currency, polyglue::Completion<std::string> completion) {
    if (cents < 0) {
        (void)completion.fail(polyglue::Status::InvalidArgument, "cents must not be negative");
        return;
    }

    (void)completion.complete(std::to_string(cents) + " " + currency);
}

std::int32_t app::ledger::Bank::opened() {
    return CppBank::opened();
}

std::map<std::string, std::int64_t> app::ledger::Checks::alive() {
    return polyglue::example::LiveObjects::count();
}

// C++ reaches the Java clock through its service slot and waits for its async answer, which Java completes on its own thread.
std::int32_t app::ledger::Checks::verifyClock() {
    const auto clock = polyglue::ServiceRegistry::get<Clock>();
    const auto now = clock->now();
    const auto later = clock->later(std::chrono::nanoseconds(1500000)).get();
    return later - now == std::chrono::microseconds(1500) ? 1 : 0;
}

// C++ awaits an async operation of a Java clock passed to it as a reference.
std::chrono::nanoseconds app::ledger::Checks::delay(std::shared_ptr<Clock> clock, std::chrono::nanoseconds by) {
    const auto now = clock->now();
    return std::chrono::duration_cast<std::chrono::nanoseconds>(clock->later(by).get() - now);
}

std::shared_ptr<app::ledger::Clock> app::ledger::Checks::relay(std::shared_ptr<Clock> clock) {
    return clock;
}

std::string app::ledger::Checks::failed(std::shared_ptr<Clock> clock) {
    try {
        (void)clock->later(std::chrono::nanoseconds(0)).get();
        return "";
    } catch (const polyglue::RuntimeError& error) {
        return error.details().operation() + "|" + error.details().phase() + "|" + error.details().message();
    }
}

// Hands the Java clock a seat with a C++ recorder and delivers through the notifiers it answers with, so notifiers cross inside async values both ways.
std::int32_t app::ledger::Checks::verifyAssign() {
    const auto recorder = std::make_shared<CppRecorder>();
    const auto notifiers = polyglue::ServiceRegistry::get<Clock>()->assign(Seat{recorder, "eve"}).get();
    return notifiers.size() == 1 && notifiers.front()->deliver("hello") == 5 && recorder->last() == "hello" ? 1 : 0;
}

// Hands the Java clock snapshots that hold shared photos and names the label and bytes of the snapshot it mounts, so DataRef values cross inside async values both ways.
std::string app::ledger::Checks::mounted() {
    const std::vector<std::uint8_t> dawn{7};
    const std::vector<std::uint8_t> dusk{8, 9};
    const auto snapshot = polyglue::ServiceRegistry::get<Clock>()->mount({Snapshot{"dawn", polyglue::DataRef::copy(dawn)}, Snapshot{"dusk", polyglue::DataRef::copy(dusk)}}).get();

    if (!snapshot) {
        return "none";
    }

    std::string result = snapshot->label + ":";
    // clang-format off
    snapshot->photo.read([&](std::span<const std::uint8_t> bytes) {
        for (const auto byte : bytes) {
            result += std::to_string(byte);
        }
    });
    // clang-format on
    return result;
}

// Paces with the Java clock, which reports each step to a C++ callback from another thread.
std::string app::ledger::Checks::paced() {
    std::string steps;
    // clang-format off
    const auto done = polyglue::ServiceRegistry::get<Clock>()->pace(3, [&steps](std::int32_t step, std::int32_t) {
        steps += std::to_string(step);
        return step < 2;
    }).get();
    // clang-format on
    return std::to_string(done) + ":" + steps;
}

// C++ awaits Java progress callbacks and labels, alone and in a list, and lends the Java clock a one-shot label and an optional progress callback until each operation completes.
std::string app::ledger::Checks::awaited() {
    const auto clock = polyglue::ServiceRegistry::get<Clock>();
    const auto pace = clock->pacing(2).get();
    const auto lineup = clock->lineup({"a", "b"}).get();
    const auto named = clock->name([](std::string value) { return "<" + value + ">"; }, "file").get();
    const auto probed = std::to_string(clock->probe(4, std::nullopt).get()) + "," + std::to_string(clock->probe(4, [](std::int32_t done, std::int32_t) { return done % 2 == 1; }).get());
    const auto lined = lineup.size() == 2 && lineup[0]("x") == "ax" && lineup[1]("x") == "bx";
    return std::string(pace(1, 3) && !pace(2, 3) ? "pacing" : "no pacing") + "," + (lined ? "lineup" : "no lineup") + "," + named + "," + probed;
}

// Hands the Java clock a shared photo to develop, awaits the shared photo it returns and reads it.
std::string app::ledger::Checks::developed() {
    const std::vector<std::uint8_t> photo{5, 6};
    const auto developed = polyglue::ServiceRegistry::get<Clock>()->develop(polyglue::DataRef::copy(photo)).get();
    std::string result;
    // clang-format off
    developed.read([&](std::span<const std::uint8_t> bytes) {
        for (const auto byte : bytes) {
            result += std::to_string(byte);
        }
    });
    // clang-format on
    return result;
}

// Awaits the stream an async Java operation returns, then adds its ticks in order.
std::int64_t app::ledger::Checks::ticked() {
    auto ticks = polyglue::ServiceRegistry::get<Clock>()->ticks(4).get().subscribe();
    std::int64_t total = 0;

    while (const auto tick = ticks.next()) {
        total = total * 10 + *tick;
    }

    return total;
}

// A Java notifier passed as an argument answers C++ directly.
std::int32_t app::ledger::Checks::verifyNotifier(std::shared_ptr<Notifier> notifier) {
    return notifier->deliver("direct") == 6 ? 1 : 0;
}

// C++ hands a Java roster two C++ ledgers and reads them back in the roster's order.
std::int32_t app::ledger::Checks::verifyRoster(std::shared_ptr<Roster> roster) {
    const auto ordered = roster->order({std::make_shared<CppLedger>("north"), std::make_shared<CppLedger>("south")});

    if (ordered.size() != 2) {
        return 0;
    }

    auto recorder = std::make_shared<CppRecorder>();
    ordered.front()->announce(recorder, "first");
    return recorder->last() == "south: first" ? 1 : 0;
}

// C++ hands a Java clerk a desk with one C++ recorder and reads back the notifiers the clerk arranged in a record, an optional and a result.
std::int32_t app::ledger::Checks::verifyClerk(std::shared_ptr<Clerk> clerk) {
    using Picked = polyglue::Result<std::vector<std::shared_ptr<Notifier>>, Decline>;
    auto recorder = std::make_shared<CppRecorder>();
    const auto arranged = clerk->arrange(Desk{{recorder}, std::nullopt, Picked::failure(Decline::Expired)});

    if (arranged.notifiers.size() != 2 || !arranged.spare.has_value() || arranged.spare->size() != 1 || !arranged.picked.isSuccess() || arranged.picked.value().size() != 1) {
        return 0;
    }

    const auto spoken = arranged.notifiers.front()->deliver("java");
    arranged.picked.value().front()->deliver("picked");
    return spoken == 4 && recorder->last() == "picked" ? 1 : 0;
}

// C++ hands a Java dispatcher a board with one C++ recorder and reads back the channels the dispatcher returns.
std::int32_t app::ledger::Checks::verifyDispatcher(std::shared_ptr<Dispatcher> dispatcher) {
    auto recorder = std::make_shared<CppRecorder>();
    const auto routed = dispatcher->route(Board{{{"audit", recorder}}});

    if (routed.channels.size() != 2 || !routed.channels.contains("java") || !routed.channels.contains("audit")) {
        return 0;
    }

    const auto spoken = routed.channels.at("java")->deliver("java");
    routed.channels.at("audit")->deliver("routed");
    return spoken == 4 && recorder->last() == "routed" ? 1 : 0;
}

// C++ hands a Java usher a row with one C++ recorder and reads back the seats and spares the usher returns.
std::int32_t app::ledger::Checks::verifyUsher(std::shared_ptr<Usher> usher) {
    auto recorder = std::make_shared<CppRecorder>();
    const auto seated = usher->seat(Row{{Seat{recorder, "cpp"}}, std::nullopt});

    if (seated.seats.size() != 2 || !seated.spare.has_value() || seated.spare->size() != 1 || seated.seats.front().name != "java") {
        return 0;
    }

    const auto spoken = seated.seats.front().notifier->deliver("java");
    seated.spare->front().notifier->deliver("spare");
    return spoken == 4 && recorder->last() == "spare" ? 1 : 0;
}

// C++ reads the business results a Java cashier returns: a value, a typed error and a success without a value.
std::int32_t app::ledger::Checks::verifyCashier(std::shared_ptr<Cashier> cashier) {
    const auto charged = cashier->charge(Payment{Payment::Points{40}});
    const auto declined = cashier->charge(Payment{Payment::Cash{}});
    const auto refunded = cashier->refund(1);
    const auto refused = cashier->refund(-1);
    const bool values = charged.isSuccess() && charged.value() == 40 && !declined.isSuccess() && declined.error() == Decline::Expired;
    using Score = polyglue::Result<std::int32_t, Decline>;
    const auto verdict = Verdict{Score::success(4), polyglue::Result<std::string, std::string>::failure("late"), {Score::success(1), Score::failure(Decline::Blocked)}, std::nullopt};
    const auto judged = cashier->judge(verdict, polyglue::Result<void, std::string>::failure("rain"));
    const bool verdicts = judged.points.isSuccess() && judged.points.value() == 4 && !judged.note.isSuccess() && judged.note.error() == "late" && judged.history.size() == 2 && judged.pending.has_value() && !judged.pending->isSuccess() && judged.pending->error() == "rain";
    return values && verdicts && refunded.isSuccess() && !refused.isSuccess() && refused.error() == "no such charge" ? 1 : 0;
}

// C++ lends a live token and then a cancelled one to a Java triage, which reads each during its call.
std::int32_t app::ledger::Checks::verifyTriage(std::shared_ptr<Triage> triage) {
    polyglue::CancellationSource source;
    const auto live = triage->assess("rex", source.token());
    source.cancel();

    try {
        (void)triage->assess("max", source.token());
        return 0;
    } catch (const polyglue::RuntimeError& error) {
        return live == "seen rex" && error.status() == polyglue::Status::Cancelled ? 1 : 0;
    }
}
