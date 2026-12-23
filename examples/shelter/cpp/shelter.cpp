#include <cstdint>
#include <map>
#include <memory>
#include <polyglue/data-ref.hpp>
#include <polyglue/service-registry.hpp>
#include <span>
#include <string>
#include <utility>
#include <vector>

#include "../../jvm/live-objects.hpp"
#include "cpp-shelter.hpp"

std::shared_ptr<app::shelter::Shelter> app::shelter::Shelter::create() {
    return std::make_shared<CppShelter>();
}

std::int32_t app::shelter::Shelter::alive() {
    return CppShelter::alive();
}

std::map<std::string, std::int64_t> app::shelter::Shelter::objects() {
    return polyglue::example::LiveObjects::count();
}

std::int32_t app::shelter::Shelter::walking() {
    return CppShelter::walking();
}

std::shared_ptr<app::shelter::Clinic> app::shelter::Clinic::create() {
    return Clinic::wrap(std::make_shared<CppClinic>());
}

// Books the vaccination and finishes the operation, or fails it with a message the caller receives.
void app::shelter::Clinic::vaccinate(std::string name, std::int32_t minutes, polyglue::Completion<std::string> completion) {
    if (minutes <= 0) {
        (void)completion.fail(polyglue::Status::InvalidArgument, "minutes must be positive");
        return;
    }

    (void)completion.complete(name + " vaccinated in " + std::to_string(minutes) + " minutes");
}

std::shared_ptr<app::shelter::Clinic> app::shelter::Clinic::shared() {
    static const auto instance = Clinic::wrap(std::make_shared<CppClinic>());
    return instance;
}

std::int32_t app::shelter::Clinic::opened() {
    return CppClinic::opened();
}

// C++ looks the groomer up before Kotlin ever touches it. Its first call creates the Kotlin groomer the IDL names and waits for its async answer.
std::int32_t app::shelter::Setup::verifyGroomer() {
    const auto groomer = polyglue::ServiceRegistry::get<Groomer>();
    return groomer->groom("rex").get() == "groomed rex" ? 1 : 0;
}

// C++ awaits an async operation of a Kotlin groomer passed to it as a reference.
std::string app::shelter::Setup::groomWith(std::shared_ptr<Groomer> groomer, std::string name) {
    return groomer->groom(std::move(name)).get();
}

std::shared_ptr<app::shelter::Groomer> app::shelter::Setup::relay(std::shared_ptr<Groomer> groomer) {
    return groomer;
}

std::string app::shelter::Setup::failed(std::shared_ptr<Groomer> groomer) {
    try {
        return groomer->groom("rex").get();
    } catch (const polyglue::RuntimeError& error) {
        return error.details().operation() + "|" + error.details().phase() + "|" + error.details().message();
    }
}

// Hands the Kotlin groomer a shared photo to rinse, awaits the shared photo it returns and reads it.
std::string app::shelter::Setup::rinsed() {
    const std::vector<std::uint8_t> photo{5, 6};
    const auto rinsed = polyglue::ServiceRegistry::get<Groomer>()->rinse(polyglue::DataRef::copy(photo)).get();
    std::string result;
    // clang-format off
    rinsed.read([&](std::span<const std::uint8_t> bytes) {
        for (const auto byte : bytes) {
            result += std::to_string(byte);
        }
    });
    // clang-format on
    return result;
}

