import { Buyer, BuyerPage, LIMIT, Level, Order, Payment } from "../generated/js/pairs.mjs";

const many = [...Array(5000).keys()];
const rows = [[1, 2], [], [3]];
const groups = new Map(Object.entries({ first: [1, 2], none: [] }));
const buyer = new Buyer("Ana", Level.Low);
const nothing = [new Int32Array(0), []];

// The orders that JavaScript sends.
export class JavaScriptOrders {
    static buyer = buyer;

    // Holds empty collections and the declared defaults.
    static plain = new Order(buyer, ...nothing, rows, new Set(), new Map(), groups, Payment.Cash(), new BuyerPage([], 0));

    // Holds many counts and names.
    static full = new Order(buyer, Int32Array.from(many, (index) => -3 * index), many.map((index) => "name " + index), rows, new Set(), new Map(), groups, Payment.Cash(), new BuyerPage([buyer, new Buyer("", Level.High)], 41));

    // Holds repeated names, a paid card and other values than the defaults.
    static repeated = new Order(buyer, new Int32Array(0), ["a", "b", "a"], rows, new Set("new old new".split(" ")), new Map(Object.entries({ "": 1, "a b": -2, café: 3 })), groups, Payment.Card("paid"), new BuyerPage([], 0), { copies: 3, note: "", limit: -LIMIT });
}
