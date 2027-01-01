#include <advanced/Tint.hpp>
#include <cstdint>
#include <memory>
#include <polyglue/data-ref.hpp>
#include <span>
#include <string>
#include <vector>

#include "cpp-darkroom.hpp"
#include "cpp-keeper.hpp"
#include "cpp-timer.hpp"

std::shared_ptr<app::advanced::Keeper> app::advanced::Keeper::create() {
    return std::make_shared<fixture::CppKeeper>();
}

std::shared_ptr<app::advanced::Darkroom> app::advanced::Darkroom::create() {
    return std::make_shared<fixture::CppDarkroom>();
}

// Lends a JavaScript function a photo to tint and a shared negative, and reads the print it returns, so buffers reach a JavaScript callback and come back.
std::string app::advanced::Darkroom::tint(Tint tint) {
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

// Hands a JavaScript retoucher a proof, a list, an optional and a result that hold shared photos, and reads what it returns, so a DataRef inside other values reaches JavaScript and comes back.
std::string app::advanced::Darkroom::frame(std::shared_ptr<Retoucher> retoucher) {
    const std::vector<std::uint8_t> photo{5, 6};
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
    const auto framed = retoucher->frame(Proof{polyglue::DataRef::copy(photo), "dawn"});
    result += framed.caption + ":";
    append(framed.photo);
    result += "|";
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

    const std::vector<std::uint8_t> dawn{5};
    const std::vector<std::uint8_t> dusk{6};

    for (const auto& [name, shelved] : retoucher->shelve({{"dawn", polyglue::DataRef::copy(dawn)}, {"dusk", polyglue::DataRef::copy(dusk)}})) {
        result += "|" + name + ":";
        append(shelved);
    }

    return result;
}

// Lends a JavaScript retoucher views of a photo, pins a shared photo with it and reads the photo it prints, so buffers reach a JavaScript implementation and come back.
std::string app::advanced::Darkroom::retouch(std::shared_ptr<Retoucher> retoucher) {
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

std::shared_ptr<app::advanced::Timer> app::advanced::Timer::shared() {
    static const auto instance = std::make_shared<fixture::CppTimer>();
    return instance;
}

// Sets the alarm and finishes the operation, or fails it with a message the caller receives.
void app::advanced::Timer::alarm(std::string label, std::int32_t minutes, polyglue::Completion<std::string> completion) {
    if (minutes <= 0) {
        (void)completion.fail(polyglue::Status::InvalidArgument, "minutes must be positive");
        return;
    }

    (void)completion.complete(label + " in " + std::to_string(minutes) + " minutes");
}
