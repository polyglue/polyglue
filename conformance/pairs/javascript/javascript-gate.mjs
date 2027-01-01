// Lets one waiting call go for every opening, which can also come first.
export class JavaScriptGate {
    #ahead = [];
    #waiting = [];

    open() {
        (this.#waiting.shift() ?? JavaScriptGate.#place(this.#ahead)).resolve();
    }

    passed() {
        return (this.#ahead.shift() ?? JavaScriptGate.#place(this.#waiting)).promise;
    }

    static #place(places) {
        const place = Promise.withResolvers();
        places.push(place);
        return place;
    }
}
