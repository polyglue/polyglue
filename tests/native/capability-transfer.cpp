#include <polyglue/abi.h>
#include <polyglue/executor.h>

#include <atomic>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <thread>
#include <vector>

namespace polyglue::test {

class CapabilityTransferTest {
   public:
#define CHECK(condition)                                                                 \
    do {                                                                                 \
        if (!(condition)) {                                                              \
            std::fprintf(stderr, "Check failed at line %d: %s\n", __LINE__, #condition); \
            std::abort();                                                                \
        }                                                                                \
    } while (0)

    static constexpr abi::AbiHeader table{abi::abiVersion, sizeof(abi::AbiHeader)};
    static constexpr abi::ContractId contract{{47}};

    static void POLYGLUE_CALL destroy(void* cookie) {
        static_cast<std::atomic<int>*>(cookie)->fetch_add(1);
    }

    static uint8_t POLYGLUE_CALL current(void* cookie) {
        return static_cast<std::atomic<bool>*>(cookie)->load() ? 1 : 0;
    }

    static abi::Status POLYGLUE_CALL rejectTasks(void*, abi::Task) {
        return Status::SchedulerRejected;
    }

    struct Fixture {
        std::atomic<bool> sourceCurrent{true};
        std::atomic<bool> destinationCurrent{true};
        std::atomic<int> destructions{0};
        abi::Executor sourceExecutor{{abi::abiVersion, sizeof(abi::Executor)}, &sourceCurrent, current, rejectTasks, nullptr};
        abi::Executor destinationExecutor{{abi::abiVersion, sizeof(abi::Executor)}, &destinationCurrent, current, rejectTasks, nullptr};
        abi::Token context{};
        abi::Token source{};
        abi::Token destination{};

        Fixture() {
            CHECK(polyglue_context_open(nullptr, &context, nullptr) == Status::Ok);
            CHECK(polyglue_context_attach(context, &sourceExecutor, abi::entryOwnerThread, &source, nullptr) == Status::Ok);
            CHECK(polyglue_context_attach(context, &destinationExecutor, abi::entryOwnerThread, &destination, nullptr) == Status::Ok);
        }

        abi::Token provider(abi::Token scope) {
            abi::Token owner{};
            const abi::ProviderDescriptor descriptor{{abi::abiVersion, sizeof(abi::ProviderDescriptor)}, contract, &table, &destructions, destroy};
            CHECK(polyglue_provider_create(scope, &descriptor, &owner, nullptr) == Status::Ok);
            return owner;
        }

        abi::Token transfer(abi::Token owner) {
            abi::Token created{};
            CHECK(polyglue_transfer_create(owner, destination, &created, nullptr) == Status::Ok && created.ticket != 0);
            return created;
        }

        void finish() {
            for (const auto& attachment : {source, destination}) {
                const auto closed = polyglue_attachment_close(attachment, nullptr);
                CHECK(closed == Status::Ok || closed == Status::ClosedAttachment);
                CHECK(polyglue_attachment_await_closed(attachment, 1000, nullptr) == Status::Ok);
                CHECK(polyglue_attachment_release(attachment, nullptr) == Status::Ok);
            }

            CHECK(polyglue_context_close(context, nullptr) == Status::Ok);
            CHECK(polyglue_context_release(context, nullptr) == Status::Ok);
        }
    };

    // The destination claims a transfer once, on its own executor, and receives an owner of the same provider. A wrong claimant or executor leaves the transfer available.
    static void theDestinationClaimsOnce() {
        Fixture fixture;
        const auto owner = fixture.provider(fixture.source);
        const auto transfer = fixture.transfer(owner);
        abi::Token claimed{};

        CHECK(polyglue_transfer_claim(transfer, fixture.source, &claimed, nullptr) == Status::InvalidArgument && claimed.ticket == 0);
        CHECK(polyglue_transfer_claim(transfer, fixture.context, &claimed, nullptr) == Status::InvalidArgument);
        fixture.destinationCurrent = false;
        CHECK(polyglue_transfer_claim(transfer, fixture.destination, &claimed, nullptr) == Status::WrongExecutor && claimed.ticket == 0);
        fixture.destinationCurrent = true;
        CHECK(polyglue_transfer_claim(transfer, fixture.destination, nullptr, nullptr) == Status::InvalidArgument);

        CHECK(polyglue_transfer_claim(transfer, fixture.destination, &claimed, nullptr) == Status::Ok && claimed.ticket != 0 && claimed.ticket != owner.ticket);
        CHECK(polyglue_provider_supports(claimed, contract, sizeof(table), nullptr) == Status::Ok);
        abi::Token again{};
        CHECK(polyglue_transfer_claim(transfer, fixture.destination, &again, nullptr) == Status::StaleHandle && again.ticket == 0);
        CHECK(polyglue_transfer_abandon(transfer, nullptr) == Status::StaleHandle);

        // The claimed owner is independent: the provider lives until both owners release it.
        CHECK(polyglue_provider_release(owner, nullptr) == Status::Ok);
        CHECK(fixture.destructions == 0);
        CHECK(polyglue_provider_release(claimed, nullptr) == Status::Ok);
        CHECK(fixture.destructions == 1);
        fixture.finish();
    }

    // An abandoned transfer releases only its own owner, and the last owner destroys the provider once.
    static void anAbandonReleasesTheTransferOwner() {
        Fixture fixture;
        const auto owner = fixture.provider(fixture.context);
        const auto transfer = fixture.transfer(owner);
        CHECK(polyglue_provider_release(owner, nullptr) == Status::Ok);
        CHECK(fixture.destructions == 0);
        CHECK(polyglue_transfer_abandon(transfer, nullptr) == Status::Ok);
        CHECK(fixture.destructions == 1);
        CHECK(polyglue_transfer_abandon(transfer, nullptr) == Status::StaleHandle);
        abi::Token claimed{};
        CHECK(polyglue_transfer_claim(transfer, fixture.destination, &claimed, nullptr) == Status::StaleHandle);
        fixture.finish();
    }

    // Closing either attachment revokes the pending transfer, so the source drains without a claim, a later claim fails and the holder still abandons the ticket.
    static void closingEitherAttachmentRevokes() {
        for (const auto closeSource : {true, false}) {
            Fixture fixture;
            const auto owner = fixture.provider(fixture.source);
            const auto transfer = fixture.transfer(owner);
            CHECK(polyglue_provider_release(owner, nullptr) == Status::Ok);
            CHECK(fixture.destructions == 0);

            CHECK(polyglue_attachment_close(closeSource ? fixture.source : fixture.destination, nullptr) == Status::Ok);
            CHECK(fixture.destructions == 1);
            abi::Token claimed{};
            CHECK(polyglue_transfer_claim(transfer, fixture.destination, &claimed, nullptr) == Status::ClosedAttachment && claimed.ticket == 0);
            CHECK(polyglue_transfer_abandon(transfer, nullptr) == Status::Ok);
            fixture.finish();
        }
    }

    // Closing the context revokes every pending transfer of it.
    static void closingTheContextRevokes() {
        Fixture fixture;
        const auto owner = fixture.provider(fixture.source);
        const auto transfer = fixture.transfer(owner);
        CHECK(polyglue_provider_release(owner, nullptr) == Status::Ok);
        CHECK(polyglue_context_close(fixture.context, nullptr) == Status::DrainPending);
        CHECK(fixture.destructions == 1);
        abi::Token claimed{};
        CHECK(polyglue_transfer_claim(transfer, fixture.destination, &claimed, nullptr) == Status::ClosedContext);
        fixture.finish();
        CHECK(polyglue_transfer_claim(transfer, fixture.destination, &claimed, nullptr) == Status::ClosedContext);
        CHECK(polyglue_transfer_abandon(transfer, nullptr) == Status::Ok);
    }

    // A transfer needs a live provider owner and a live attachment of the same context other than the provider's own.
    static void unsupportedPairsAreRejected() {
        Fixture fixture;
        const auto owner = fixture.provider(fixture.source);
        abi::Token transfer{};
        CHECK(polyglue_transfer_create(owner, fixture.source, &transfer, nullptr) == Status::InvalidArgument && transfer.ticket == 0);
        CHECK(polyglue_transfer_create(owner, fixture.context, &transfer, nullptr) == Status::WrongHandleKind);
        CHECK(polyglue_transfer_create(owner, fixture.destination, nullptr, nullptr) == Status::InvalidArgument);

        abi::Token lease{};
        CHECK(polyglue_provider_lease(owner, abi::leaseOneShot, &lease, nullptr) == Status::Ok);
        CHECK(polyglue_transfer_create(lease, fixture.destination, &transfer, nullptr) == Status::WrongHandleKind);
        CHECK(polyglue_provider_revoke(lease, nullptr) == Status::Ok);

        Fixture other;
        CHECK(polyglue_transfer_create(owner, other.destination, &transfer, nullptr) == Status::InvalidArgument);
        other.finish();

        abi::Token closing{};
        CHECK(polyglue_context_attach(fixture.context, &fixture.destinationExecutor, abi::entryOwnerThread, &closing, nullptr) == Status::Ok);
        CHECK(polyglue_attachment_close(closing, nullptr) == Status::Ok);
        CHECK(polyglue_transfer_create(owner, closing, &transfer, nullptr) == Status::ClosedAttachment);
        CHECK(polyglue_attachment_release(closing, nullptr) == Status::Ok);
        CHECK(polyglue_transfer_create(owner, closing, &transfer, nullptr) == Status::StaleHandle);

        CHECK(polyglue_provider_release(owner, nullptr) == Status::Ok);
        CHECK(polyglue_transfer_create(owner, fixture.destination, &transfer, nullptr) == Status::StaleHandle);
        fixture.finish();
    }

    // Concurrent claims and a racing destination close end in exactly one claim or one revocation, and the provider is destroyed once.
    static void racingClaimsSettleOnce() {
        for (int round = 0; round < 200; ++round) {
            Fixture fixture;
            const auto owner = fixture.provider(fixture.source);
            const auto transfer = fixture.transfer(owner);
            CHECK(polyglue_provider_release(owner, nullptr) == Status::Ok);
            std::atomic<int> claims{0};
            std::atomic<int> revoked{0};
            std::vector<abi::Token> owners(4);
            std::vector<std::thread> threads;

            for (auto& claimed : owners) {
                threads.emplace_back([&fixture, &claims, &revoked, &claimed, transfer] {
                    const auto status = polyglue_transfer_claim(transfer, fixture.destination, &claimed, nullptr);
                    CHECK(status == Status::Ok || status == Status::StaleHandle || status == Status::ClosedAttachment);
                    claims += status == Status::Ok ? 1 : 0;
                    revoked += status == Status::ClosedAttachment ? 1 : 0;
                });
            }

            threads.emplace_back([&fixture] {
                const auto closed = polyglue_attachment_close(fixture.destination, nullptr);
                CHECK(closed == Status::Ok || closed == Status::DrainPending);
            });

            for (auto& thread : threads) {
                thread.join();
            }

            CHECK(claims <= 1 && (claims == 1 || fixture.destructions == 1));
            const auto abandoned = polyglue_transfer_abandon(transfer, nullptr);
            CHECK(claims == 1 ? abandoned == Status::StaleHandle : abandoned == Status::Ok);

            for (const auto& claimed : owners) {
                if (claimed.ticket != 0) {
                    CHECK(polyglue_provider_release(claimed, nullptr) == Status::Ok);
                }
            }

            CHECK(fixture.destructions == 1);
            fixture.finish();
        }
    }
};

}  // namespace polyglue::test

int main() {
    polyglue::test::CapabilityTransferTest::theDestinationClaimsOnce();
    polyglue::test::CapabilityTransferTest::anAbandonReleasesTheTransferOwner();
    polyglue::test::CapabilityTransferTest::closingEitherAttachmentRevokes();
    polyglue::test::CapabilityTransferTest::closingTheContextRevokes();
    polyglue::test::CapabilityTransferTest::unsupportedPairsAreRejected();
    polyglue::test::CapabilityTransferTest::racingClaimsSettleOnce();
    std::puts("Capability transfers passed");
    return 0;
}
