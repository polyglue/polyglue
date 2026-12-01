#ifndef POLYGLUE_DART_LIST_PROVIDER_H
#define POLYGLUE_DART_LIST_PROVIDER_H

#include <optional>
#include <string>
#include <vector>

#include "polyglue-native.hpp"

class ListProvider final : public arrays::ListStore::Provider {
   public:
    arrays::ListPacket lists(arrays::ListPacket input) override { return input; }

    std::vector<std::uint8_t> numbers(std::vector<std::uint8_t> input) override { return input; }

    void transfer(std::string label, std::optional<arrays::ListPacket> input, polyglue::Completion<polyglue::Result<arrays::ListPacket, std::vector<std::vector<std::uint8_t>>>> completion) override {
        using Outcome = polyglue::Result<arrays::ListPacket, std::vector<std::vector<std::uint8_t>>>;

        if (label != "x") {
            completion.fail(polyglue::Status::InvalidArgument);
            return;
        }

        auto outcome = input ? Outcome::success(*input) : Outcome::failure({{0, 255}, {}});
        completion.complete(outcome);
    }
};

#endif
