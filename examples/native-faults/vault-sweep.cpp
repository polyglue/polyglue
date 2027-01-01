#include <cstdio>
#include <cstdlib>
#include <exception>
#include <functional>
#include <memory>
#include <new>
#include <optional>
#include <polyglue/service-registry.hpp>
#include <string>
#include <vault/Entry.hpp>
#include <vault/Kind.hpp>
#include <vault/Refusal.hpp>
#include <vault/Vault.hpp>
#include <vector>

#include "cpp-vault.hpp"
#include "fault-injector.hpp"
#include "vault-caller.hpp"

namespace vault::sample {

// Fails every C++ allocation of each call in turn, from C++ through the service into the C++ implementation, and from C through the C ABI and back. Each call must either return the exact result or fail with a typed error, and must leave no allocation behind.
class VaultSweep {
   public:
    struct Scenario {
        const char* name;
        std::function<void(Vault&)> call;
    };

    static void expect(bool condition, const char* what) {
        if (!condition) {
            std::fprintf(stderr, "%s: allocation point %ld failed the check: %s\n", currentScenario, currentPoint, what);
            std::abort();
        }
    }

    static Entry entry() {
        return Entry{"rent", 1200, Kind::Withdrawal, {0, 255, 128}, {"home", "monthly"}, "\xc3\xa9 paid"};
    }

    static std::vector<Scenario> scenarios() {
        std::vector<Scenario> all;
        all.push_back({"store a record", [](Vault& vault) {
                           const auto stored = vault.store(entry());
                           expect(stored.label == "main: rent", "the stored label");
                           expect(stored.receipt == std::vector<std::uint8_t>{0, 255, 128}, "the stored receipt");
                           expect(stored.tags == std::vector<std::string>{"home", "monthly", "kept"}, "the stored tags");
                           expect(stored.memo == "\xc3\xa9 paid", "the stored memo");
                       }});
        all.push_back({"list labels", [](Vault& vault) { expect(vault.labels("home ") == std::vector<std::string>{"home rent", "home food"}, "the labels"); }});
        all.push_back({"sum a list of records", [](Vault& vault) {
                           const auto sums = vault.totals({entry(), entry(), Entry{"food", 300, Kind::Withdrawal, {}, {}, std::nullopt}});
                           expect(sums.size() == 2 && sums.at("rent") == 2400 && sums.at("food") == 300, "the totals");
                       }});
        all.push_back({"find an optional record", [](Vault& vault) {
                           const auto found = vault.find(std::string("rent"));
                           expect(found.has_value() && found->memo == "monthly", "the found entry");
                           expect(!vault.find(std::nullopt).has_value(), "the missing entry");
                       }});
        all.push_back({"return a business result", [](Vault& vault) {
                           const auto allowed = vault.withdraw(40);
                           expect(allowed.isSuccess() && allowed.value() == 60, "the allowed withdrawal");
                           const auto refused = vault.withdraw(400);
                           expect(!refused.isSuccess() && refused.error() == Refusal::Overdrawn, "the refused withdrawal");
                       }});
        all.push_back({"call back the caller", [](Vault& vault) {
                           const auto audited = vault.review([](Entry audited) { return "audited " + audited.label + " " + std::to_string(audited.tags.size()); });
                           expect(audited == "audited coffee 2", "the audit line");
                       }});
        all.push_back({"return an interface", [](Vault& vault) {
                           const auto branch = vault.branch("north");
                           expect(branch != nullptr && branch->labels("") == std::vector<std::string>{"rent", "food"}, "the branch labels");
                           expect(branch->store(entry()).label == "main/north: rent", "the branch label");
                       }});
        return all;
    }

    // The same operations through the generated C functions.
    static std::vector<Scenario> conversions(const VaultCaller& caller) {
        std::vector<Scenario> all;
        all.push_back({"C stores a record", [&caller](Vault&) { expect(caller.stores(), "the stored entry"); }});
        all.push_back({"C lists labels", [&caller](Vault&) { expect(caller.lists(), "the labels"); }});
        all.push_back({"C sums a list of records", [&caller](Vault&) { expect(caller.sums(), "the totals"); }});
        all.push_back({"C finds an optional record", [&caller](Vault&) { expect(caller.finds(), "the found entry"); }});
        all.push_back({"C reads a business result", [&caller](Vault&) { expect(caller.withdraws(), "the withdrawals"); }});
        all.push_back({"C answers a callback", [&caller](Vault&) { expect(caller.reviews(), "the audit line"); }});
        all.push_back({"C receives an interface", [&caller](Vault&) { expect(caller.branches(), "the branch"); }});
        all.push_back({"C receives offices", [&caller](Vault&) { expect(caller.opensOffices(), "the offices"); }});
        return all;
    }

    static bool typed(const polyglue::RuntimeError& error) {
        return error.status() == polyglue::Status::ResourceExhausted || error.status() == polyglue::Status::ProviderFailed;
    }

    static long sweep(Vault& vault, const Scenario& scenario) {
        currentScenario = scenario.name;

        // A first call creates what the runtime keeps for the process, so the sweep starts from a settled baseline.
        currentPoint = -1;
        scenario.call(vault);

        for (long point = 0;; ++point) {
            currentPoint = point;
            const auto baseline = FaultInjector::live.load();
            bool completed = false;
            FaultInjector::arm(point);

            try {
                scenario.call(vault);
                completed = true;
            } catch (const std::bad_alloc&) {
            } catch (const polyglue::RuntimeError& error) {
                expect(typed(error), "the error status");
            }

            const auto fired = FaultInjector::disarm();

            if (FaultInjector::live.load() != baseline) {
                std::fprintf(stderr, "%s: allocation point %ld left %ld live allocations\n", currentScenario, point, FaultInjector::live.load() - baseline);
            }

            expect(FaultInjector::live.load() == baseline, "the live allocations");

            if (!fired) {
                expect(completed, "the call without an injected failure");
                return point;
            }
        }
    }

    // An exception that escapes the C ABI ends the process, so the handler names the scenario and allocation point that let it out.
    static void terminated() {
        std::fprintf(stderr, "%s: allocation point %ld let an exception escape the C ABI\n", currentScenario, currentPoint);
        std::abort();
    }

    static int run() {
        std::set_terminate(VaultSweep::terminated);
        polyglue::ServiceRegistry::set<Vault>(std::make_shared<CppVault>("main"));
        auto vault = polyglue::ServiceRegistry::get<Vault>();
        const VaultCaller caller;
        auto all = scenarios();
        const auto converted = conversions(caller);
        all.insert(all.end(), converted.begin(), converted.end());
        long points = 0;

        for (const auto& scenario : all) {
            const auto reached = sweep(*vault, scenario);
            expect(reached > 0, "an allocation point");
            std::printf("%-27s %ld allocation points\n", scenario.name, reached);
            points += reached;
        }

        vault.reset();
        polyglue::ServiceRegistry::clear<Vault>();
        expect(CppVault::live.load() == 0, "the live vaults");
        std::printf("Generated bridge fault sweep passed: %zu calls, %ld injected failures\n", all.size(), points);
        return EXIT_SUCCESS;
    }

   private:
    static inline const char* currentScenario = "";
    static inline long currentPoint = -1;
};

}  // namespace vault::sample

int main() {
    return vault::sample::VaultSweep::run();
}
