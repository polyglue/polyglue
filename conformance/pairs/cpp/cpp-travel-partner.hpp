#ifndef CONFORMANCE_PAIRS_CPP_TRAVEL_PARTNER_HPP
#define CONFORMANCE_PAIRS_CPP_TRAVEL_PARTNER_HPP

#include <hosts/distance.hpp>
#include <hosts/mark.hpp>
#include <optional>
#include <pairs/Journey.hpp>
#include <pairs/TravelPartner.hpp>
#include <rails/Gauge.hpp>
#include <rails/Rail.hpp>
#include <roads/Road.hpp>
#include <units/Span.hpp>
#include <units/Width.hpp>
#include <utility>
#include <vector>

namespace conformance::pairs {

// The partner that C++ implements for external types and the types of other modules.
class CppTravelPartner final : public TravelPartner {
   public:
    hosts::Mark nextMark(hosts::Mark mark) override {
        storedMark = follow(mark);
        return storedMark;
    }

    hosts::Mark keptMark() override { return storedMark; }

    void laterMark(hosts::Mark mark, polyglue::Completion<hosts::Mark> completion) override { completion.complete(follow(mark)); }

    hosts::Mark wrongMark() override { return hosts::Mark("wrong", -1.0); }

    hosts::Distance twice(hosts::Distance length) override { return hosts::Distance(length.meters() * 2); }

    std::vector<std::optional<hosts::Distance>> twiceAll(std::vector<units::Span> spans, std::optional<hosts::Distance> extra) override {
        std::vector<std::optional<hosts::Distance>> answer;

        for (const auto& span : spans) {
            answer.emplace_back(twice(span.length));
        }

        answer.push_back(extra ? std::optional(twice(*extra)) : std::nullopt);
        return answer;
    }

    roads::Road widen(roads::Road way) override { return roads::Road{way.name + "+", units::Span{way.span.start, twice(way.span.length)}}; }

    void wrongGauge(rails::Gauge, polyglue::Completion<rails::Gauge> completion) override { completion.complete(rails::Gauge{units::Width{hosts::Distance(-1.0)}}); }

    units::Span combine(roads::Road way, rails::Rail rail) override { return units::Span{way.span.start, hosts::Distance(way.span.length.meters() + rail.span.length.meters())}; }

    Journey plan(roads::Road way, rails::Rail rail) override {
        const hosts::Distance total(combine(way, rail).length.meters() + rail.gauge.meters());
        return Journey{std::move(way), std::move(rail), total};
    }

   private:
    static hosts::Mark follow(const hosts::Mark& mark) { return hosts::Mark(mark.label() + "+", mark.weight() * 2); }

    hosts::Mark storedMark{"", 0.0};
};

}  // namespace conformance::pairs

#endif
