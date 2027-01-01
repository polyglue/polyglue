#include <cstdint>
#include <darkroom/Tint.hpp>
#include <memory>
#include <polyglue/data-ref.hpp>
#include <span>
#include <string>
#include <vector>

#include "cpp-darkroom.hpp"

std::shared_ptr<darkroom::Darkroom> darkroom::Darkroom::create() {
    return std::make_shared<CppDarkroom>();
}

// Develops the roll and finishes the operation, or fails it with a message the caller receives.
void darkroom::Darkroom::expose(std::string roll, std::int32_t seconds, polyglue::Completion<std::string> completion) {
    if (seconds <= 0) {
        (void)completion.fail(polyglue::Status::InvalidArgument, "seconds must be positive");
        return;
    }

    (void)completion.complete(roll + " exposed for " + std::to_string(seconds) + " seconds");
}

// Lends a Dart function a photo to tint and a shared negative, and reads the print it returns, so buffers reach a Dart callback and come back.
std::string darkroom::Darkroom::tint(Tint tint) {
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

// Hands a Dart retoucher a proof, a list, an optional and a result that hold shared photos, and reads what it returns, so a DataRef inside other values reaches Dart and comes back.
std::string darkroom::Darkroom::frame(std::shared_ptr<Retoucher> retoucher) {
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

// Lends a Dart retoucher views of a photo, pins a shared photo with it and reads the photo it prints, so buffers reach a Dart implementation and come back.
std::string darkroom::Darkroom::retouch(std::shared_ptr<Retoucher> retoucher) {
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
