import { PolyGlueData, PolyGlueStatus } from "../generated/support/wasm/polyglue.mjs";
import { Roster } from "../generated/js/pairs.mjs";

import { JavaScriptBytes } from "./javascript-bytes.mjs";
import { JavaScriptRecorder } from "./javascript-recorder.mjs";

// Lends and shares bytes with a partner from JavaScript and records each passed case.
export class JavaScriptBufferConsumer {
    constructor(partner, recorder) {
        this.partner = partner;
        this.recorder = recorder;
    }

    async verify() {
        await this.verifyViews();
        await this.verifyRetention();
        this.verifyCopies();
        await this.verifyRelease();
    }

    async verifyViews() {
        const data = JavaScriptBytes.create(1, 50);
        this.requireBorrowed(this.partner.checksum(data) === 1275, "data-view.scoped-view");
        this.requireBorrowed(this.partner.readsOldView() === false, "data-view.rejected-escape");
        this.partner.advance(data);
        const advanced = JavaScriptBytes.are(data, 2, 50);
        const part = data.slice(40, 10);
        const refused = await JavaScriptRecorder.failure(() => this.partner.advance(data));
        const unchanged = JavaScriptBytes.are(data, 2, 50) && JavaScriptBytes.are(part, 42, 10);
        part.release();
        this.partner.advance(data);
        this.requireBorrowed(advanced && refused === PolyGlueStatus.InvalidState && unchanged && JavaScriptBytes.are(data, 3, 50), "mutable-data-view.mutation-exclusivity");
    }

    // The call takes its own reference, so the caller releases the bytes while it runs.
    async verifyRetention() {
        const data = JavaScriptBytes.create(1, 50);
        const total = this.partner.sumWhenOpen(data);
        data.release();
        this.partner.open();
        this.requireOwned((await total) === 1275, "async-retention");
        const whole = JavaScriptBytes.create(1, 50);
        this.partner.keepSlice(whole, 5, 12);
        whole.release();
        this.requireOwned(JavaScriptBytes.are(this.partner.kept(), 6, 12), "retained-slice");
        this.partner.drop();
    }

    verifyCopies() {
        const data = JavaScriptBytes.create(1, 50);
        const start = PolyGlueData.copyCount();
        this.partner.keep(data);
        const returned = this.partner.kept();
        const shared = PolyGlueData.copyCount();
        const copy = JavaScriptBytes.create(9, 4);
        const end = PolyGlueData.copyCount();
        const counted = shared.copies === start.copies && end.copies === start.copies + 1 && end.bytes === start.bytes + 4;
        this.requireOwned(counted && JavaScriptBytes.are(returned, 1, 50) && JavaScriptBytes.are(copy, 9, 4), "copy-count");
        this.partner.drop();
    }

    async verifyRelease() {
        const created = this.partner.create(100, 8);
        const data = JavaScriptBytes.create(1, 50);
        this.partner.keep(data);
        const shared = await JavaScriptRecorder.failure(() => data.write(JavaScriptBytes.count(80, 50)));
        this.partner.drop();
        data.write(JavaScriptBytes.count(80, 50));
        this.requireOwned(shared === PolyGlueStatus.InvalidState && JavaScriptBytes.are(created, 100, 8) && JavaScriptBytes.are(data, 80, 50), "owner-release");
        const freed = [Roster.freedCount()];
        const tracked = Roster.trackedData();
        this.partner.keep(tracked);
        tracked.release();
        freed.push(Roster.freedCount());
        this.partner.drop();
        freed.push(Roster.freedCount());
        this.requireOwned(freed[1] === freed[0] && freed[2] === freed[0] + 1, "teardown");
    }

    requireBorrowed(condition, name) {
        this.recorder.require(condition, "buffers." + name, "borrowed-data");
    }

    requireOwned(condition, name) {
        this.recorder.require(condition, "buffers.data-ref." + name, "owned-data");
    }
}
