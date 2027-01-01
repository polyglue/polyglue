import { Buyer, BuyerPage, LIMIT, Level, Order, Payment } from "../generated/js/pairs.mjs";

// The partner that JavaScript implements for collections, records, variants, optional values and results.
export class JavaScriptModelPartner {
    nextCounts(value) {
        return new Int32Array([...value].reverse().concat(9));
    }

    nextNames(value) {
        return [...value].reverse().concat("end");
    }

    nextRows(value) {
        return [...value].reverse().concat([[9]]);
    }

    nextTags(value) {
        return new Set(value).add("new");
    }

    nextPrices(value) {
        const next = new Map();
        value.forEach((price, name) => next.set(name, price + 1));
        return next;
    }

    nextGroups(value) {
        const next = new Map();
        value.forEach((group, name) => next.set(name, [...group].reverse().concat(9)));
        return next;
    }

    nextPayment(value) {
        if (value.tag === "Cash") {
            return Payment.Card("paid");
        }

        return value.value === "paid" ? Payment.Cash() : value;
    }

    nextPage(value) {
        return new BuyerPage(value.items.concat(new Buyer("last", Level.High)), value.next + 1);
    }

    nextOrder(value) {
        const { buyer, counts, names, rows, tags, prices, groups, payment, page } = value;
        return new Order(buyer, this.nextCounts(counts), this.nextNames(names), this.nextRows(rows), this.nextTags(tags), this.nextPrices(prices), this.nextGroups(groups), this.nextPayment(payment), this.nextPage(page));
    }

    nextNote(value) {
        if (value === "found") {
            return null;
        }

        return value ?? "found";
    }

    nextBuyers(value) {
        return [...value].reverse().concat(null);
    }

    nextOutcome(value) {
        if (value.ok) {
            return value.value === "fine" ? { ok: false, error: Level.High } : value;
        }

        return value.error === Level.High ? { ok: true, value: "fine" } : value;
    }

    nextDone(value) {
        if (value.ok) {
            return { ok: false, error: "undone" };
        }

        return value.error === "undone" ? { ok: true } : value;
    }

    nextPages(value) {
        return value.ok ? { ok: true, value: this.nextPage(value.value) } : value;
    }

    reversedOrders(value) {
        return [...value].reverse();
    }

    addLimit(value) {
        return value + LIMIT;
    }

    echoCounts(value) {
        return value;
    }

    echoNames(value) {
        return value;
    }

    echoRows(value) {
        return value;
    }

    echoTags(value) {
        return value;
    }

    echoPrices(value) {
        return value;
    }

    echoGroups(value) {
        return value;
    }

    echoPayment(value) {
        return value;
    }

    echoPage(value) {
        return value;
    }

    echoOrder(value) {
        return value;
    }

    echoNote(value) {
        return value;
    }

    echoBuyers(value) {
        return value;
    }

    echoOutcome(value) {
        return value;
    }

    echoDone(value) {
        return value;
    }

    echoPages(value) {
        return value;
    }
}
