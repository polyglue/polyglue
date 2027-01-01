import { PolyGlueData, PolyGlueStatus } from "../generated/support/wasm/polyglue.mjs";
import { Roster } from "../generated/js/pairs.mjs";
import type { BufferPartner } from "../generated/js/pairs.mjs";

import { TypeScriptBytes } from "./typescript-bytes.mjs";
import { TypeScriptRecorder } from "./typescript-recorder.mjs";

// Lends and shares bytes with a partner from TypeScript and records each passed case.
export class TypeScriptBufferConsumer {
    readonly partner: BufferPartner;
    readonly recorder: TypeScriptRecorder;

    constructor(partner: BufferPartner, recorder: TypeScriptRecorder) {
        this.partner = partner;
        this.recorder = recorder;
    }

    async verify(): Promise<void> {
        this.verifyViews();
        await this.verifyRetention();
        this.verifyCopies();
        this.verifyRelease();
    }

    verifyViews(): void {
        const data = TypeScriptBytes.create(3, 100);
        this.requireBorrowed(this.partner.checksum(data) === 5250, "data-view.scoped-view");
        this.requireBorrowed(!this.partner.readsOldView(), "data-view.rejected-escape");
        this.partner.advance(data);
        const advanced = TypeScriptBytes.are(data, 4, 100);
        const part = data.slice(0, 4);
        const refused = TypeScriptRecorder.failure(() => this.partner.advance(data)) === PolyGlueStatus.InvalidState && TypeScriptBytes.are(data, 4, 100);
        part.release();
        this.partner.advance(data);
        this.requireBorrowed(advanced && refused && TypeScriptBytes.are(data, 5, 100), "mutable-data-view.mutation-exclusivity");
        data.release();
    }

    // The call takes its own reference, so the caller releases the bytes while it runs.
    async verifyRetention(): Promise<void> {
        const data = TypeScriptBytes.create(3, 100);
        const total = this.partner.sumWhenOpen(data);
        data.release();
        this.partner.open();
        this.requireOwned((await total) === 5250, "async-retention");
        const whole = TypeScriptBytes.create(3, 100);
        this.partner.keepSlice(whole, 10, 20);
        whole.release();
        this.requireOwned(TypeScriptBytes.are(this.partner.kept(), 13, 20), "retained-slice");
        this.partner.drop();
    }

    verifyCopies(): void {
        const data = TypeScriptBytes.create(3, 100);
        const before = PolyGlueData.copyCount().copies;
        this.partner.keep(data);
        const returned = this.partner.kept();
        const shared = PolyGlueData.copyCount().copies;
        const copy = PolyGlueData.copyOf(TypeScriptBytes.count(7, 3));
        const after = PolyGlueData.copyCount().copies;
        this.requireOwned(shared === before && after === before + 1 && TypeScriptBytes.are(returned, 3, 100) && TypeScriptBytes.are(copy, 7, 3), "copy-count");
        this.partner.drop();
    }

    verifyRelease(): void {
        const created = this.partner.create(40, 16);
        const data = TypeScriptBytes.create(3, 100);
        this.partner.keep(data);
        const shared = TypeScriptRecorder.failure(() => data.write(TypeScriptBytes.count(60, 100)));
        this.partner.drop();
        data.write(TypeScriptBytes.count(60, 100));
        this.requireOwned(shared === PolyGlueStatus.InvalidState && TypeScriptBytes.are(created, 40, 16) && TypeScriptBytes.are(data, 60, 100), "owner-release");
        const before = Roster.freedCount();
        const tracked = Roster.trackedData();
        this.partner.keep(tracked);
        tracked.release();
        const held = Roster.freedCount() === before;
        this.partner.drop();
        this.requireOwned(held && Roster.freedCount() === before + 1, "teardown");
    }

    requireBorrowed(condition: boolean, name: string): void {
        this.recorder.require(condition, `buffers.${name}`, "borrowed-data");
    }

    requireOwned(condition: boolean, name: string): void {
        this.recorder.require(condition, `buffers.data-ref.${name}`, "owned-data");
    }
}
