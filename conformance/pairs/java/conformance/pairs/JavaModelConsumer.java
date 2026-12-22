package conformance.pairs;

import java.util.ArrayList;
import java.util.Arrays;
import java.util.List;
import java.util.Map;
import java.util.Objects;
import java.util.Set;
import java.util.function.BinaryOperator;
import java.util.function.BiFunction;
import polyglue.support.PolyGlueResult;

/** Calls every operation of a model partner from Java and records each passed case. The Java partner computes the expected answers. */
final class JavaModelConsumer {
    private static final int LARGE_COUNT = 5000;
    private static final List<String> LIST_CASES = List.of("collections.array.empty", "collections.array.large", "collections.list.empty", "collections.list.large", "collections.list.duplicates", "collections.list.nested");
    private static final List<String> KEYED_CASES = List.of("collections.set.empty", "collections.set.duplicates", "collections.map.empty", "collections.map.keys", "collections.map.nested");
    private static final List<String> MODEL_CASES = List.of("named-types.record.nested", "named-types.record.defaults", "named-types.variant.payload", "named-types.variant.payload-free", "named-types.constant.value", "named-types.generic.instantiation");

    private final ModelPartner partner;
    private final ModelPartner rules = new JavaModelPartner();
    private final JavaRecorder recorder;
    private final Order plain = plainOrder();
    private final Order full = fullOrder();
    private final Order repeated = repeatedOrder();

    JavaModelConsumer(ModelPartner partner, String provider) {
        this.partner = partner;
        recorder = new JavaRecorder(provider);
    }

    void verify() {
        verifyFields();
        verifyVariantsAndConstant();
        verifyOrders();
        verifyOptionalsAndResults();
    }

    private void verifyFields() {
        run("collections.array.empty", plain.counts(), ModelPartner::nextCounts, ModelPartner::echoCounts);
        run("collections.array.large", full.counts(), ModelPartner::nextCounts, ModelPartner::echoCounts);
        run("collections.list.empty", plain.names(), ModelPartner::nextNames, ModelPartner::echoNames);
        run("collections.list.large", full.names(), ModelPartner::nextNames, ModelPartner::echoNames);
        run("collections.list.duplicates", repeated.names(), ModelPartner::nextNames, ModelPartner::echoNames);
        run("collections.list.nested", plain.rows(), ModelPartner::nextRows, ModelPartner::echoRows);
        run("collections.set.empty", plain.tags(), ModelPartner::nextTags, ModelPartner::echoTags);
        run("collections.set.duplicates", repeated.tags(), ModelPartner::nextTags, ModelPartner::echoTags);
        run("collections.map.empty", plain.prices(), ModelPartner::nextPrices, ModelPartner::echoPrices);
        run("collections.map.keys", repeated.prices(), ModelPartner::nextPrices, ModelPartner::echoPrices);
        run("collections.map.nested", plain.groups(), ModelPartner::nextGroups, ModelPartner::echoGroups);
        run("named-types.record.defaults", plain, ModelPartner::nextOrder, ModelPartner::echoOrder);
        run("named-types.record.nested", full, ModelPartner::nextOrder, ModelPartner::echoOrder);
        run("", repeated, ModelPartner::nextOrder, ModelPartner::echoOrder);
        run("", plain.page(), ModelPartner::nextPage, ModelPartner::echoPage);
        run("named-types.generic.instantiation", full.page(), ModelPartner::nextPage, ModelPartner::echoPage);
    }

    private void verifyVariantsAndConstant() {
        run("named-types.variant.payload-free", Payment.Cash.INSTANCE, ModelPartner::nextPayment, ModelPartner::echoPayment);
        run("named-types.variant.payload", new Payment.Card("paid"), ModelPartner::nextPayment, ModelPartner::echoPayment);
        run("", new Payment.Card("blue"), ModelPartner::nextPayment, ModelPartner::echoPayment);
        recorder.require(partner.addLimit(1) == PairsConstants.LIMIT + 1, "named-types.constant.value", "input-output");
        recorder.require(partner.addLimit(-PairsConstants.LIMIT) == 0, "named-types.constant.value", "round-trip");
    }

