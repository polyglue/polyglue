#ifndef POLYGLUE_KOTLIN_LIST_PROVIDER_H
#define POLYGLUE_KOTLIN_LIST_PROVIDER_H

#include <arrays/ListStore.hpp>
#include <arrays/Series.hpp>
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

class KotlinListProvider final : public arrays::ListStore {
   public:
    arrays::Series echo(arrays::Series input) override { return input; }

    polyglue::Result<std::vector<float>, std::vector<bool>> inspect(std::optional<std::vector<float>> input) override {
        using Outcome = polyglue::Result<std::vector<float>, std::vector<bool>>;
        return input ? Outcome::success(*input) : Outcome::failure({true, false, true});
    }

    void measure(std::string label, std::vector<double> readings, polyglue::Completion<std::vector<double>> completion) override {
        if (label != "x") {
            completion.fail(polyglue::Status::InvalidArgument);
            return;
        }

        completion.complete(readings);
    }

    std::vector<std::string> texts(std::vector<std::string> input) override { return input; }

    void transfer(std::string label, std::optional<arrays::Series> input, polyglue::Completion<polyglue::Result<arrays::Series, std::vector<std::vector<std::uint8_t>>>> completion) override {
        using Outcome = polyglue::Result<arrays::Series, std::vector<std::vector<std::uint8_t>>>;

        if (label != "x") {
            completion.fail(polyglue::Status::InvalidArgument);
            return;
        }

        completion.complete(input ? Outcome::success(*input) : Outcome::failure({{0, 255}, {}}));
    }
};

#endif
