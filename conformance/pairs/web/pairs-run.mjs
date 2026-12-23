import { Roster } from "pairs";

import { JavaScriptHost } from "../javascript/javascript-host.mjs";
import { TypeScriptHost } from "../typescript/typescript-host.mjs";

// Runs every ordered pair of the hosts in this page or process.
export class PairsRun {
  static native = ["c", "cpp"];
  static script = { javascript: JavaScriptHost, typescript: TypeScriptHost };
  static hosts = [...PairsRun.native, ...Object.keys(PairsRun.script)];

  static async verify() {
    for (const host of PairsRun.native) {
      await PairsRun.expect(host, "join", host);
    }

    for (const [host, runtime] of Object.entries(PairsRun.script)) {
      runtime.join(host);
    }

    for (const provider of PairsRun.hosts) {
      await PairsRun.expectAll("verify", provider);

      for (const [host, runtime] of Object.entries(PairsRun.script)) {
        if (host !== provider) {
          await runtime.verify(provider);
        }
      }
    }

    await PairsRun.verifyDetach();
  }

  // Detaches C and C++ in turn while the clerk of each is in the slot. JavaScript lives as long as the app binary, so it never detaches.
  static async verifyDetach() {
    for (const provider of PairsRun.native) {
      await PairsRun.expect(provider, "attach", provider);
      await PairsRun.expectAll("meet", provider);
      const misses = Object.values(PairsRun.script).map((runtime) => runtime.meet(provider));
      await PairsRun.expect(provider, "detach", provider);
      await PairsRun.expectAll("miss", provider);

      for (const miss of misses) {
        await miss();
      }
    }
  }

  static async expectAll(action, provider) {
    for (const host of PairsRun.native.filter((name) => name !== provider)) {
      await PairsRun.expect(host, action, provider);
    }
  }

  static async expect(host, action, other) {
    if (!(await Roster.run(host, action, other))) {
      throw new Error(`${host} did not finish ${action} with ${other}`);
    }
  }
}
