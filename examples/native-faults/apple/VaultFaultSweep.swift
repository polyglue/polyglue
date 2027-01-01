import Foundation
import PolyGlue
import VaultFaults
import VaultKit

// Fails every C++ allocation of the process in turn, from the Swift proxy through the generated Swift bridge into the C++ vault and back into a Swift closure. Each call must either return the exact result or throw a typed PolyGlueRuntimeError, and must leave no allocation behind.
@main
struct VaultFaultSweep {
    struct Scenario: Sendable {
        let name: String
        let call: @Sendable (Vault) throws -> Void
    }

    nonisolated(unsafe) static var currentScenario = ""
    nonisolated(unsafe) static var currentPoint = -1

    static func expect(_ condition: Bool, _ what: String) {
        if !condition {
            FileHandle.standardError.write(Data("\(currentScenario): allocation point \(currentPoint) failed the check: \(what)\n".utf8))
            exit(EXIT_FAILURE)
        }
    }

    static func entry() -> Entry {
        Entry(label: "rent", cents: 1200, kind: .withdrawal, receipt: Data([0, 255, 128]), tags: ["home", "monthly"], memo: "\u{e9} paid")
    }

    static let scenarios: [Scenario] = [
        Scenario(name: "store a record") { vault in
            let stored = try vault.store(entry: entry())
            expect(stored.label == "main: rent", "the stored label")
            expect(stored.receipt == Data([0, 255, 128]), "the stored receipt")
            expect(stored.tags == ["home", "monthly", "kept"], "the stored tags")
            expect(stored.memo == "\u{e9} paid", "the stored memo")
        },
        Scenario(name: "list labels") { vault in
            expect(try vault.labels(prefix: "home ") == ["home rent", "home food"], "the labels")
        },
        Scenario(name: "sum a list of records") { vault in
            let sums = try vault.totals(entries: [entry(), entry(), Entry(label: "food", cents: 300, kind: .withdrawal, receipt: Data(), tags: [])])
            expect(sums == ["rent": 2400, "food": 300], "the totals")
        },
        Scenario(name: "find an optional record") { vault in
            expect(try vault.find(label: "rent")?.memo == "monthly", "the found entry")
            expect(try vault.find(label: nil) == nil, "the missing entry")
        },
        Scenario(name: "return a business result") { vault in
            expect(try vault.withdraw(cents: 40) == .success(60), "the allowed withdrawal")
            expect(try vault.withdraw(cents: 400) == .failure(.overdrawn), "the refused withdrawal")
        },
        Scenario(name: "call back the caller") { vault in
            weak var released: AuditSentinel?
            let audited: Result<String, any Error>

            do {
                let sentinel = AuditSentinel()
                released = sentinel
                audited = Result { try vault.review { entry in sentinel.line(entry) } }
            }

            expect(released == nil, "the closure the bridge retained is released")
            expect(try audited.get() == "audited coffee 2", "the audit line")
        },
        Scenario(name: "return an interface") { vault in
            let branch = try vault.branch(name: "north")
            expect(try branch.labels(prefix: "") == ["rent", "food"], "the branch labels")
            expect(try branch.store(entry: entry()).label == "main/north: rent", "the branch label")
        },
    ]

    static func sweep(_ vault: Vault, _ scenario: Scenario) -> Int {
        currentScenario = scenario.name

        // A first call creates what the runtime keeps for the process, so the sweep starts from a settled baseline.
        currentPoint = -1

        do {
            try scenario.call(vault)
        } catch {
            expect(false, "the call without an injected failure threw \(error)")
        }

        for point in 0... {
            currentPoint = point
            let baseline = vault_faults_live()
            var completed = false
            vault_faults_arm(Int64(point))

            do {
                try scenario.call(vault)
                completed = true
            } catch let error as PolyGlueRuntimeError {
                expect(error.status == .resourceExhausted || error.status == .providerFailed, "the error status \(error.status)")
            } catch {
                expect(false, "a typed error, not \(error)")
            }

            let fired = vault_faults_disarm() != 0
            expect(vault_faults_live() == baseline, "the live allocations, \(vault_faults_live() - baseline) left")

            if !fired {
                expect(completed, "the call without an injected failure")
                return point
            }
        }

        return 0
    }

    static func main() throws {
        vault_faults_install()
        var points = 0

        do {
            let vault = try ServiceRegistry.get(Vault.self)

            for scenario in scenarios {
                let reached = sweep(vault, scenario)
                expect(reached > 0, "an allocation point")
                print("\(scenario.name.padding(toLength: 26, withPad: " ", startingAt: 0)) \(reached) allocation points")
                points += reached
            }
        }

        vault_faults_clear()
        print("Generated Swift bridge fault sweep passed: \(scenarios.count) calls, \(points) injected failures")
    }
}
