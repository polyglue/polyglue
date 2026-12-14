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
    static const auto instance = Timer::wrap(std::make_shared<fixture::CppTimer>());
    return instance;
}
