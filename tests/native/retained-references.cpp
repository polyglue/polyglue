#include <polyglue/abi.h>
#include <polyglue/data.h>
#include <polyglue/service.h>

#include <cstdint>
#include <cstdlib>
#include <polyglue/c/memory.hpp>
#include <polyglue/data-ref-abi.hpp>
#include <polyglue/owner.hpp>
#include <polyglue/runtime-error.hpp>

namespace polyglue::test {

// A value that crosses to C lends its references from the memory of its call. A conversion that fails in the middle gives each of them back once, and a reference that was handed over stays with its receiver.
class RetainedReferencesTest {
   public:
    struct References {
        abi::Token provider{};
        abi::Token data{};
        abi::Token weak{};
    };

    static constexpr abi::AbiHeader table = {abi::abiVersion, sizeof(abi::AbiHeader)};
    static constexpr abi::ContractId contract = {{61}};

    static void require(bool condition) {
        if (!condition) {
            std::abort();
        }
    }

    static void POLYGLUE_CALL count(void* destructions) {
        ++*static_cast<int*>(destructions);
    }

    static References create(abi::Token context, int& destructions) {
        const abi::ProviderDescriptor descriptor = {{abi::abiVersion, sizeof(abi::ProviderDescriptor)}, contract, &table, &destructions, count};
        const std::uint8_t bytes[] = {1, 2, 3};
        References sources;
        require(polyglue_provider_create(context, &descriptor, &sources.provider, nullptr) == Status::Ok);
        require(polyglue_data_copy(context, abi::BytesView{bytes, sizeof(bytes)}, &sources.data, nullptr) == Status::Ok);
        require(polyglue_provider_weaken(sources.provider, &sources.weak, nullptr) == Status::Ok);
        return sources;
    }

    // Each reference is released here, and its status says whether it had been released before.
    static void released(const References& references, Status expected) {
        require(polyglue_provider_release(references.provider, nullptr) == expected);
        require(polyglue_data_release(references.data, nullptr) == expected);
        require(polyglue_weak_release(references.weak, nullptr) == expected);
    }

    static References convertUntilItFails(const References& sources) {
        References lent;

        try {
            c::Memory memory;
            lent.provider = memory.keep(detail::Owner::retain(sources.provider)).token();
            lent.data = memory.keep(detail::DataOwner::retain(sources.data)).token();
            lent.weak = memory.keep(detail::WeakOwner::retain(sources.weak)).token();
            memory.keep(detail::Owner::retain(sources.data));
            require(false);
        } catch (const RuntimeError& error) {
            require(error.status() == Status::WrongHandleKind);
        }

        return lent;
    }

    static References handOver(const References& sources) {
        return {detail::Owner::retain(sources.provider).release(), detail::DataOwner::retain(sources.data).release(), detail::WeakOwner::retain(sources.weak).release()};
    }

    static void run() {
        abi::Token context{};
        int destructions = 0;
        require(polyglue_runtime_context(&context, nullptr) == Status::Ok);
        const auto sources = create(context, destructions);
        released(convertUntilItFails(sources), Status::StaleHandle);

        const auto received = handOver(sources);
        released(sources, Status::Ok);
        require(destructions == 0);
        released(received, Status::Ok);
        require(destructions == 1);
    }
};

}  // namespace polyglue::test

int main() {
    polyglue::test::RetainedReferencesTest::run();
    return 0;
}
