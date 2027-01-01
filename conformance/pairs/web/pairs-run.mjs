import { JavaScriptHost } from "../javascript/javascript-host.mjs";
import { TypeScriptHost } from "../typescript/typescript-host.mjs";
import { NativeHost } from "./native-host.mjs";
import { ScriptHost } from "./script-host.mjs";

// Runs every ordered pair of the hosts in this page or process.
export class PairsRun {
    constructor(guests) {
        this.guests = guests;
        this.hosts = new Map();
    }

    async verify() {
        const native = ["c", "cpp"];
        native.forEach((name) => this.hosts.set(name, new NativeHost(name)));
        this.hosts.set("javascript", new ScriptHost("javascript", JavaScriptHost));
        this.hosts.set("typescript", new ScriptHost("typescript", TypeScriptHost));

        for (const [name, launch] of Object.entries(this.guests)) {
            this.hosts.set(name, await launch());
        }

        for (const host of this.hosts.values()) {
            await host.join();
        }

        for (const provider of this.hosts.keys()) {
            await this.others(provider, (host) => host.verify(provider));
        }

        for (const name of native) {
            await this.verifyDetach(name, this.hosts.get(name));
        }

        // A guest never opens again after it closes, so another start of its program detaches, and this one still calls the other guests.
        for (const [name, launch] of Object.entries(this.guests)) {
            await this.verifyDetach(name, await launch());
        }
    }

    // Detaches a host while its clerk is in the slot. The guests reach the app binary through JavaScript, so JavaScript stays attached, and the WASM workflow checks its own close.
    async verifyDetach(name, host) {
        await host.attach();
        await this.others(name, (other) => other.meet(name));
        await host.detach();
        await this.others(name, (other) => other.miss(name));
    }

    async others(provider, action) {
        for (const [name, host] of this.hosts) {
            if (name !== provider) {
                await action(host);
            }
        }
    }
}
