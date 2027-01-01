import { mkdtemp, rm, writeFile } from "node:fs/promises";
import { tmpdir } from "node:os";
import { join, resolve } from "node:path";
import { pathToFileURL } from "node:url";

// Checks the support where an app cannot reach it through a sample: a load that fails, a binary of another version, blocks no correct binary writes, the limits of dates and times, and a memory that grows during a call.
const [generatedPath, wasmPath] = process.argv.slice(2);
const folder = pathToFileURL(resolve(wasmPath, "../../support/wasm/")).href;
const { PolyGlue, PolyGlueError, PolyGlueStatus, ServiceRegistry } = await import(`${folder}/polyglue.mjs`);
const support = await import(`${folder}/module.mjs`);
const { Reader } = await import(`${folder}/reader.mjs`);
const { Writer } = await import(`${folder}/writer.mjs`);
const { binary } = await import(`${folder}/polyglue-binary.mjs`);
const { typeOf } = await import(`${folder}/type-registry.mjs`);
const { ArithmeticFixture, Integers, Probe, Sample } = await import(pathToFileURL(resolve(generatedPath)));

function check(result, description) {
    if (!result) {
        throw new Error(description);
    }
}

async function failure(action) {
    try {
        await action();
    } catch (error) {
        return error;
    }

    throw new Error("The call was accepted");
}

async function fails(status, action, description) {
    const error = await failure(action);
    check(error instanceof PolyGlueError && error.status === status, `${description}: ${error}`);
    return error;
}

const write = (type, value) => Writer.write((writer) => typeOf(type).write(writer, value), (block) => block);
const read = (type, block) => Reader.read(Uint8Array.from(block), (reader) => typeOf(type).read(reader));
const word = (value) => new Uint8Array(new BigInt64Array([value]).buffer);

// A load that fails says what is missing and leaves the app free to load again.
const early = await fails(PolyGlueStatus.NotReady, () => ArithmeticFixture.verify(), "A call before the load");
check(early.message.includes("Call await PolyGlue.load() before using the arithmetic module"), `A call before the load says what to do: ${early.message}`);

for (const location of ["data:application/wasm;base64,AA", "blob:nodedata:1234"]) {
    await fails(PolyGlueStatus.MissingBinary, () => PolyGlue.load(new URL(location)), `A load from ${location}`);
}

check((await failure(() => PolyGlue.load(undefined, { polyglueHost: {} }))) instanceof TypeError, "An app cannot replace a setting of PolyGlue");
const other = await mkdtemp(join(tmpdir(), "polyglue-load-"));

try {
    const location = pathToFileURL(join(other, `${binary}.wasm`));
    const missing = await fails(PolyGlueStatus.MissingBinary, () => PolyGlue.load(location), "A missing binary");
    check(missing.message.includes(`${binary}.mjs`), `A missing binary names its file: ${missing.message}`);
    // Node keeps a failed import, so the stand-in has a query of its own.
    await writeFile(join(other, `${binary}.mjs`), "export default async () => ({ HEAPU8: new Uint8Array(8), _polyglue_wasm_version: () => 0 });\n");
    await fails(PolyGlueStatus.IncompatibleAbi, () => PolyGlue.load(new URL("?old", location)), "A binary of another version");
} finally {
    await rm(other, { recursive: true });
}

let wasm;
const location = pathToFileURL(resolve(wasmPath));
await Promise.all([PolyGlue.load(location, { preRun: [(module) => (wasm = module)] }), PolyGlue.load(location)]);
await fails(PolyGlueStatus.InvalidState, () => PolyGlue.load(new URL("other.wasm", location)), "A second binary");

// A module generated from another IDL than the binary fails before its first call.
class Stranger extends support.NativeObject {}
new support.Module("arithmetic", "00".repeat(32)).statics(Stranger, { verify: support.method("arithmetic_arithmetic_fixture_verify") });
await fails(PolyGlueStatus.IncompatibleContract, () => Stranger.verify(), "A module from another IDL");

