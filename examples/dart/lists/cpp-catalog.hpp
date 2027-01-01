#ifndef POLYGLUE_EXAMPLE_CPP_CATALOG_HPP
#define POLYGLUE_EXAMPLE_CPP_CATALOG_HPP

#include <algorithm>
#include <catalog/Availability.hpp>
#include <catalog/AvailabilitySource.hpp>
#include <catalog/Catalog.hpp>
#include <catalog/Selection.hpp>
#include <catalog/Sharing.hpp>
#include <cstdint>
#include <memory>
#include <polyglue/runtime-error.hpp>
#include <polyglue/status.hpp>
#include <vector>

namespace app::catalog {

// Answers the Dart lists check: it echoes and reverses enum and flags lists, returns a raw value the enum does not declare and calls a Dart source with valid and invalid availabilities.
class CppCatalog final : public Catalog {
   public:
    Selection echo(Selection input) override {
        return input;
    }

    std::vector<Availability> availabilities(std::vector<Availability> input) override {
        std::reverse(input.begin(), input.end());
        return input;
    }

    std::vector<Sharing> grants(std::vector<Sharing> input) override {
        std::reverse(input.begin(), input.end());
        return input;
    }

    std::vector<Availability> unknownAvailability() override {
        const auto undeclared = static_cast<Availability>(3);
        return {Availability::Active, undeclared};
    }

    int32_t forward(std::shared_ptr<AvailabilitySource> source) override {
        return source->count({Availability::Pending, Availability::Active, Availability::Pending});
    }

    // An undeclared raw value never reaches the Dart implementation, so the caller receives the typed rejection.
    int32_t reject(std::shared_ptr<AvailabilitySource> source) override {
        const auto undeclared = static_cast<Availability>(3);

        try {
            return source->count({undeclared});
        } catch (const polyglue::RuntimeError& error) {
            return -static_cast<int32_t>(error.status());
        }
    }
};

}  // namespace app::catalog

#endif
