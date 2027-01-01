#ifndef POLYGLUE_DART_LIST_PROVIDER_H
#define POLYGLUE_DART_LIST_PROVIDER_H

#include <arrays/ListRecording.hpp>
#include <arrays/ListStore.hpp>
#include <optional>
#include <string>
#include <vector>

class ListProvider final : public arrays::ListStore {
   public:
    arrays::ListRecording lists(arrays::ListRecording input) override { return input; }

    std::vector<std::uint8_t> numbers(std::vector<std::uint8_t> input) override { return input; }

    void transfer(std::string label, std::optional<arrays::ListRecording> input, polyglue::Completion<polyglue::Result<arrays::ListRecording, std::vector<std::vector<std::uint8_t>>>> completion) override {
        using Outcome = polyglue::Result<arrays::ListRecording, std::vector<std::vector<std::uint8_t>>>;

        if (label != "x") {
            completion.fail(polyglue::Status::InvalidArgument);
            return;
        }

        auto outcome = input ? Outcome::success(*input) : Outcome::failure({{0, 255}, {}});
        completion.complete(outcome);
    }
};

#endif
