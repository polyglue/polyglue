#ifndef CONFORMANCE_PAIRS_CPP_TRAVEL_CONSUMER_HPP
#define CONFORMANCE_PAIRS_CPP_TRAVEL_CONSUMER_HPP

#include <hosts/distance.hpp>
#include <hosts/mark.hpp>
#include <memory>
#include <optional>
#include <pairs/TravelPartner.hpp>
#include <rails/Gauge.hpp>
#include <rails/Rail.hpp>
#include <roads/Road.hpp>
#include <string>
#include <units/Span.hpp>
#include <units/Width.hpp>
#include <utility>
#include <vector>

#include "cpp-recorder.hpp"
#include "cpp-waiter.hpp"

namespace conformance::pairs {

// Passes the classes of C++ and the types of other modules to a partner and records each passed case.
class CppTravelConsumer {
   public:
    CppTravelConsumer(std::shared_ptr<TravelPartner> partner, std::string provider) : storedPartner(std::move(partner)), storedRecorder(std::move(provider)) {}

    void verify() const {
        verifyTypes();
        verifyModules();
    }

   private:
    using Distances = std::vector<std::optional<hosts::Distance>>;

    void verifyTypes() const {
        requireType(storedPartner->nextMark(hosts::Mark("pin", 1.5)) == hosts::Mark("pin+", 3.0), "descriptor-resolution");
        const std::vector<units::Span> spans{units::Span{"a", hosts::Distance(1.0)}, units::Span{"b", hosts::Distance(2.5)}};
        const Distances all{hosts::Distance(2.0), hosts::Distance(5.0), hosts::Distance(8.0)};
        const Distances some{hosts::Distance(2.0), hosts::Distance(5.0), std::nullopt};
        requireType(storedPartner->twiceAll(spans, hosts::Distance(4.0)) == all && storedPartner->twiceAll(spans, std::nullopt) == some, "both-conversions");
        const auto sent = CppRecorder::failure([this] { storedPartner->nextMark(hosts::Mark("pin", -1.0)); });
        const auto received = CppRecorder::failure([this] { storedPartner->wrongMark(); });
        requireType(sent == polyglue::Status::ConversionFailed && received == polyglue::Status::ConversionFailed && rejectsRecords(), "invalid-input");
        requireType(storedPartner->keptMark() == hosts::Mark("pin+", 3.0) && CppWaiter::answer(storedPartner->laterMark(hosts::Mark("late", 2.0))) == hosts::Mark("late+", 4.0), "lifetime");
        requireType(storedPartner->twice(hosts::Distance(21.5)) == hosts::Distance(43.0), "separate-module-import");
    }

    // Records of other modules hold a distance that its adapter rejects, in a call and in an async argument and result.
    bool rejectsRecords() const {
        const auto gauge = [](double width) { return rails::Gauge{units::Width{hosts::Distance(width)}}; };
        const roads::Road wrong{"A1", units::Span{"north", hosts::Distance(-1.0)}};
        const auto sent = CppRecorder::failure([this, &wrong] { storedPartner->widen(wrong); });
        const auto started = CppRecorder::failure([this, &gauge] { CppWaiter::answer(storedPartner->wrongGauge(gauge(-1.0))); });
        const auto received = CppRecorder::failure([this, &gauge] { CppWaiter::answer(storedPartner->wrongGauge(gauge(1.0))); });
        return sent == polyglue::Status::ConversionFailed && started == polyglue::Status::ConversionFailed && received == polyglue::Status::ConversionFailed;
    }

    void verifyModules() const {
        const roads::Road way{"A1", units::Span{"north", hosts::Distance(10.0)}};
        const rails::Rail rail{hosts::Distance(1.5), units::Span{"south", hosts::Distance(3.0)}};
        const Distances lengths{hosts::Distance(20.0), hosts::Distance(6.0), std::nullopt};
        requireModule(storedPartner->twiceAll({way.span, rail.span}, std::nullopt) == lengths, "imports");
        requireModule(same(storedPartner->widen(way), roads::Road{"A1+", units::Span{"north", hosts::Distance(20.0)}}), "aliases");
        requireModule(same(storedPartner->combine(way, rail), units::Span{"north", hosts::Distance(13.0)}), "independent-paths");
        const auto journey = storedPartner->plan(way, rail);
        requireModule(same(journey.way, way) && journey.rail.gauge == rail.gauge && same(journey.rail.span, rail.span) && journey.total == hosts::Distance(14.5), "dependency-graph");
    }

    // A record that holds a class of the host has no comparison of its own, because only the host knows when two of them are equal.
    static bool same(const units::Span& left, const units::Span& right) { return left.start == right.start && left.length == right.length; }

    static bool same(const roads::Road& left, const roads::Road& right) { return left.name == right.name && same(left.span, right.span); }

    void requireType(bool condition, const std::string& name) const { storedRecorder.require(condition, "external-types.external." + name, "custom-type"); }

    void requireModule(bool condition, const std::string& name) const { storedRecorder.require(condition, "modules.module." + name, "input-output"); }

    std::shared_ptr<TravelPartner> storedPartner;
    CppRecorder storedRecorder;
};

}  // namespace conformance::pairs

#endif
