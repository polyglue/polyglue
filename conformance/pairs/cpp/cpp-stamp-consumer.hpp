#ifndef CONFORMANCE_PAIRS_CPP_STAMP_CONSUMER_HPP
#define CONFORMANCE_PAIRS_CPP_STAMP_CONSUMER_HPP

#include <memory>
#include <pairs/Access.hpp>
#include <pairs/Badge.hpp>
#include <pairs/StampPartner.hpp>
#include <string>
#include <utility>
#include <vector>

#include "cpp-recorder.hpp"
#include "cpp-stamp-cases.hpp"

namespace conformance::pairs {

// Calls every operation of a stamp partner from C++ and records each passed case.
class CppStampConsumer {
   public:
    CppStampConsumer(std::shared_ptr<StampPartner> partner, std::string provider) : storedPartner(std::move(partner)), storedRecorder(std::move(provider)) {}

    void verify() const {
        storedRecorder.run(*storedPartner, CppStampCases::dates(), &StampPartner::nextDate, &StampPartner::echoDate);
        storedRecorder.run(*storedPartner, CppStampCases::times(), &StampPartner::nextTime, &StampPartner::echoTime);
        storedRecorder.run(*storedPartner, CppStampCases::timestamps(), &StampPartner::nextTimestamp, &StampPartner::echoTimestamp);
        storedRecorder.run(*storedPartner, CppStampCases::durations(), &StampPartner::nextDuration, &StampPartner::echoDuration);
        storedRecorder.run(*storedPartner, CppStampCases::uuids(), &StampPartner::nextUuid, &StampPartner::echoUuid);
        storedRecorder.run(*storedPartner, CppStampCases::levels(), &StampPartner::nextLevel, &StampPartner::echoLevel);
        storedRecorder.run(*storedPartner, CppStampCases::accesses(), &StampPartner::nextAccess, &StampPartner::echoAccess);
        verifyBadges();
        verifyRejections();
    }

   private:
    // Enums and flags travel as record fields and inside list elements.
    void verifyBadges() const {
        const auto badges = CppStampCases::badges();
        const Badge low = badges[0].second;
        const Badge high = badges[1].second;
        const bool fields = storedPartner->nextBadge(low) == high;
        const bool elements = storedPartner->reversedBadges({low, low, high}) == std::vector<Badge>{high, low, low};
        storedRecorder.require(fields && elements, "named-types.enum.members", "record-and-collection");
        storedRecorder.require(fields && elements, "named-types.flags.combined", "record-and-collection");
    }

    // A value outside its type never reaches the provider, and a provider that returns one fails its call. C++ cannot build flags with unknown bits.
    void verifyRejections() const {
        const auto sentDate = CppRecorder::failure([this] { storedPartner->echoDate(CppStampCases::distantDate()); });
        const auto receivedDate = CppRecorder::failure([this] { storedPartner->distantDate(); });
        storedRecorder.require(sentDate == polyglue::Status::InvalidArgument && receivedDate != polyglue::Status::Ok, "time-uuid.date.out-of-range", "invalid-values");
        const auto sentLevel = CppRecorder::failure([this] { storedPartner->echoLevel(CppStampCases::unknownLevel()); });
        const auto receivedLevel = CppRecorder::failure([this] { storedPartner->unknownLevel(); });
        storedRecorder.require(sentLevel == polyglue::Status::InvalidArgument && receivedLevel != polyglue::Status::Ok, "named-types.enum.unknown-value", "invalid-values");
        const auto builtAccess = CppRecorder::failure([] { Access::fromBits(4); });
        const auto receivedAccess = CppRecorder::failure([this] { storedPartner->unknownAccess(); });
        storedRecorder.require(builtAccess == polyglue::Status::InvalidArgument && receivedAccess != polyglue::Status::Ok, "named-types.flags.unknown-bits", "invalid-values");
    }

    std::shared_ptr<StampPartner> storedPartner;
    CppRecorder storedRecorder;
};

}  // namespace conformance::pairs

#endif
