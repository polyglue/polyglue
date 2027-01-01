#ifndef CONFORMANCE_PAIRS_CPP_CONSUMER_HPP
#define CONFORMANCE_PAIRS_CPP_CONSUMER_HPP

#include <memory>
#include <pairs/Partner.hpp>
#include <string>
#include <utility>

#include "cpp-cases.hpp"
#include "cpp-recorder.hpp"

namespace conformance::pairs {

// Calls every operation of a partner from C++ and records each passed case.
class CppConsumer {
   public:
    CppConsumer(std::shared_ptr<Partner> partner, std::string provider) : storedPartner(std::move(partner)), storedRecorder(std::move(provider)) {}

    void verify() const {
        storedRecorder.run(*storedPartner, CppCases::booleans(), &Partner::nextBool, &Partner::echoBool);
        storedRecorder.run(*storedPartner, CppCases::numbers<std::int8_t>("int8"), &Partner::nextInt8, &Partner::echoInt8);
        storedRecorder.run(*storedPartner, CppCases::numbers<std::int16_t>("int16"), &Partner::nextInt16, &Partner::echoInt16);
        storedRecorder.run(*storedPartner, CppCases::numbers<std::int32_t>("int32"), &Partner::nextInt32, &Partner::echoInt32);
        storedRecorder.run(*storedPartner, CppCases::numbers<std::int64_t>("int64"), &Partner::nextInt64, &Partner::echoInt64);
        storedRecorder.run(*storedPartner, CppCases::numbers<std::uint8_t>("uint8"), &Partner::nextUint8, &Partner::echoUint8);
        storedRecorder.run(*storedPartner, CppCases::numbers<std::uint16_t>("uint16"), &Partner::nextUint16, &Partner::echoUint16);
        storedRecorder.run(*storedPartner, CppCases::numbers<std::uint32_t>("uint32"), &Partner::nextUint32, &Partner::echoUint32);
        storedRecorder.run(*storedPartner, CppCases::numbers<std::uint64_t>("uint64"), &Partner::nextUint64, &Partner::echoUint64);
        storedRecorder.run(*storedPartner, CppCases::numbers<float>("float32"), &Partner::nextFloat32, &Partner::echoFloat32);
        storedRecorder.run(*storedPartner, CppCases::numbers<double>("float64"), &Partner::nextFloat64, &Partner::echoFloat64);
        storedRecorder.run(*storedPartner, CppCases::texts(), &Partner::nextText, &Partner::echoText);
        storedRecorder.run(*storedPartner, CppCases::bytes(), &Partner::nextBytes, &Partner::echoBytes);
        verifyMalformedText();
    }

   private:
    // Text that is not valid UTF-8 never reaches the provider, and a provider that returns it fails its call.
    void verifyMalformedText() const {
        const auto sent = CppRecorder::failure([this] { storedPartner->echoText(CppCases::malformedText()); });
        const auto received = CppRecorder::failure([this] { storedPartner->malformedText(); });
        storedRecorder.require(sent == polyglue::Status::InvalidArgument && received != polyglue::Status::Ok, "strings.string.invalid-encoding", "invalid-values");
    }

    std::shared_ptr<Partner> storedPartner;
    CppRecorder storedRecorder;
};

}  // namespace conformance::pairs

#endif
