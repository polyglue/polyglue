#ifndef CONFORMANCE_PAIRS_CPP_CONSUMER_HPP
#define CONFORMANCE_PAIRS_CPP_CONSUMER_HPP

#include <memory>
#include <stdexcept>
#include <string>
#include <utility>

#include "cpp-cases.hpp"
#include "pairs.hpp"

namespace conformance::pairs {

// Calls every operation of a partner from C++ and records each passed case.
class CppConsumer {
   public:
    CppConsumer(std::shared_ptr<Partner> partner, std::string provider) : storedPartner(std::move(partner)), storedProvider(std::move(provider)) {}

    void verify() const {
        run(CppCases::booleans(), &Partner::nextBool, &Partner::echoBool);
        run(CppCases::numbers<std::int8_t>("int8"), &Partner::nextInt8, &Partner::echoInt8);
        run(CppCases::numbers<std::int16_t>("int16"), &Partner::nextInt16, &Partner::echoInt16);
        run(CppCases::numbers<std::int32_t>("int32"), &Partner::nextInt32, &Partner::echoInt32);
        run(CppCases::numbers<std::int64_t>("int64"), &Partner::nextInt64, &Partner::echoInt64);
        run(CppCases::numbers<std::uint8_t>("uint8"), &Partner::nextUint8, &Partner::echoUint8);
        run(CppCases::numbers<std::uint16_t>("uint16"), &Partner::nextUint16, &Partner::echoUint16);
        run(CppCases::numbers<std::uint32_t>("uint32"), &Partner::nextUint32, &Partner::echoUint32);
        run(CppCases::numbers<std::uint64_t>("uint64"), &Partner::nextUint64, &Partner::echoUint64);
        run(CppCases::numbers<float>("float32"), &Partner::nextFloat32, &Partner::echoFloat32);
        run(CppCases::numbers<double>("float64"), &Partner::nextFloat64, &Partner::echoFloat64);
        run(CppCases::texts(), &Partner::nextText, &Partner::echoText);
        run(CppCases::bytes(), &Partner::nextBytes, &Partner::echoBytes);
        verifyMalformedText();
    }

   private:
    template <typename T>
    void run(const CppCases::Table<T>& table, T (Partner::*next)(T), T (Partner::*echo)(T)) const {
        for (const auto& [name, value] : table) {
            const T answer = (storedPartner.get()->*next)(value);
            require(CppCases::same<T>(answer, CppCases::follow<T>(table, value)), name, "input-output");
            const T echoed = (storedPartner.get()->*echo)(value);
            require(CppCases::same<T>(echoed, value), name, "round-trip");
        }
    }

    // Text that is not valid UTF-8 never reaches the provider, and a provider that returns it fails its call.
    void verifyMalformedText() const {
        const auto sent = failure([this] { storedPartner->echoText(CppCases::malformedText()); });
        const auto received = failure([this] { storedPartner->malformedText(); });
        require(sent == polyglue::Status::InvalidArgument && received != polyglue::Status::Ok, "strings.string.invalid-encoding", "invalid-values");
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

        Roster::passed(name, usage, "cpp", storedProvider);
    }

    std::shared_ptr<Partner> storedPartner;
    std::string storedProvider;
};

}  // namespace conformance::pairs

#endif
