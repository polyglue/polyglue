#ifndef CONFORMANCE_PAIRS_CPP_RECORDER_HPP
#define CONFORMANCE_PAIRS_CPP_RECORDER_HPP

#include <pairs/Roster.hpp>
#include <stdexcept>
#include <string>
#include <utility>

#include "cpp-cases.hpp"

namespace conformance::pairs {

// Compares the answers of one partner and records each passed case.
class CppRecorder {
   public:
    explicit CppRecorder(std::string provider) : storedProvider(std::move(provider)) {}

    template <typename P, typename T>
    void run(P& partner, const CppCases::Table<T>& table, T (P::*next)(T), T (P::*echo)(T)) const {
        for (const auto& [name, value] : table) {
            const T answer = (partner.*next)(value);
            require(CppCases::same<T>(answer, CppCases::follow<T>(table, value)), name, "input-output");
            const T echoed = (partner.*echo)(value);
            require(CppCases::same<T>(echoed, value), name, "round-trip");
        }
    }

    template <typename Operation>
    static polyglue::Status failure(const Operation& operation) {
        try {
            operation();
        } catch (const polyglue::RuntimeError& error) {
            return error.status();
        }

        return polyglue::Status::Ok;
    }

    void require(bool condition, const std::string& name, const std::string& usage) const {
        if (!condition) {
            throw std::runtime_error(name + " " + usage + " cpp->" + storedProvider + " returned another value");
        }

        // A value without a name is only checked, because its case has one more value after it.
        if (!name.empty()) {
            Roster::passed(name, usage, "cpp", storedProvider);
        }
    }

   private:
    std::string storedProvider;
};

}  // namespace conformance::pairs

#endif
