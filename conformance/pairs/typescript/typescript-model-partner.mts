import { Buyer, BuyerPage, LIMIT, Level, ModelPartner, Order, Payment } from "../generated/js/pairs.mjs";

export type Outcome = { readonly ok: true; readonly value: string } | { readonly ok: false; readonly error: Level };
export type Done = { readonly ok: true } | { readonly ok: false; readonly error: string };
export type Pages = { readonly ok: true; readonly value: BuyerPage } | { readonly ok: false; readonly error: string };

// The partner that TypeScript implements for collections, records, variants, optional values and results.
export class TypeScriptModelPartner extends ModelPartner {
    nextCounts(value: Int32Array): Int32Array {
        return Int32Array.of(...value.toReversed(), 9);
    }

    nextNames(value: ReadonlyArray<string>): ReadonlyArray<string> {
        return [...value.toReversed(), "end"];
    }

    nextRows(value: ReadonlyArray<ReadonlyArray<number>>): ReadonlyArray<ReadonlyArray<number>> {
        return [...value.toReversed(), [9]];
    }

    nextTags(value: ReadonlySet<string>): ReadonlySet<string> {
        return new Set([...value, "new"]);
    }

    nextPrices(value: ReadonlyMap<string, number>): ReadonlyMap<string, number> {
        return new Map([...value].map(([name, price]) => [name, price + 1]));
    }

    nextGroups(value: ReadonlyMap<string, ReadonlyArray<number>>): ReadonlyMap<string, ReadonlyArray<number>> {
        return new Map([...value].map(([name, group]) => [name, [...group.toReversed(), 9]]));
    }

    nextPayment(value: Payment): Payment {
        if (value.tag === "Cash") {
            return Payment.Card("paid");
        }

        return value.value === "paid" ? Payment.Cash() : value;
    }

    nextPage(value: BuyerPage): BuyerPage {
        return new BuyerPage([...value.items, new Buyer("last", Level.High)], value.next + 1);
    }

    nextOrder(value: Order): Order {
        return new Order(value.buyer, this.nextCounts(value.counts), this.nextNames(value.names), this.nextRows(value.rows), this.nextTags(value.tags), this.nextPrices(value.prices), this.nextGroups(value.groups), this.nextPayment(value.payment), this.nextPage(value.page));
    }

    nextNote(value: string | null): string | null {
        if (value === null) {
            return "found";
        }

        return value === "found" ? null : value;
    }

    nextBuyers(value: ReadonlyArray<Buyer | null>): ReadonlyArray<Buyer | null> {
        return [...value.toReversed(), null];
    }

    nextOutcome(value: Outcome): Outcome {
        if (value.ok) {
            return value.value === "fine" ? { ok: false, error: Level.High } : value;
        }

        return value.error === Level.High ? { ok: true, value: "fine" } : value;
    }

    nextDone(value: Done): Done {
        if (value.ok) {
            return { ok: false, error: "undone" };
        }

        return value.error === "undone" ? { ok: true } : value;
    }

    nextPages(value: Pages): Pages {
        return value.ok ? { ok: true, value: this.nextPage(value.value) } : value;
    }

    reversedOrders(value: ReadonlyArray<Order>): ReadonlyArray<Order> {
        return value.toReversed();
    }

    addLimit(value: number): number {
        return value + LIMIT;
    }

    echoCounts(value: Int32Array): Int32Array {
        return value;
    }

    echoNames(value: ReadonlyArray<string>): ReadonlyArray<string> {
        return value;
    }

    echoRows(value: ReadonlyArray<ReadonlyArray<number>>): ReadonlyArray<ReadonlyArray<number>> {
        return value;
    }

    echoTags(value: ReadonlySet<string>): ReadonlySet<string> {
        return value;
    }

    echoPrices(value: ReadonlyMap<string, number>): ReadonlyMap<string, number> {
        return value;
    }

    echoGroups(value: ReadonlyMap<string, ReadonlyArray<number>>): ReadonlyMap<string, ReadonlyArray<number>> {
        return value;
    }

    echoPayment(value: Payment): Payment {
        return value;
    }

    echoPage(value: BuyerPage): BuyerPage {
        return value;
    }

    echoOrder(value: Order): Order {
        return value;
    }

    echoNote(value: string | null): string | null {
        return value;
    }

    echoBuyers(value: ReadonlyArray<Buyer | null>): ReadonlyArray<Buyer | null> {
        return value;
    }

    echoOutcome(value: Outcome): Outcome {
        return value;
    }

    echoDone(value: Done): Done {
        return value;
    }

    echoPages(value: Pages): Pages {
        return value;
    }
}
