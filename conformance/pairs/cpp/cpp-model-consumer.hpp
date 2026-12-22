#ifndef CONFORMANCE_PAIRS_CPP_MODEL_CONSUMER_HPP
#define CONFORMANCE_PAIRS_CPP_MODEL_CONSUMER_HPP

#include <algorithm>
#include <memory>
#include <optional>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>

#include "cpp-model-partner.hpp"
#include "cpp-recorder.hpp"
#include "pairs.hpp"

namespace conformance::pairs {

// Calls every operation of a model partner from C++ and records each passed case. The C++ partner computes the expected answers.
class CppModelConsumer {
   public:
    CppModelConsumer(std::shared_ptr<ModelPartner> partner, std::string provider) : storedPartner(std::move(partner)), storedRecorder(std::move(provider)) {}

    void verify() const {
        verifyFields();
        verifyVariantsAndConstant();
        verifyOrders();
        verifyOptionalsAndResults();
    }

   private:
    void verifyFields() const {
        run("collections.array.empty", storedPlain.counts, &ModelPartner::nextCounts, &ModelPartner::echoCounts);
        run("collections.array.large", storedFull.counts, &ModelPartner::nextCounts, &ModelPartner::echoCounts);
        run("collections.list.empty", storedPlain.names, &ModelPartner::nextNames, &ModelPartner::echoNames);
        run("collections.list.large", storedFull.names, &ModelPartner::nextNames, &ModelPartner::echoNames);
        run("collections.list.duplicates", storedRepeated.names, &ModelPartner::nextNames, &ModelPartner::echoNames);
        run("collections.list.nested", storedPlain.rows, &ModelPartner::nextRows, &ModelPartner::echoRows);
        run("collections.set.empty", storedPlain.tags, &ModelPartner::nextTags, &ModelPartner::echoTags);
        run("collections.set.duplicates", storedRepeated.tags, &ModelPartner::nextTags, &ModelPartner::echoTags);
        run("collections.map.empty", storedPlain.prices, &ModelPartner::nextPrices, &ModelPartner::echoPrices);
        run("collections.map.keys", storedRepeated.prices, &ModelPartner::nextPrices, &ModelPartner::echoPrices);
        run("collections.map.nested", storedPlain.groups, &ModelPartner::nextGroups, &ModelPartner::echoGroups);
        run("named-types.record.defaults", storedPlain, &ModelPartner::nextOrder, &ModelPartner::echoOrder);
        run("named-types.record.nested", storedFull, &ModelPartner::nextOrder, &ModelPartner::echoOrder);
        run("", storedRepeated, &ModelPartner::nextOrder, &ModelPartner::echoOrder);
        run("", storedPlain.page, &ModelPartner::nextPage, &ModelPartner::echoPage);
        run("named-types.generic.instantiation", storedFull.page, &ModelPartner::nextPage, &ModelPartner::echoPage);
    }

    void verifyVariantsAndConstant() const {
        run("named-types.variant.payload-free", Payment{Payment::Cash{}}, &ModelPartner::nextPayment, &ModelPartner::echoPayment);
        run("named-types.variant.payload", Payment{Payment::Card{"paid"}}, &ModelPartner::nextPayment, &ModelPartner::echoPayment);
        run("", Payment{Payment::Card{"blue"}}, &ModelPartner::nextPayment, &ModelPartner::echoPayment);
        storedRecorder.require(storedPartner->addLimit(1) == LIMIT + 1, "named-types.constant.value", "input-output");
        storedRecorder.require(storedPartner->addLimit(-LIMIT) == 0, "named-types.constant.value", "round-trip");
    }

    // The orders hold every collection and model as a field, and here they are the elements of a list.
    void verifyOrders() const {
        const bool same = storedPartner->reversedOrders({storedPlain, storedFull, storedRepeated}) == std::vector<Order>{storedRepeated, storedFull, storedPlain};

        for (const char* name : {"collections.array.empty", "collections.array.large", "collections.list.empty", "collections.list.large", "collections.list.duplicates", "collections.list.nested", "collections.set.empty", "collections.set.duplicates", "collections.map.empty", "collections.map.keys", "collections.map.nested", "named-types.record.nested", "named-types.record.defaults", "named-types.variant.payload", "named-types.variant.payload-free", "named-types.constant.value", "named-types.generic.instantiation"}) {
            storedRecorder.require(same, name, "record-and-collection");
        }
    }