// Awaits the stream an async Kotlin operation returns, then reads its brushes in order.
// Hands the Kotlin groomer proofs that hold shared photos and names the caption and bytes of the proof it mounts, so DataRef values cross inside async values both ways.
std::string app::shelter::Setup::mounted() {
    const std::vector<std::uint8_t> dawn{7};
    const std::vector<std::uint8_t> dusk{8, 9};
    const auto proof = polyglue::ServiceRegistry::get<Groomer>()->mount({Proof{polyglue::DataRef::copy(dawn), "dawn"}, Proof{polyglue::DataRef::copy(dusk), "dusk"}}).get();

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

// Hands the Kotlin groomer a collar with a C++ dog and names the dogs it answers with, so dogs cross inside async values both ways.
std::string app::shelter::Setup::tagged() {
    const auto dogs = polyglue::ServiceRegistry::get<Groomer>()->tag(Collar{std::make_shared<CppDog>("bo"), "green"}).get();
    std::string names;

    for (const auto& dog : dogs) {
        names += (names.empty() ? "" : ",") + dog->name();
    }

    return names;
}

// Reads the proofs a Kotlin flow streams and names their captions and bytes, so DataRef values cross inside stream items from Kotlin.
std::string app::shelter::Setup::proofed() {
    auto proofs = polyglue::ServiceRegistry::get<Groomer>()->proofs(2).get().subscribe();
    std::string proofed;

    while (const auto proof = proofs.next()) {
        proofed += "[" + proof->caption + ":";
        // clang-format off
        proof->photo.read([&](std::span<const std::uint8_t> bytes) {
            for (const auto byte : bytes) {
                proofed += std::to_string(byte);
            }
        });
        // clang-format on
        proofed += "]";
    }

    return proofed;
}

// Strolls with the Kotlin groomer, which reports each lap to a C++ callback from its coroutine.
std::string app::shelter::Setup::strolled() {
    std::string laps;
    // clang-format off
    const auto walked = polyglue::ServiceRegistry::get<Groomer>()->stroll(3, [&laps](int32_t lap) {
        laps += std::to_string(lap);
        return lap < 2;
    }).get();
    // clang-format on
    return std::to_string(walked) + ":" + laps;
}

// The Kotlin groomer asks a C++ callback for a dog, which C++ creates and Kotlin names.
std::string app::shelter::Setup::picked() {
    return polyglue::ServiceRegistry::get<Groomer>()->pick([](std::string name) { return std::make_shared<CppDog>(std::move(name)); });
}

// C++ passes the Kotlin groomer no lap callback, then one that accepts even laps.
std::string app::shelter::Setup::listened() {
    const auto groomer = polyglue::ServiceRegistry::get<Groomer>();
    return std::to_string(groomer->listen(4, std::nullopt)) + "," + std::to_string(groomer->listen(4, [](int32_t lap) { return lap % 2 == 0; }));
}

// C++ hands the Kotlin groomer a course lambda that receives a Kotlin lap function, and a coach lambda that returns a C++ lap lambda.
std::string app::shelter::Setup::coursed() {
    const auto groomer = polyglue::ServiceRegistry::get<Groomer>();
    // clang-format off
    const auto counted = groomer->course(4, [](int32_t laps, Lap lap) {
        int32_t accepted = 0;

        for (int32_t index = 1; index <= laps; ++index) {
            accepted += lap(index) ? 1 : 0;
        }

        return accepted;
    });
    // clang-format on
    return std::to_string(counted) + "," + groomer->coach([](int32_t limit) { return [limit](int32_t lap) { return lap < limit; }; });
}

// C++ reads the Kotlin lap functions a Kotlin groomer returns inside values, and hands it a walk of C++ lap lambdas that it keeps.
std::string app::shelter::Setup::walked() {
    const auto groomer = polyglue::ServiceRegistry::get<Groomer>();
    const auto route = groomer->route(2);
    const auto followed = groomer->follow(Walk{"cpp", [](int32_t lap) { return lap % 2 == 1; }, std::nullopt});
    const auto limits = groomer->limits(2);
    const auto attempted = groomer->attempt(2);
    const auto refused = groomer->attempt(0);
    const auto routed = route.lap(1) && !route.lap(2) && route.spare && (*route.spare)(1);
    const auto listed = limits.size() == 2 && !limits[0](1) && limits[1](1);
    const auto tried = attempted.isSuccess() && attempted.value()(1) && !refused.isSuccess() && refused.error() == Refusal::Closed;
    return std::string(routed ? "route" : "no route") + "," + (followed && groomer->refollow(3) && !groomer->refollow(2) ? "follow" : "no follow") + "," + (listed ? "limits" : "no limits") + "," + (tried ? "attempt" : "no attempt");
}

// C++ reads the Kotlin lap functions a Kotlin groomer returns in a variant and a map, and hands it C++ lap lambdas in both.
std::string app::shelter::Setup::strode() {
    const auto groomer = polyglue::ServiceRegistry::get<Groomer>();
    const auto stride = groomer->strideOf(2);
    const auto* paced = std::get_if<Stride::Paced>(&stride.value);
    const auto boards = groomer->boards(2);
    const auto followed = groomer->stride(Stride{Stride::Paced{[](int32_t lap) { return lap == 1; }}}) && !groomer->stride(Stride{Stride::Steady{1}});
    const auto boarded = groomer->board({{"odd", [](int32_t lap) { return lap % 2 == 1; }}, {"even", [](int32_t lap) { return lap % 2 == 0; }}});
    const auto routed = paced != nullptr && paced->value(1) && !paced->value(2);
    const auto listed = boards.size() == 2 && !boards.at(1)(1) && boards.at(2)(1);
    return std::string(routed ? "stride" : "no stride") + "," + (followed ? "follow" : "no follow") + "," + (listed ? "boards" : "no boards") + "," + std::to_string(boarded);
}

// C++ awaits Kotlin lap functions, alone and in a list, and lends the Kotlin groomer a one-shot and an optional C++ lap callback until each operation completes.
std::string app::shelter::Setup::awaited() {
    const auto groomer = polyglue::ServiceRegistry::get<Groomer>();
    const auto pace = groomer->pacing(2).get();
    const auto lineup = groomer->lineup(2).get();
    const auto once = groomer->lapLater([](int32_t lap) { return lap == 1; }).get();
    const auto listened = std::to_string(groomer->listenLater(4, std::nullopt).get()) + "," + std::to_string(groomer->listenLater(4, [](int32_t lap) { return lap % 2 == 0; }).get());
    const auto lined = lineup.size() == 2 && !lineup[0](1) && lineup[1](1);
    return std::string(pace(1) && !pace(2) ? "pacing" : "no pacing") + "," + (lined ? "lineup" : "no lineup") + "," + (once ? "once" : "not once") + "," + listened;
}

// C++ keeps the lap callback the Kotlin groomer returns and calls it after the call returned, also through a copy.
std::string app::shelter::Setup::paced() {
    const auto pace = polyglue::ServiceRegistry::get<Groomer>()->pacer(2);
    const auto copied = pace;
    return std::string(pace(1) ? "go" : "stop") + "," + (copied(2) ? "go" : "stop");
}

std::string app::shelter::Setup::brushed() {
    auto brushes = polyglue::ServiceRegistry::get<Groomer>()->brushes(3).get().subscribe();
    std::string brushed;

    while (const auto brush = brushes.next()) {
        brushed += "[" + *brush + "]";
    }

    return brushed;
}
