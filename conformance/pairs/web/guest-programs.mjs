// Starts the programs of the page that are hosts of their own. Each one hands its actions to the page under its name.
export class GuestPrograms {
    static offers = new Map();

    static launchers = {
        dart: () => GuestPrograms.start("dart", () => GuestPrograms.run("/dart/main.dart.js")),
        flutter: () => GuestPrograms.start("flutter", () => GuestPrograms.run("/flutter/flutter_bootstrap.js")),
    };

    static start(name, open) {
        return new Promise((resolve, reject) => {
            GuestPrograms.offers.set(name, resolve);
            open().catch(reject);
        });
    }

    static run(source) {
        return new Promise((resolve, reject) => {
            const script = document.createElement("script");
            script.src = source;
            script.onload = resolve;
            script.onerror = () => reject(new Error(`The page cannot load ${source}`));
            document.body.append(script);
        });
    }
}

globalThis.offerPairsHost = (name, host) => GuestPrograms.offers.get(name)(host);