    void verifyOptionalsAndResults() const {
        using Outcome = polyglue::Result<std::string, Level>;
        using Done = polyglue::Result<void, std::string>;
        using Pages = polyglue::Result<BuyerPage, std::string>;
        run("optional-result.optional.missing", std::optional<std::string>(), &ModelPartner::nextNote, &ModelPartner::echoNote);
        run("", std::optional<std::string>(""), &ModelPartner::nextNote, &ModelPartner::echoNote);
        run("optional-result.optional.present", std::optional<std::string>("found"), &ModelPartner::nextNote, &ModelPartner::echoNote);
        run("optional-result.optional.nested", std::vector<std::optional<Buyer>>{std::nullopt, storedPlain.buyer}, &ModelPartner::nextBuyers, &ModelPartner::echoBuyers);
        run("optional-result.result.success", Outcome::success("fine"), &ModelPartner::nextOutcome, &ModelPartner::echoOutcome);
        run("", Outcome::failure(Level::Low), &ModelPartner::nextOutcome, &ModelPartner::echoOutcome);
        run("optional-result.result.error", Outcome::failure(Level::High), &ModelPartner::nextOutcome, &ModelPartner::echoOutcome);
        run("", Done::failure("undone"), &ModelPartner::nextDone, &ModelPartner::echoDone);
        run("optional-result.result.void-success", Done::success(), &ModelPartner::nextDone, &ModelPartner::echoDone);
        run("", Pages::failure("closed"), &ModelPartner::nextPages, &ModelPartner::echoPages);
        run("optional-result.result.nested", Pages::success(storedFull.page), &ModelPartner::nextPages, &ModelPartner::echoPages);
    }

    template <typename T>
    void run(const std::string& name, const T& value, T (ModelPartner::*next)(T), T (ModelPartner::*echo)(T)) const {
        CppModelPartner rules;
        storedRecorder.require(same((storedPartner.get()->*next)(value), (rules.*next)(value)), name, "input-output");
        storedRecorder.require(same((storedPartner.get()->*echo)(value), value), name, "round-trip");
    }

    template <typename T>
    static bool same(const T& left, const T& right) {
        return left == right;
    }

    template <typename T, typename E>
    static bool same(const polyglue::Result<T, E>& left, const polyglue::Result<T, E>& right) {
        if (left.isSuccess() != right.isSuccess()) {
            return false;
        }

        if (!left.isSuccess()) {
            return left.error() == right.error();
        }

        if constexpr (std::is_void_v<T>) {
            return true;
        } else {
            return left.value() == right.value();
        }
    }

    static Order plainOrder() {
        return Order(Buyer{"Ana", Level::Low}, {}, {}, {{1, 2}, {}, {3}}, {}, {}, {{"first", {1, 2}}, {"none", {}}}, Payment{Payment::Cash{}}, BuyerPage{{}, 0});
    }

    static Order fullOrder() {
        Order order = plainOrder();

        for (int32_t index = 0; index < 5000; ++index) {
            order.counts.push_back(index * -3);
            order.names.push_back("name " + std::to_string(index));
        }

        order.page = BuyerPage{{order.buyer, Buyer{"", Level::High}}, 41};
        return order;
    }

    static Order repeatedOrder() {
        Order order = plainOrder();
        order.names = {"a", "b", "a"};
        order.tags = {"new", "old"};
        order.prices = {{"", 1}, {"a b", -2}, {"caf\xC3\xA9", 3}};
        order.payment = Payment{Payment::Card{"paid"}};
        order.copies = 3;
        order.note = "";
        order.limit = -LIMIT;
        return order;
    }

    std::shared_ptr<ModelPartner> storedPartner;
    CppRecorder storedRecorder;
    Order storedPlain = plainOrder();
    Order storedFull = fullOrder();
    Order storedRepeated = repeatedOrder();
};

}  // namespace conformance::pairs

#endif