// Every value at the edge of its type crosses unchanged.
const { array, bool, date, duration, enumeration, int32, list, map, optional, result, set, text, time, timestamp, uuid, variant } = support;
const edges = [
    [date, ["0001-01-01", "1970-01-01", "2000-02-29", "9999-12-31"]],
    [time, ["00:00:00", "09:30:15.250000", "23:59:59.999999"]],
    [duration, [0, 0.000001, -0.000001, 1.234567, 172800000.001, -4611686018427.388]],
    [uuid, ["00000000-0000-0000-0000-000000000000", "ffffffff-ffff-4fff-bfff-fffffffffff0"]],
];

for (const [type, values] of edges) {
    check(values.every((value) => read(type, write(type, value)) === value), `The edges of a type cross unchanged: ${values}`);
}

check(read(timestamp, word(-1n)).getTime() === -1 && read(timestamp, word(1999n)).getTime() === 1, "A Date takes the millisecond an instant falls in, also before 1970");
check(time.check("09:30") === "09:30:00" && Object.is(duration.check(-0), 0) && duration.check(0.0000016) === 0.000002, "A time and a duration have one text and one number");
check((await failure(() => date.check("2026-02-30"))) instanceof RangeError && (await failure(() => duration.check(9223372036855))) instanceof RangeError && (await failure(() => time.check("24:00"))) instanceof TypeError, "A date, duration or time that does not exist is an error of the caller");

// A block that no correct binary writes fails, whatever its bytes are, and never gives a wrong value.
const Mood = enumeration("Mood", { Calm: 1 });
const Shape = variant("Shape");
new support.Module("arithmetic", "").variant(Shape, { Empty: null });
const malformed = [
    [int32, [1, 0, 0]],
    [int32, [1, 0, 0, 0, 0]],
    [bool, [2]],
    [text, [2, 0, 0, 0, 0xc0, 0x80]],
    [text, [255, 255, 255, 255]],
    [list(int32), [255, 255, 255, 255, 1, 0, 0, 0]],
    [array(int32), [255, 255, 255, 63]],
    [set(int32), [2, 0, 0, 0, 1, 0, 0, 0, 1, 0, 0, 0]],
    [map(int32, bool), [2, 0, 0, 0, 1, 0, 0, 0, 1, 1, 0, 0, 0, 0]],
    [optional(bool), [2, 1]],
    [result(null, bool), [3]],
    [Mood, [2, 0, 0, 0]],
    [Shape, [1, 0, 0, 0]],
    [date, word(2932897n)],
    [time, word(86400000000n)],
];

for (const [index, [type, block]] of malformed.entries()) {
    await fails(PolyGlueStatus.InvalidDescriptor, () => read(type, block), `The malformed block ${index}`);
}

await fails(PolyGlueStatus.ConversionFailed, () => read(timestamp, word(8640000000000001000n)), "An instant no Date holds");

// The memory of the instance moves while a JavaScript implementation runs, and the call still gives its result to the caller.
let grew = false;
const samples = new Sample(new Integers(-1n, 1n), 7, true, 0.5, 0.25);
ServiceRegistry.set(Probe, {
    echo(value) {
        const before = wasm.HEAPU8.buffer;
        const reserve = wasm._malloc(wasm.HEAPU8.length);
        check(reserve !== 0, "The check has memory to reserve");
        wasm._free(reserve);
        grew = wasm.HEAPU8.buffer !== before;
        return value;
    },
    select() {
        throw Object.create(null, { message: { get: () => { throw new Error("unreadable"); } } });
    },
    reset() {
        throw new PolyGlueError(PolyGlueStatus.InvalidState, { operation: "shop.Cart.add", phase: "provider", message: "The cart is closed" });
    },
});
const probe = ServiceRegistry.get(Probe);
check(probe.echo(samples).equals(samples) && grew, "A call survives a memory that grows");

// App code may throw a value that nothing can be read from, and a failure of a nested call keeps what it says.
const unread = await fails(PolyGlueStatus.ProviderFailed, () => probe.select(1n), "A thrown value without a readable message");
check(unread.details.message === "The thrown value has no readable message" && unread.details.operation === "arithmetic.Probe.select", "A thrown value without a readable message still names the method");
const nested = await fails(PolyGlueStatus.InvalidState, () => probe.reset(), "A nested failure");
check(nested.details.operation === "shop.Cart.add" && nested.details.message === "The cart is closed", "A nested failure keeps its method and its message");
console.log("WASM support checks passed");
