#include <cstdlib>
#include <lists/Batch.hpp>
#include <lists/Envelope.hpp>
#include <lists/Scalars.hpp>
#include <lists/Store.hpp>
#include <lists/ValueListFixture.hpp>
#include <memory>
#include <polyglue/runtime-error.hpp>
#include <polyglue/service-registry.hpp>

namespace lists::fixture {

class ValueListStore final : public lists::Store {
   public:
    using Names = std::vector<std::string>;
    using Blobs = std::vector<std::vector<std::uint8_t>>;
    using Check = polyglue::Result<Names, Blobs>;

    lists::Envelope echo(lists::Envelope input) override { return input; }
    Names names(Names input) override { return input; }
    Check check(Blobs input) override { return input.empty() ? Check::success({"ok"}) : Check::failure(std::move(input)); }
    lists::Scalars scalars(lists::Scalars input) override { return input; }

    void later(std::string, Names input, polyglue::Completion<Names> completion) override {
        if (completion.complete(input) != polyglue::Status::Ok) {
            std::abort();
        }
    }

    void bits(std::vector<bool> input, polyglue::Completion<std::vector<bool>> completion) override {
        if (completion.complete(input) != polyglue::Status::Ok) {
            std::abort();
        }
    }
};

}  // namespace lists::fixture

using lists::fixture::ValueListStore;

void lists::ValueListFixture::setService() {
    polyglue::ServiceRegistry::set<lists::Store>(std::make_shared<ValueListStore>());
}

bool lists::ValueListFixture::verify() {
    const auto store = polyglue::ServiceRegistry::get<lists::Store>();
    const ValueListStore::Names names{"é", std::string("a\0b", 3), "", "é"};
    const ValueListStore::Blobs blobs{{0xff, 0}, {}, {0xff, 0}};
    const auto echoed = store->echo(lists::Envelope{lists::Batch{"x", names, blobs}});
    const auto success = store->check({});
    const auto failure = store->check(blobs);

    if (!echoed.payload || echoed.payload->names != names || echoed.payload->blobs != blobs || store->names(names) != names ||
        store->later("x", names).get() != names || !success.isSuccess() || success.value() != ValueListStore::Names{"ok"} ||
        failure.isSuccess() || failure.error() != blobs) {
        return false;
    }

    try {
        (void)store->later("limit", {}).get();
    } catch (const polyglue::RuntimeError& error) {
        return error.status() == polyglue::Status::ResourceExhausted;
    }

    return false;
}
