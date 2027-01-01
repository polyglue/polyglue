import { writeFileSync } from "node:fs";

const warmup = 2000;
const samples = 5000;

function check(result, description) {
    if (!result) {
        throw new Error(description);
    }
}

function percentile(sorted, fraction) {
    return sorted[Math.min(sorted.length - 1, Math.floor(fraction * sorted.length))];
}

// Times one call at a time, so the median and tails describe a single crossing of the generated bridge, and counts the C++ allocations of the WebAssembly instance per call.
function measure(wasm, name, call) {
    for (let index = 0; index < warmup; ++index) {
        call();
    }

    const durations = new Float64Array(samples);
    const allocationsBefore = wasm._vault_faults_total();

    for (let index = 0; index < samples; ++index) {
        const start = process.hrtime.bigint();
        call();
        durations[index] = Number(process.hrtime.bigint() - start);
    }

    const allocations = (wasm._vault_faults_total() - allocationsBefore) / samples;
    durations.sort();
    const result = { name, median: percentile(durations, 0.5), p95: percentile(durations, 0.95), p99: percentile(durations, 0.99), allocations };
    console.log(`${name.padEnd(36)} median ${result.median.toFixed(0).padStart(8)}  p95 ${result.p95.toFixed(0).padStart(8)}  p99 ${result.p99.toFixed(0).padStart(8)}  allocations ${allocations.toFixed(2)}`);
    return result;
}

// Records the latency of calls from JavaScript into the C++ vault through the generated JS and WASM bridge, and of a C++ call back into JavaScript, as evidence without a threshold.
export async function verifyInterop(api, wasm, createModule, [outputPath]) {
    check(outputPath !== undefined, "the benchmark needs an output path");
    wasm._vault_faults_install();
    const vault = api.ServiceRegistry.get(api.Vault);
    const entry = new api.Entry("rent", 1200n, api.Kind.Withdrawal, new Uint8Array([0, 255, 128]), ["home", "monthly"], { memo: "paid" });
    const audit = (audited) => audited.label;
    const cases = [
        measure(wasm, "call with a scalar result", () => vault.withdraw(40n)),
        measure(wasm, "call with text and a list of text", () => vault.labels("home ")),
        measure(wasm, "call with a record", () => vault.store(entry)),
        measure(wasm, "call back into JavaScript", () => vault.review(audit)),
        measure(wasm, "service slot lookup and call", () => {
            const looked = api.ServiceRegistry.get(api.Vault);
            looked.withdraw(40n);
            api.PolyGlue.release(looked);
        }),
        measure(wasm, "take and release an interface reference", () => api.PolyGlue.release(vault.branch("north"))),
    ];

    api.PolyGlue.release(vault);
    wasm._vault_faults_clear();
    const report = { build: "release", host: "javascript", runtime: `Node ${process.versions.node}`, platform: `${process.platform}-${process.arch}`, samples, warmup, unit: "ns per operation", cases };
    writeFileSync(outputPath, `${JSON.stringify(report)}\n`);
    console.log(`Generated WASM bridge benchmark recorded ${cases.length} cases`);
}
