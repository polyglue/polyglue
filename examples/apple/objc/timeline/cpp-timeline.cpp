#include "cpp-timeline.hpp"

#include <algorithm>
#include <chrono>
#include <cstdint>
#include <map>
#include <memory>
#include <optional>
#include <polyglue/data-ref.hpp>
#include <polyglue/runtime-error.hpp>
#include <span>
#include <string>
#include <utility>
#include <variant>
#include <vector>

#include "cpp-host.hpp"

namespace timeline::fixture {

std::shared_ptr<Host> CppTimeline::invite(std::string name) {
    return std::make_shared<CppHost>(std::move(name));
}

// Seats an invited host and invites the host of a pass, so variant cases carry references both ways.
Admission CppTimeline::admit(Admission admission) {
    if (const auto* invited = std::get_if<Admission::Invited>(&admission.value)) {
        return Admission{Admission::Seated{Pass{invited->value, 7}}};
    }

    if (const auto* seated = std::get_if<Admission::Seated>(&admission.value)) {
        return Admission{Admission::Invited{seated->value.host}};
    }

    // A group brings its last host as a plus one, and a plus one joins a C++ host in a new group.
    if (const auto* group = std::get_if<Admission::Group>(&admission.value)) {
        return group->value.empty() ? Admission{Admission::Plus{std::nullopt}} : Admission{Admission::Plus{group->value.back()}};
    }

    if (const auto* plus = std::get_if<Admission::Plus>(&admission.value)) {
        auto hosts = plus->value.has_value() ? std::vector<std::shared_ptr<Host>>{*plus->value} : std::vector<std::shared_ptr<Host>>{};
        hosts.push_back(std::make_shared<CppHost>("Bia"));
        return Admission{Admission::Group{std::move(hosts)}};
    }

    // A board becomes one tier of its values, and tiers become a board keyed by position.
    if (const auto* board = std::get_if<Admission::Board>(&admission.value)) {
        std::vector<std::shared_ptr<Host>> tier;

        for (const auto& [key, item] : board->value) {
            tier.push_back(item);
        }

        return Admission{Admission::Tiers{{std::move(tier)}}};
    }

    if (const auto* tiers = std::get_if<Admission::Tiers>(&admission.value)) {
        std::map<std::string, std::shared_ptr<Host>> keyed;

        for (const auto& tier : tiers->value) {
            for (const auto& item : tier) {
                keyed.emplace(std::to_string(keyed.size()), item);
            }
        }

        return Admission{Admission::Board{std::move(keyed)}};
    }

    // A blob comes back as it is, so its shared bytes cross both ways.
    if (std::holds_alternative<Admission::Blob>(admission.value)) {
        return admission;
    }

    // A picked value comes back as it is, and a failure comes back with a C++ note.
    if (const auto* pick = std::get_if<Admission::Pick>(&admission.value)) {
        if (pick->value.isSuccess()) {
            return Admission{*pick};
        }

        return Admission{Admission::Pick{polyglue::Result<std::shared_ptr<Host>, std::string>::failure(pick->value.error() + " in C++")}};
    }

    return Admission{Admission::Invited{std::make_shared<CppHost>("Bia")}};
}

// Each case changes in a way a test can recognize, so a case or payload that crossed wrongly cannot look like a pass.
Entry CppTimeline::echo(Entry entry) {
    if (std::holds_alternative<Entry::Count>(entry.value)) {
        return Entry{Entry::Count{std::get<Entry::Count>(entry.value).value + 1}};
    }

    if (std::holds_alternative<Entry::Ratio>(entry.value)) {
        return Entry{Entry::Ratio{std::get<Entry::Ratio>(entry.value).value * 2}};
    }

    if (std::holds_alternative<Entry::Note>(entry.value)) {
        return Entry{Entry::Note{std::get<Entry::Note>(entry.value).value + "!"}};
    }

    if (std::holds_alternative<Entry::Spot>(entry.value)) {
        const auto point = std::get<Entry::Spot>(entry.value).value;
        return Entry{Entry::Spot{Point{point.y, point.x}}};
    }

    if (std::holds_alternative<Entry::Feeling>(entry.value)) {
        const auto mood = std::get<Entry::Feeling>(entry.value).value;
        return Entry{Entry::Feeling{mood == Mood::Calm ? Mood::Busy : Mood::Calm}};
    }

    if (std::holds_alternative<Entry::Maybe>(entry.value)) {
        const auto value = std::get<Entry::Maybe>(entry.value).value;
        return Entry{Entry::Maybe{value.has_value() ? std::optional<int32_t>(*value + 1) : std::nullopt}};
    }

    return Entry{Entry::Count{0}};
}

Flag CppTimeline::flip(Flag flag) {
    if (std::holds_alternative<Flag::Off>(flag.value)) {
        return Flag{Flag::Level{1}};
    }

    if (std::holds_alternative<Flag::Level>(flag.value)) {
        return Flag{Flag::Weight{static_cast<float>(std::get<Flag::Level>(flag.value).value) / 2.0f}};
    }

    return Flag{Flag::Off{}};
}

std::optional<Entry> CppTimeline::maybe(std::optional<Entry> entry) {
    if (!entry.has_value()) {
        return Entry{Entry::Note{"none"}};
    }

    if (std::holds_alternative<Entry::Blank>(entry->value)) {
        return std::nullopt;
    }

    return echo(*entry);
}

std::chrono::year_month_day CppTimeline::nextDay(std::chrono::year_month_day day) {
    return std::chrono::year_month_day{std::chrono::sys_days{day} + std::chrono::days{1}};
}

std::chrono::sys_time<std::chrono::microseconds> CppTimeline::shift(std::chrono::sys_time<std::chrono::microseconds> at, std::chrono::nanoseconds by) {
    return at + std::chrono::floor<std::chrono::microseconds>(by);
}

std::chrono::nanoseconds CppTimeline::span(std::chrono::sys_time<std::chrono::microseconds> from, std::chrono::sys_time<std::chrono::microseconds> to) {
    return std::chrono::duration_cast<std::chrono::nanoseconds>(to - from);
}

Shift CppTimeline::echoShift(Shift shift) {
    return shift;
}

Mark CppTimeline::echoMark(Mark mark) {
    return mark;
}

std::chrono::microseconds CppTimeline::snooze(std::chrono::microseconds at, std::chrono::nanoseconds by) {
    return (at + std::chrono::floor<std::chrono::microseconds>(by)) % std::chrono::days{1};
}

::polyglue::Result<std::chrono::nanoseconds, std::chrono::microseconds> CppTimeline::pause(std::chrono::microseconds at, std::chrono::nanoseconds by) {
    if (at + by < std::chrono::days{1}) {
        return ::polyglue::Result<std::chrono::nanoseconds, std::chrono::microseconds>::success(by);
    }

    return ::polyglue::Result<std::chrono::nanoseconds, std::chrono::microseconds>::failure(snooze(at, by));
}

std::optional<std::chrono::nanoseconds> CppTimeline::twice(std::optional<std::chrono::nanoseconds> lasting) {
    return lasting ? std::optional(*lasting * 2) : std::nullopt;
}

std::chrono::nanoseconds CppTimeline::ring(Alarm alarm, std::chrono::microseconds at, std::chrono::nanoseconds after) {
    return alarm(at, after);
}

std::chrono::microseconds CppTimeline::follow(std::shared_ptr<Guest> guest, std::chrono::microseconds at) {
    return snooze(guest->nextTime(at), guest->stay(at));
}

void CppTimeline::remaining(std::chrono::microseconds at, std::chrono::nanoseconds limit, ::polyglue::Completion<std::chrono::nanoseconds> completion) {
    (void)completion.complete(limit - at);
}

CppTimeline::Laps CppTimeline::laps(std::chrono::nanoseconds lap, int32_t count) {
    auto [producer, source] = Laps::create(2);
    const std::scoped_lock lock(storedMutex);

    storedWorkers.emplace_back([lap, count, producer = std::move(producer)]() mutable {
        for (std::int32_t index = 1; index <= count; ++index) {
            if (producer.send(lap * index) != polyglue::Status::Ok) {
                return;
            }
        }

        (void)producer.end();
    });

    return std::move(source);
}

// The newest id is the greatest in network byte order, so it proves the 16 bytes arrive in order.
::polyglue::Uuid CppTimeline::newest(std::set<::polyglue::Uuid> ids, ::polyglue::Uuid latest) {
    ids.insert(latest);
    return *ids.rbegin();
}

Event CppTimeline::describe(Event event) {
    const auto later = event.later.has_value() ? std::nullopt : std::optional<std::chrono::year_month_day>(event.day);
    return Event{nextDay(event.day), event.at + std::chrono::microseconds{1}, event.took * 2, echo(std::move(event.entry)), later};
}

Entry CppTimeline::visit(std::shared_ptr<Guest> guest, Event event) {
    auto entry = event.entry;
    const auto day = event.day;
    return guest->visit(std::move(event), std::move(entry), day);
}

Agenda CppTimeline::reverse(Agenda agenda) {
    std::ranges::reverse(agenda.days);
    std::ranges::reverse(agenda.starts);
    std::ranges::reverse(agenda.lengths);
    std::ranges::reverse(agenda.ids);
    std::ranges::reverse(agenda.groups);
    std::ranges::reverse(agenda.tables);
    return agenda;
}

Agenda CppTimeline::consult(std::shared_ptr<Guest> guest, Agenda agenda) {
    return guest->plan(std::move(agenda));
}

// A successful score gains one point and a successful note an exclamation mark, while each failure passes through unchanged and the history reverses.
Verdict CppTimeline::review(Verdict verdict) {
    using Score = ::polyglue::Result<int32_t, Mood>;
    using Note = ::polyglue::Result<std::string, Point>;
    const auto points = verdict.points.isSuccess() ? Score::success(verdict.points.value() + 1) : verdict.points;
    const auto note = verdict.note.isSuccess() ? Note::success(verdict.note.value() + "!") : verdict.note;
    std::ranges::reverse(verdict.history);
    return Verdict{points, note, std::move(verdict.history), std::move(verdict.pending)};
}

std::vector<::polyglue::Result<int64_t, Mood>> CppTimeline::repeat(std::optional<::polyglue::Result<int64_t, Mood>> step) {
    if (!step.has_value()) {
        return {};
    }

    return {*step, *step};
}

std::optional<::polyglue::Result<int32_t, Mood>> CppTimeline::pick(std::optional<::polyglue::Result<int32_t, Mood>> score) {
    if (!score.has_value() || !score->isSuccess()) {
        return score;
    }

    return ::polyglue::Result<int32_t, Mood>::success(score->value() * 2);
}

std::string CppTimeline::settle(::polyglue::Result<void, Point> done) {
    return done.isSuccess() ? "done" : "stopped at " + std::to_string(static_cast<int>(done.error().x));
}

Verdict CppTimeline::ask(std::shared_ptr<Guest> guest, Verdict verdict) {
    return guest->judge(std::move(verdict), ::polyglue::Result<void, Point>::failure(Point{7.0, 1.0}));
}

// Lends an Objective-C retoucher views of a photo, pins a shared photo with it and reads the photo it prints, so buffers reach an Objective-C implementation and come back.
std::string CppTimeline::retouch(std::shared_ptr<Retoucher> retoucher) {
    std::vector<std::uint8_t> photo{1, 2, 3};
    const auto measured = retoucher->measure(photo);
    retoucher->brighten(photo);
    retoucher->pin(::polyglue::DataRef::copy(photo));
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

// Hands an Objective-C retoucher and block a proof that holds a shared photo, and reads the proofs they return, so a DataRef inside a record reaches Objective-C and comes back.
std::string CppTimeline::frame(std::shared_ptr<Retoucher> retoucher, Mount mount) {
    const std::vector<std::uint8_t> photo{5, 6};
    // clang-format off
    const auto describe = [](const Proof& proof) {
        std::string result = proof.caption + ":";
        proof.photo.read([&](std::span<const std::uint8_t> bytes) {
            for (const auto byte : bytes) {
                result += std::to_string(byte);
            }
        });
        return result;
    };
    // clang-format on
    const auto framed = retoucher->frame(Proof{::polyglue::DataRef::copy(photo), "dawn"});
    const auto mounted = mount(Proof{::polyglue::DataRef::copy(photo), "dusk"});
    return describe(framed) + "|" + describe(mounted);
}

// Hands an Objective-C retoucher a list, an optional and a result that hold shared photos, and reads what it returns, so a DataRef inside a collection reaches Objective-C and comes back.
std::string CppTimeline::collect(std::shared_ptr<Retoucher> retoucher) {
    std::string result;
    // clang-format off
    const auto append = [&](const ::polyglue::DataRef& data) {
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

    for (const auto& gathered : retoucher->gather({::polyglue::DataRef::copy(first), ::polyglue::DataRef::copy(second)}, ::polyglue::DataRef::copy(extra))) {
        append(gathered);
    }

    result += "|";
    const auto chosen = retoucher->choose(::polyglue::DataRef::copy(extra));

    if (chosen.isSuccess()) {
        append(chosen.value());
    } else {
        result += chosen.error();
    }

    return result;
}

// Hands an Objective-C retoucher an album of shared photos and reads the album it returns, so a DataRef inside a map reaches Objective-C and comes back.
std::string CppTimeline::catalog(std::shared_ptr<Retoucher> retoucher) {
    const std::vector<std::uint8_t> dawn{5};
    const std::vector<std::uint8_t> dusk{6};
    std::string result;

    for (const auto& [name, photo] : retoucher->shelve({{"dawn", ::polyglue::DataRef::copy(dawn)}, {"dusk", ::polyglue::DataRef::copy(dusk)}})) {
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

// An album that holds the photo under its own name.
std::map<std::string, ::polyglue::DataRef> CppTimeline::albumOf(::polyglue::DataRef photo) {
    return {{"photo", std::move(photo)}};
}

// The photo of the proof, followed by the extra photo when there is one.
std::vector<::polyglue::DataRef> CppTimeline::bundlePhotos(Proof proof, std::optional<::polyglue::DataRef> extra) {
    std::vector<::polyglue::DataRef> bundled{std::move(proof.photo)};

    if (extra) {
        bundled.push_back(std::move(*extra));
    }

    return bundled;
}

// The photo when there is one, or a failure that says it is missing.
::polyglue::Result<::polyglue::DataRef, std::string> CppTimeline::choosePhoto(std::optional<::polyglue::DataRef> photo) {
    if (!photo) {
        return ::polyglue::Result<::polyglue::DataRef, std::string>::failure("missing");
    }

    return ::polyglue::Result<::polyglue::DataRef, std::string>::success(std::move(*photo));
}

// Hands an Objective-C retoucher a shared photo to develop, awaits the shared photo it returns and reads it.
std::string CppTimeline::developWith(std::shared_ptr<Retoucher> retoucher) {
    const std::vector<std::uint8_t> photo{5, 6};
    const auto developed = retoucher->develop(::polyglue::DataRef::copy(photo)).get();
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

// Returns the proofs stream of an Objective-C retoucher unchanged, so its items cross to C++ and back to Objective-C.
decltype(std::declval<Retoucher&>().proofs()) CppTimeline::relayProofs(std::shared_ptr<Retoucher> retoucher) {
    return retoucher->proofs();
}

// Hands an Objective-C retoucher proofs that hold shared photos, awaits the proof it mounts and names its caption and bytes.
std::string CppTimeline::mountWith(std::shared_ptr<Retoucher> retoucher) {
    const std::vector<std::uint8_t> dawn{7};
    const std::vector<std::uint8_t> dusk{8, 9};
    const auto mounted = retoucher->mount({Proof{::polyglue::DataRef::copy(dawn), "dawn"}, Proof{::polyglue::DataRef::copy(dusk), "dusk"}}).get();

    if (!mounted) {
        return "none";
    }

    std::string result = mounted->caption + ":";
    // clang-format off
    mounted->photo.read([&](std::span<const std::uint8_t> bytes) {
        for (const auto byte : bytes) {
            result += std::to_string(byte);
        }
    });
    // clang-format on
    return result;
}

// Completes with the proof Objective-C passed and a copy that shares a slice of its photo, so DataRef values cross inside async values.
void CppTimeline::album(Proof proof, ::polyglue::Completion<std::vector<Proof>> completion) {
    Proof copy{proof.photo.slice(1, proof.photo.size() - 1), proof.caption + " copy"};
    (void)completion.complete(std::vector<Proof>{std::move(proof), std::move(copy)});
}

// Completes with a slice of the photo Objective-C passed, which shares its bytes.
void CppTimeline::develop(::polyglue::DataRef photo, ::polyglue::Completion<::polyglue::DataRef> completion) {
    (void)completion.complete(photo.slice(1, photo.size() - 1));
}

// Completes with the last pass Objective-C passed, so hosts cross inside async values.
void CppTimeline::seat(std::vector<Pass> passes, ::polyglue::Completion<std::optional<Pass>> completion) {
    (void)completion.complete(passes.empty() ? std::optional<Pass>() : std::optional<Pass>(passes.back()));
}

// Joins the worker threads that wait for the async answers of Objective-C retouchers.
CppTimeline::~CppTimeline() {
    for (auto& worker : storedWorkers) {
        worker.join();
    }
}

void CppTimeline::noticeLater(::polyglue::WeakRef<Host> host, ::polyglue::Completion<::polyglue::WeakRef<Host>> completion) {
    (void)completion.complete(std::move(host));
}

void CppTimeline::regroupLater(::polyglue::WeakRef<Host> lead, Crowd crowd, ::polyglue::Completion<Crowd> completion) {
    std::reverse(crowd.members.begin(), crowd.members.end());
    crowd.lead = ::polyglue::Result<::polyglue::WeakRef<Host>, std::string>::success(std::move(lead));
    (void)completion.complete(std::move(crowd));
}

// Starts the async operation of the Objective-C retoucher here, and a worker thread waits for its answer, so the caller's thread stays free.
void CppTimeline::relayLater(std::shared_ptr<Retoucher> retoucher, ::polyglue::WeakRef<Host> lead, Crowd crowd, ::polyglue::Completion<Crowd> completion) {
    auto regrouped = retoucher->regroupLater(std::move(lead), std::move(crowd));
    const std::scoped_lock lock(storedMutex);

    storedWorkers.emplace_back([regrouped = std::move(regrouped), completion = std::move(completion)]() mutable {
        try {
            (void)completion.complete(regrouped.get());
        } catch (const ::polyglue::RuntimeError& error) {
            (void)completion.fail(error.status(), error.what());
        }
    });
}

// A worker thread sends each member and waits while the reader has no room, so the stream works whichever side reads it.
CppTimeline::Members CppTimeline::members(Crowd crowd) {
    auto [producer, source] = Members::create(2);
    const std::scoped_lock lock(storedMutex);

    storedWorkers.emplace_back([members = std::move(crowd.members), producer = std::move(producer)]() mutable {
        for (const auto& member : members) {
            if (producer.send(member) != polyglue::Status::Ok) {
                return;
            }
        }

        (void)producer.end();
    });

    return std::move(source);
}

CppTimeline::Crowds CppTimeline::crowds(Crowd crowd) {
    auto [producer, source] = Crowds::create(2);
    const std::scoped_lock lock(storedMutex);

    storedWorkers.emplace_back([crowd = std::move(crowd), producer = std::move(producer)]() mutable {
        for (std::int32_t index = 0; index < 2; ++index) {
            if (producer.send(crowd) != polyglue::Status::Ok) {
                return;
            }
        }

        (void)producer.end();
    });

    return std::move(source);
}

CppTimeline::Members CppTimeline::relayMembers(std::shared_ptr<Retoucher> retoucher, Crowd crowd) {
    return retoucher->members(std::move(crowd));
}

CppTimeline::Crowds CppTimeline::relayCrowds(std::shared_ptr<Retoucher> retoucher, Crowd crowd) {
    return retoucher->crowds(std::move(crowd));
}

// Hands an Objective-C retoucher a list of C++ hosts, awaits the host it picks and names it.
std::string CppTimeline::greetWith(std::shared_ptr<Retoucher> retoucher) {
    const std::vector<std::shared_ptr<Host>> hosts{std::make_shared<CppHost>("Ivo"), std::make_shared<CppHost>("Noa")};
    const auto greeted = retoucher->greet(hosts).get();
    return greeted ? (*greeted)->name() : "nobody";
}

// Lends an Objective-C block a photo to tint and a shared negative, and reads the print it returns, so buffers reach a block and come back.
std::string CppTimeline::tint(Tint tint) {
    std::vector<std::uint8_t> photo{1, 2, 3};
    const std::vector<std::uint8_t> negative{9};
    const auto printed = tint(photo, ::polyglue::DataRef::copy(negative));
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

void CppTimeline::remember(::polyglue::WeakRef<Host> host) {
    storedRemembered = std::move(host);
}

::polyglue::WeakRef<Host> CppTimeline::recall() {
    return storedRemembered;
}

Sheet CppTimeline::echoSheet(Sheet sheet) {
    return sheet;
}

Reading CppTimeline::echoReading(Reading reading) {
    return reading;
}

Watch CppTimeline::rewatch(Watch watch) {
    watch.name += "!";
    return watch;
}

// The retoucher picks one host of the watch and redirects the watch to it, so weak references cross into Objective-C and back.
Watch CppTimeline::relayWatch(std::shared_ptr<Retoucher> retoucher, Watch watch) {
    auto picked = retoucher->pickWatched(watch);
    return retoucher->redirect(std::move(picked), std::move(watch));
}

// The Objective-C retoucher reverses the line, keeps the rooms that start with a vowel and names the first host, and C++ answers with the ones it still reaches.
std::vector<::polyglue::WeakRef<Host>> CppTimeline::roster(std::shared_ptr<Retoucher> retoucher, std::vector<::polyglue::WeakRef<Host>> hosts, std::map<std::string, ::polyglue::WeakRef<Host>> named) {
    auto lined = retoucher->line(hosts);
    const auto kept = retoucher->rooms(std::move(named));
    const auto first = retoucher->first(std::move(hosts));
    std::vector<::polyglue::WeakRef<Host>> reached;

    if (first.isSuccess() && first.value().lock()) {
        reached.push_back(first.value());
    }

    for (auto& host : lined) {
        if (host.lock()) {
            reached.push_back(std::move(host));
        }
    }

    for (const auto& [name, host] : kept) {
        if (host.lock()) {
            reached.push_back(host);
        }
    }

    return reached;
}

::polyglue::Result<::polyglue::WeakRef<Host>, std::string> CppTimeline::occupant(std::map<std::string, ::polyglue::WeakRef<Host>> named, std::string name) {
    const auto found = named.find(name);

    if (found == named.end() || !found->second.lock()) {
        return ::polyglue::Result<::polyglue::WeakRef<Host>, std::string>::failure(name + " is empty");
    }

    return ::polyglue::Result<::polyglue::WeakRef<Host>, std::string>::success(found->second);
}

Crowd CppTimeline::regroup(Crowd crowd) {
    std::reverse(crowd.members.begin(), crowd.members.end());
    return crowd;
}

Crowd CppTimeline::relayCrowd(std::shared_ptr<Retoucher> retoucher, Crowd crowd) {
    return retoucher->regroup(std::move(crowd));
}

}  // namespace timeline::fixture
