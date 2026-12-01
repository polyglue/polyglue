#ifndef POLYGLUE_EXAMPLE_CPP_CATALOG_HPP
#define POLYGLUE_EXAMPLE_CPP_CATALOG_HPP

#include <polyglue/runtime-error.hpp>
#include <polyglue/status-code.hpp>

#include <algorithm>
#include <cstdint>
#include <memory>
#include <vector>

#include "polyglue-native.hpp"

namespace app::catalog {

// Answers the Dart lists check: it echoes and reverses enum and flags lists, returns a raw value the enum does not declare and calls a Dart source with valid and invalid modes.
class CppCatalog final : public Catalog {
   public:
    Selection echo(Selection input) override {
        return input;
    }

    std::vector<Mode> modes(std::vector<Mode> input) override {
        std::reverse(input.begin(), input.end());
        return input;
    }

    std::vector<Access> grants(std::vector<Access> input) override {
        std::reverse(input.begin(), input.end());
        return input;
    }

    std::vector<Mode> unknownMode() override {
        const auto undeclared = static_cast<Mode>(3);
        return {Mode::Active, undeclared};
    }

    int32_t forward(std::shared_ptr<ModeSource> source) override {
        return source->count({Mode::Pending, Mode::Active, Mode::Pending});
    }

    // An undeclared raw value never reaches the Dart implementation, so the caller receives the typed rejection.
    int32_t reject(std::shared_ptr<ModeSource> source) override {
        const auto undeclared = static_cast<Mode>(3);

        try {
            return source->count({undeclared});
        } catch (const polyglue::RuntimeError& error) {
            return -static_cast<int32_t>(polyglue::StatusCode::code(error.status()));
        }
    }
};

}  // namespace app::catalog

#endif