    // The orders hold every collection and model as a field, and here they are the elements of a list.
    private void verifyOrders() {
        boolean same = partner.reversedOrders(List.of(plain, full, repeated)).equals(List.of(repeated, full, plain));

        for (List<String> ids : List.of(LIST_CASES, KEYED_CASES, MODEL_CASES)) {
            ids.forEach(id -> recorder.require(same, id, "record-and-collection"));
        }
    }

    private void verifyOptionalsAndResults() {
        run("optional-result.optional.missing", null, ModelPartner::nextNote, ModelPartner::echoNote);
        run("", "", ModelPartner::nextNote, ModelPartner::echoNote);
        run("optional-result.optional.present", "found", ModelPartner::nextNote, ModelPartner::echoNote);
        run("optional-result.optional.nested", Arrays.asList(null, plain.buyer()), ModelPartner::nextBuyers, ModelPartner::echoBuyers);
        run("optional-result.result.success", new PolyGlueResult.Success<>("fine"), ModelPartner::nextOutcome, ModelPartner::echoOutcome);
        run("", new PolyGlueResult.Failure<>(Level.LOW), ModelPartner::nextOutcome, ModelPartner::echoOutcome);
        run("optional-result.result.error", new PolyGlueResult.Failure<>(Level.HIGH), ModelPartner::nextOutcome, ModelPartner::echoOutcome);
        run("", new PolyGlueResult.Failure<>("undone"), ModelPartner::nextDone, ModelPartner::echoDone);
        run("optional-result.result.void-success", new PolyGlueResult.Success<>(null), ModelPartner::nextDone, ModelPartner::echoDone);
        run("", new PolyGlueResult.Failure<>("closed"), ModelPartner::nextPages, ModelPartner::echoPages);
        run("optional-result.result.nested", new PolyGlueResult.Success<>(full.page()), ModelPartner::nextPages, ModelPartner::echoPages);
    }

    private <T> void run(String id, T value, BiFunction<ModelPartner, T, T> next, BiFunction<ModelPartner, T, T> echo) {
        recorder.require(Objects.deepEquals(next.apply(partner, value), next.apply(rules, value)), id, "input-output");
        recorder.require(Objects.deepEquals(echo.apply(partner, value), value), id, "round-trip");
    }

    private static Order plainOrder() {
        List<List<Integer>> rows = List.of(List.of(1, 2), List.of(), List.of(3));
        Map<String, List<Integer>> groups = Map.of("first", List.of(1, 2), "none", List.of());
        return new Order(new Buyer("Ana", Level.LOW), new int[0], List.of(), rows, Set.of(), Map.of(), groups, Payment.Cash.INSTANCE, new BuyerPage(List.of(), 0));
    }

    private static Order fullOrder() {
        Order order = plainOrder();
        int[] counts = new int[LARGE_COUNT];
        List<String> names = new ArrayList<>();

        for (int index = 0; index < LARGE_COUNT; ++index) {
            counts[index] = index * -3;
            names.add("name " + index);
        }

        BuyerPage page = new BuyerPage(List.of(order.buyer(), new Buyer("", Level.HIGH)), 41);
        return new Order(order.buyer(), counts, names, order.rows(), order.tags(), order.prices(), order.groups(), order.payment(), page);
    }

    private static Order repeatedOrder() {
        Order order = plainOrder();
        Map<String, Integer> prices = Map.of("", 1, "a b", -2, "caf\u00e9", 3);
        return new Order(order.buyer(), order.counts(), List.of("a", "b", "a"), order.rows(), Set.of("new", "old"), prices, order.groups(), new Payment.Card("paid"), order.page(), 3, "", -PairsConstants.LIMIT);
    }
}
