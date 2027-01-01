#ifndef CONFORMANCE_PAIRS_CPP_MODEL_PARTNER_HPP
#define CONFORMANCE_PAIRS_CPP_MODEL_PARTNER_HPP

#include <algorithm>
#include <map>
#include <optional>
#include <pairs/Buyer.hpp>
#include <pairs/BuyerPage.hpp>
#include <pairs/Constants.hpp>
#include <pairs/Level.hpp>
#include <pairs/ModelPartner.hpp>
#include <pairs/Order.hpp>
#include <pairs/Payment.hpp>
#include <set>
#include <string>
#include <utility>
#include <vector>

namespace conformance::pairs {

// The partner that C++ implements for collections, records, variants, optional values and results.
class CppModelPartner final : public ModelPartner {
   public:
    std::vector<int32_t> nextCounts(std::vector<int32_t> value) override {
        return extended(std::move(value), 9);
    }

    std::vector<std::string> nextNames(std::vector<std::string> value) override {
        return extended(std::move(value), std::string("end"));
    }

    std::vector<std::vector<int32_t>> nextRows(std::vector<std::vector<int32_t>> value) override {
        return extended(std::move(value), std::vector<int32_t>{9});
    }

    std::set<std::string> nextTags(std::set<std::string> value) override {
        value.insert("new");
        return value;
    }

    std::map<std::string, int32_t> nextPrices(std::map<std::string, int32_t> value) override {
        for (auto& [name, price] : value) {
            ++price;
        }

        return value;
    }

    std::map<std::string, std::vector<int32_t>> nextGroups(std::map<std::string, std::vector<int32_t>> value) override {
        for (auto& [name, group] : value) {
            group = extended(std::move(group), 9);
        }

        return value;
    }

    Payment nextPayment(Payment value) override {
        const Payment cash{Payment::Cash{}};
        const Payment paid{Payment::Card{"paid"}};
        return value == cash ? paid : value == paid ? cash
                                                    : value;
    }

    BuyerPage nextPage(BuyerPage value) override {
        value.items.push_back(Buyer{"last", Level::High});
        ++value.next;
        return value;
    }

    Order nextOrder(Order value) override {
        return Order{value.buyer, nextCounts(value.counts), nextNames(value.names), nextRows(value.rows), nextTags(value.tags), nextPrices(value.prices), nextGroups(value.groups), nextPayment(value.payment), nextPage(value.page)};
    }

    std::vector<Order> reversedOrders(std::vector<Order> value) override {
        std::reverse(value.begin(), value.end());
        return value;
    }

    int32_t addLimit(int32_t value) override {
        return value + LIMIT;
    }

    std::optional<std::string> nextNote(std::optional<std::string> value) override {
        if (!value) {
            return "found";
        }

        return *value == "found" ? std::nullopt : value;
    }

    std::vector<std::optional<Buyer>> nextBuyers(std::vector<std::optional<Buyer>> value) override {
        return extended(std::move(value), std::optional<Buyer>());
    }

    polyglue::Result<std::string, Level> nextOutcome(polyglue::Result<std::string, Level> value) override {
        using Outcome = polyglue::Result<std::string, Level>;

        if (value.isSuccess()) {
            return value.value() == "fine" ? Outcome::failure(Level::High) : value;
        }

        return value.error() == Level::High ? Outcome::success("fine") : value;
    }

    polyglue::Result<void, std::string> nextDone(polyglue::Result<void, std::string> value) override {
        using Done = polyglue::Result<void, std::string>;

        if (value.isSuccess()) {
            return Done::failure("undone");
        }

        return value.error() == "undone" ? Done::success() : value;
    }

    polyglue::Result<BuyerPage, std::string> nextPages(polyglue::Result<BuyerPage, std::string> value) override {
        return value.isSuccess() ? polyglue::Result<BuyerPage, std::string>::success(nextPage(value.value())) : value;
    }

    std::vector<int32_t> echoCounts(std::vector<int32_t> value) override { return value; }
    std::vector<std::string> echoNames(std::vector<std::string> value) override { return value; }
    std::vector<std::vector<int32_t>> echoRows(std::vector<std::vector<int32_t>> value) override { return value; }
    std::set<std::string> echoTags(std::set<std::string> value) override { return value; }
    std::map<std::string, int32_t> echoPrices(std::map<std::string, int32_t> value) override { return value; }
    std::map<std::string, std::vector<int32_t>> echoGroups(std::map<std::string, std::vector<int32_t>> value) override { return value; }
    Payment echoPayment(Payment value) override { return value; }
    BuyerPage echoPage(BuyerPage value) override { return value; }
    Order echoOrder(Order value) override { return value; }
    std::optional<std::string> echoNote(std::optional<std::string> value) override { return value; }
    std::vector<std::optional<Buyer>> echoBuyers(std::vector<std::optional<Buyer>> value) override { return value; }
    polyglue::Result<std::string, Level> echoOutcome(polyglue::Result<std::string, Level> value) override { return value; }
    polyglue::Result<void, std::string> echoDone(polyglue::Result<void, std::string> value) override { return value; }
    polyglue::Result<BuyerPage, std::string> echoPages(polyglue::Result<BuyerPage, std::string> value) override { return value; }

   private:
    template <typename T>
    static std::vector<T> extended(std::vector<T> values, T last) {
        std::reverse(values.begin(), values.end());
        values.push_back(std::move(last));
        return values;
    }
};

}  // namespace conformance::pairs

#endif
