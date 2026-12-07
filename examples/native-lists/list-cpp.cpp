#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <polyglue/service-registry.hpp>

#include "list-fixture.h"
#include "list-handover.h"
#include "lists.hpp"

#define CHECK(condition)                                                                            \
    do {                                                                                            \
        if (!(condition)) {                                                                         \
            std::fprintf(stderr, "C++ list interop failed at line %d: %s\n", __LINE__, #condition); \
            std::abort();                                                                           \
        }                                                                                           \
    } while (0)

namespace lists::check {

class ListStore final : public lists::Store::Provider {
   public:
    using Names = std::vector<std::string>;
    using Bytes = std::vector<std::vector<std::uint8_t>>;
    using Check = polyglue::Result<Names, Bytes>;

    lists::Envelope echo(lists::Envelope input) override { return input; }
    Names names(Names input) override { return input; }
    Check check(Bytes input) override { return input.empty() ? Check::success({"ok"}) : Check::failure(std::move(input)); }
    lists::Scalars scalars(lists::Scalars input) override { return input; }

    void bits(std::vector<bool> input, polyglue::Completion<std::vector<bool>> completion) override {
        CHECK(completion.complete(input) == polyglue::Status::Ok);
    }

    void later(std::string label, Names values, polyglue::Completion<Names> completion) override {
        if (label == "invalid") {
            CHECK(completion.complete({std::string("\xff", 1)}) == polyglue::Status::InvalidDescriptor);
            return;
        }

        CHECK(label == "x");
        CHECK(completion.complete(values) == polyglue::Status::Ok);
    }
};

}  // namespace lists::check

using lists::check::ListStore;

int main() {
    // The C callers reach the C store directly and the C++ store through the service slot.
    const auto cppStore = std::make_shared<ListStore>();
    bind_c_list_handover();
    polyglue::ServiceRegistry::set<lists::Store>(cppStore);
    check_c_list_callers();

    const ListStore::Names names{std::string("a\0b", 3), ""};
    const ListStore::Bytes blobs{{0xff, 0}, {}, {0xff, 0}};
    for (const auto cProvider : {true, false}) {
        if (cProvider) {
            set_c_list_store_service();
        } else {
            polyglue::ServiceRegistry::set<lists::Store>(cppStore);
        }

        const auto store = polyglue::ServiceRegistry::get<lists::Store>();
        CHECK(!store->echo(lists::Envelope{}).payload);
        const auto defaults = store->echo(lists::Envelope{lists::Batch{"x"}});
        const ListStore::Names expectedDefaults{"first", "", "first"};
        CHECK(defaults.payload && defaults.payload->names == expectedDefaults && !defaults.payload->blobs);
        const auto roundTrip = store->echo(lists::Envelope{lists::Batch{"x", names, blobs}});
        CHECK(roundTrip.payload && roundTrip.payload->names == names && roundTrip.payload->blobs == blobs);
        const auto empty = store->echo(lists::Envelope{lists::Batch{"x", {}, ListStore::Bytes{}}});
        CHECK(empty.payload && empty.payload->names.empty() && empty.payload->blobs && empty.payload->blobs->empty());

        const auto accepted = store->check({});
        const auto failed = store->check(blobs);
        CHECK(accepted.isSuccess() && accepted.value() == ListStore::Names{"ok"});
        CHECK(!failed.isSuccess() && failed.error() == blobs);
        auto pending = store->later("x", names);
        if (cProvider) {
            complete_c_list_call();
        }
        CHECK(pending.get() == names);

        const std::vector<bool> choices{true, false, true};
        const std::vector<std::uint64_t> exact{UINT64_MAX, UINT64_C(9007199254740993)};
        const auto scalarDefaults = store->scalars(lists::Scalars{});
        CHECK(scalarDefaults.choices == choices && scalarDefaults.values == exact && !scalarDefaults.readings && !scalarDefaults.reference);
        const auto withReadings = store->scalars(lists::Scalars{choices, exact, std::vector<float>{-0.0f, 1.5f}, std::vector<float>{2.5f}});
        CHECK(withReadings.readings && withReadings.readings->size() == 2 && std::signbit(withReadings.readings->front()));
        CHECK(withReadings.readings->back() == 1.5f && withReadings.reference == std::vector<float>{2.5f});
        CHECK(store->bits(choices).get() == choices);
        CHECK(store->bits({}).get().empty());
    }

    {
        const auto store = polyglue::ServiceRegistry::get<lists::Store>();
        bool failed = false;
        try {
            (void)store->later("invalid", names).get();
        } catch (const polyglue::RuntimeError& error) {
            failed = error.status() == polyglue::Status::InvalidDescriptor;
        }
        CHECK(failed);
    }

    polyglue::ServiceRegistry::clear<lists::Store>();
    release_c_list_store();
}
