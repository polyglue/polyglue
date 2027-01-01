package conformance.pairs;

import java.util.ArrayList;
import java.util.Collections;
import java.util.HashMap;
import java.util.HashSet;
import java.util.List;
import java.util.Map;
import java.util.Set;
import polyglue.support.PolyGlueResult;

/** The partner that Java implements for collections, records, variants, optional values and results. */
final class JavaModelPartner implements ModelPartner {
    @Override
    public int[] nextCounts(int[] value) {
        int[] next = new int[value.length + 1];

        for (int index = 0; index < value.length; ++index) {
            next[index] = value[value.length - 1 - index];
        }

        next[value.length] = 9;
        return next;
    }

    @Override
    public List<String> nextNames(List<String> value) {
        return extended(value, "end");
    }

    @Override
    public List<List<Integer>> nextRows(List<List<Integer>> value) {
        return extended(value, List.of(9));
    }

    @Override
    public Set<String> nextTags(Set<String> value) {
        Set<String> next = new HashSet<>(value);
        next.add("new");
        return next;
    }

    @Override
    public Map<String, Integer> nextPrices(Map<String, Integer> value) {
        Map<String, Integer> next = new HashMap<>();
        value.forEach((name, price) -> next.put(name, price + 1));
        return next;
    }

    @Override
    public Map<String, List<Integer>> nextGroups(Map<String, List<Integer>> value) {
        Map<String, List<Integer>> next = new HashMap<>();
        value.forEach((name, group) -> next.put(name, extended(group, 9)));
        return next;
    }

    @Override
    public Payment nextPayment(Payment value) {
        if (value instanceof Payment.Card card) {
            return card.value().equals("paid") ? new Payment.Cash() : card;
        }

        return new Payment.Card("paid");
    }

    @Override
    public Page<Buyer> nextPage(Page<Buyer> value) {
        List<Buyer> items = new ArrayList<>(value.items());
        items.add(new Buyer("last", Level.HIGH));
        return new Page<>(items, value.next() + 1);
    }

    @Override
    public Order nextOrder(Order value) {
        return new Order(value.buyer(), nextCounts(value.counts()), nextNames(value.names()), nextRows(value.rows()), nextTags(value.tags()), nextPrices(value.prices()), nextGroups(value.groups()), nextPayment(value.payment()), nextPage(value.page()));
    }

    @Override
    public List<Order> reversedOrders(List<Order> value) {
        List<Order> next = new ArrayList<>(value);
        Collections.reverse(next);
        return next;
    }

    @Override
    public int addLimit(int value) {
        return value + PairsConstants.LIMIT;
    }

    @Override
    public String nextNote(String value) {
        if (value == null) {
            return "found";
        }

        return value.equals("found") ? null : value;
    }

    @Override
    public List<Buyer> nextBuyers(List<Buyer> value) {
        return extended(value, null);
    }

    @Override
    public PolyGlueResult<String, Level> nextOutcome(PolyGlueResult<String, Level> value) {
        PolyGlueResult<String, Level> fine = new PolyGlueResult.Success<>("fine");
        PolyGlueResult<String, Level> refused = new PolyGlueResult.Failure<>(Level.HIGH);
        return value.equals(fine) ? refused : value.equals(refused) ? fine : value;
    }

    @Override
    public PolyGlueResult<Void, String> nextDone(PolyGlueResult<Void, String> value) {
        PolyGlueResult<Void, String> done = new PolyGlueResult.Success<>(null);
        PolyGlueResult<Void, String> undone = new PolyGlueResult.Failure<>("undone");
        return value.equals(done) ? undone : value.equals(undone) ? done : value;
    }

    @Override
    public PolyGlueResult<Page<Buyer>, String> nextPages(PolyGlueResult<Page<Buyer>, String> value) {
        return value instanceof PolyGlueResult.Success<Page<Buyer>, String> page ? new PolyGlueResult.Success<>(nextPage(page.value())) : value;
    }

    @Override
    public int[] echoCounts(int[] value) {
        return value;
    }

    @Override
    public List<String> echoNames(List<String> value) {
        return value;
    }

    @Override
    public List<List<Integer>> echoRows(List<List<Integer>> value) {
        return value;
    }

    @Override
    public Set<String> echoTags(Set<String> value) {
        return value;
    }

    @Override
    public Map<String, Integer> echoPrices(Map<String, Integer> value) {
        return value;
    }

    @Override
    public Map<String, List<Integer>> echoGroups(Map<String, List<Integer>> value) {
        return value;
    }

    @Override
    public Payment echoPayment(Payment value) {
        return value;
    }

    @Override
    public Page<Buyer> echoPage(Page<Buyer> value) {
        return value;
    }

    @Override
    public Order echoOrder(Order value) {
        return value;
    }

    @Override
    public String echoNote(String value) {
        return value;
    }

    @Override
    public List<Buyer> echoBuyers(List<Buyer> value) {
        return value;
    }

    @Override
    public PolyGlueResult<String, Level> echoOutcome(PolyGlueResult<String, Level> value) {
        return value;
    }

    @Override
    public PolyGlueResult<Void, String> echoDone(PolyGlueResult<Void, String> value) {
        return value;
    }

    @Override
    public PolyGlueResult<Page<Buyer>, String> echoPages(PolyGlueResult<Page<Buyer>, String> value) {
        return value;
    }

    private static <T> List<T> extended(List<T> values, T last) {
        List<T> next = new ArrayList<>(values);
        Collections.reverse(next);
        next.add(last);
        return next;
    }
}
