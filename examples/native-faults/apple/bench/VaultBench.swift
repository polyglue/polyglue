import Foundation
import PolyGlue
import VaultFaults
import VaultKit

// Records the latency of calls from Swift into the C++ vault through the generated Swift bridge, and of a C++ call back into Swift, as evidence without a threshold.
@main
struct VaultBench {
    static let warmup = 2000
    static let samples = 5000

    // Times one call at a time, so the median and tails describe a single crossing of the generated bridge, and counts the C++ allocations of the process per call.
    static func measure(_ name: String, _ call: () throws -> Void) rethrows -> [String: Any] {
        for _ in 0..<warmup {
            try call()
        }

        var durations = [UInt64](repeating: 0, count: samples)
        let allocationsBefore = vault_faults_total()

        for index in 0..<samples {
            let start = DispatchTime.now().uptimeNanoseconds
            try call()
            durations[index] = DispatchTime.now().uptimeNanoseconds - start
        }

        let allocations = Double(vault_faults_total() - allocationsBefore) / Double(samples)
        durations.sort()
        let median = durations[samples / 2]
        let p95 = durations[samples * 95 / 100]
        let p99 = durations[samples * 99 / 100]
        print("\(name.padding(toLength: max(name.count, 36), withPad: " ", startingAt: 0)) median \(median)  p95 \(p95)  p99 \(p99)  allocations \(String(format: "%.2f", allocations))")
        return ["name": name, "median": median, "p95": p95, "p99": p99, "allocations": allocations]
    }

    static func main() throws {
        let arguments = CommandLine.arguments

        guard arguments.count == 2 else {
            FileHandle.standardError.write(Data("The benchmark needs an output path\n".utf8))
            exit(EXIT_FAILURE)
        }

        vault_faults_install()
        var cases: [[String: Any]] = []

        do {
            let vault = try ServiceRegistry.get(Vault.self)
            let entry = Entry(label: "rent", cents: 1200, kind: .withdrawal, receipt: Data([0, 255, 128]), tags: ["home", "monthly"], memo: "paid")
            cases.append(try measure("call with a scalar result") { _ = try vault.withdraw(cents: 40) })
            cases.append(try measure("call with text and a list of text") { _ = try vault.labels(prefix: "home ") })
            cases.append(try measure("call with a record") { _ = try vault.store(entry: entry) })
            cases.append(try measure("call back into Swift") { _ = try vault.review { audited in audited.label } })
            cases.append(try measure("service slot lookup and call") { _ = try ServiceRegistry.get(Vault.self).withdraw(cents: 40) })
            cases.append(try measure("take and release an interface reference") { _ = try vault.branch(name: "north") })
        }

        vault_faults_clear()
        let processInfo = ProcessInfo.processInfo
        let report: [String: Any] = ["build": "release", "host": "swift", "runtime": "Swift on \(processInfo.operatingSystemVersionString)", "platform": "macOS", "samples": samples, "warmup": warmup, "unit": "ns per operation", "cases": cases]
        let data = try JSONSerialization.data(withJSONObject: report, options: [.sortedKeys])
        try (String(decoding: data, as: UTF8.self) + "\n").write(toFile: arguments[1], atomically: true, encoding: .utf8)
        print("Generated Swift bridge benchmark recorded \(cases.count) cases")
    }
}
