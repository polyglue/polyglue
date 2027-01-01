import { Buyer, BuyerPage, LIMIT, Level, Order, Payment } from "../generated/js/pairs.mjs";

const largeCount = 5000;

// The orders that TypeScript sends.
export class TypeScriptOrders {
    static readonly buyer = new Buyer("Ana", Level.Low);
    static readonly rows: ReadonlyArray<ReadonlyArray<number>> = [[1, 2], [], [3]];
    static readonly groups: ReadonlyMap<string, ReadonlyArray<number>> = new Map([
        ["first", [1, 2]],
        ["none", []],
    ]);

    // Holds empty collections and the declared defaults.
    static readonly plain = new Order(TypeScriptOrders.buyer, new Int32Array(), [], TypeScriptOrders.rows, new Set(), new Map(), TypeScriptOrders.groups, Payment.Cash(), new BuyerPage([], 0));

    // Holds many counts and names.
    static readonly full = TypeScriptOrders.createFull();

    // Holds repeated names, a paid card and other values than the defaults.
    static readonly repeated = TypeScriptOrders.createRepeated();

    private static createFull(): Order {
        const counts = Int32Array.from({ length: largeCount }, (_, index) => index * -3);
        const names = Array.from({ length: largeCount }, (_, index) => `name ${index}`);
        const page = new BuyerPage([TypeScriptOrders.buyer, new Buyer("", Level.High)], 41);
        return new Order(TypeScriptOrders.buyer, counts, names, TypeScriptOrders.rows, new Set(), new Map(), TypeScriptOrders.groups, Payment.Cash(), page);
    }

    private static createRepeated(): Order {
        const prices = new Map([
            ["", 1],
            ["a b", -2],
            ["caf\u00e9", 3],
        ]);
        const options = { copies: 3, note: "", limit: -LIMIT };
        return new Order(TypeScriptOrders.buyer, new Int32Array(), ["a", "b", "a"], TypeScriptOrders.rows, new Set(["new", "old"]), prices, TypeScriptOrders.groups, Payment.Card("paid"), new BuyerPage([], 0), options);
    }
}
