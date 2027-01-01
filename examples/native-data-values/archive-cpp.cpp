#include <archive/Archive.hpp>
#include <archive/Failure.hpp>
#include <archive/Loader.hpp>
#include <archive/Page.hpp>
#include <archive/Press.hpp>
#include <archive/Shelf.hpp>

#include <polyglue/service-registry.hpp>

#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <thread>
#include <utility>
#include <variant>
#include <vector>

#define CHECK(condition)                                                                 \
    do {                                                                                 \
        if (!(condition)) {                                                              \
            std::fprintf(stderr, "Check failed at line %d: %s\n", __LINE__, #condition); \
            std::abort();                                                                \
        }                                                                                \
    } while (0)

using archive::Failure;

namespace archive::check {

class DataInspection {
   public:
    // Owners of the same storage read the same bytes in place.
    static const std::uint8_t* storage(const polyglue::DataRef& data) {
        const std::uint8_t* pointer = nullptr;
        // clang-format off
        data.read([&pointer](std::span<const std::uint8_t> view) { pointer = view.data(); });
        // clang-format on
        return pointer;
    }

    static uint64_t copies() {
        uint64_t count = 0;
        polyglue_data_copy_count(&count, nullptr);
        return count;
    }
};

class Archive final : public archive::Archive {
   public:
    explicit Archive(polyglue::DataRef data) : cover(std::move(data)) {}

    std::optional<polyglue::DataRef> find(std::string name) override {
        if (name == "cover") {
            return cover;
        }

        return std::nullopt;
    }

    polyglue::Result<polyglue::DataRef, Failure> load(std::string name) override {
        if (name == "cover") {
            return polyglue::Result<polyglue::DataRef, Failure>::success(cover);
        }

        return polyglue::Result<polyglue::DataRef, Failure>::failure(Failure::Missing);
    }

    std::vector<polyglue::DataRef> all() override { return {cover, cover}; }

    uint64_t total(std::vector<polyglue::DataRef> chunks) override {
        uint64_t size = 0;

        for (const auto& chunk : chunks) {
            size += chunk.bytes().size();
        }

        return size;
    }

    std::optional<archive::Page> echo(std::optional<archive::Page> page) override { return page; }

    archive::Shelf shelve(archive::Shelf shelf) override { return shelf; }

   private:
    polyglue::DataRef cover;
};

// A worker sends pages as demand arrives and releases its own DataRef values after each send, so each item must hold its own owners.
class Press final : public archive::Press {
   public:
    using Pages = decltype(std::declval<archive::Press&>().pages());

    ~Press() override {
        for (auto& worker : workers) {
            worker.join();
        }
    }

    Pages pages() override {
        auto [producer, source] = Pages::create(2);
        // clang-format off
        workers.emplace_back([producer = std::move(producer)]() mutable {
            const std::vector<std::uint8_t> bytes{5, 6, 7};
            auto photo = polyglue::DataRef::copy(bytes);
            CHECK(producer.send(archive::Page{photo, {photo.slice(1, 2)}}) == polyglue::Status::Ok);
            photo = polyglue::DataRef();
            CHECK(producer.send(archive::Page{std::nullopt, {}}) == polyglue::Status::Ok);
            CHECK(producer.end() == polyglue::Status::Ok);
        });
        // clang-format on
        return std::move(source);
    }

   private:
    std::vector<std::thread> workers;
};

class Loader final : public archive::Loader {
   public:
    void fetch(int32_t size, polyglue::Completion<polyglue::DataRef> completion) override {
        auto data = polyglue::DataRef::allocate(static_cast<std::uint64_t>(size));
        CHECK(completion.complete(data) == polyglue::Status::Ok);
    }

    // The provider keeps the arguments until it completes later, after the caller released its own owners.
    void measure(polyglue::DataRef data, polyglue::DataRef extra, polyglue::Completion<uint64_t> completion) override {
        held.emplace_back(std::move(data));
        held.emplace_back(std::move(extra));
        pending.emplace(std::move(completion));
    }

    // The loader keeps the page until it completes later, after the caller released its own owners.
    void keep(archive::Page page, polyglue::Completion<archive::Page> completion) override {
        kept.emplace(std::move(page));
        keeping.emplace(std::move(completion));
    }

    // Answers at once with the last shelf, whose DataRef values the completed result holds until the caller takes it.
    void stack(std::vector<archive::Shelf> shelves, polyglue::Completion<std::optional<archive::Shelf>> completion) override {
        const auto top = shelves.empty() ? std::optional<archive::Shelf>{} : std::optional<archive::Shelf>{shelves.back()};
        CHECK(completion.complete(top) == polyglue::Status::Ok);
    }

    std::vector<polyglue::DataRef> held;
    std::optional<polyglue::Completion<uint64_t>> pending;
    std::optional<archive::Page> kept;
    std::optional<polyglue::Completion<archive::Page>> keeping;
};

}  // namespace archive::check

using archive::check::Archive;
using archive::check::DataInspection;
using archive::check::Loader;
using archive::check::Press;

// Optional, Result and list owners share the stored bytes, so no position copies a buffer.
int main() {
    const std::vector<std::uint8_t> bytes{1, 2, 3, 4};
    auto stored = polyglue::DataRef::copy(bytes);
    polyglue::ServiceRegistry::set<archive::Archive>(std::make_shared<Archive>(stored));

    {
        const auto client = polyglue::ServiceRegistry::get<archive::Archive>();
        const auto before = DataInspection::copies();
        const auto found = client->find("cover");
        const auto shared = DataInspection::storage(stored);
        CHECK(found && DataInspection::storage(*found) == shared && !client->find("other"));

        const auto loaded = client->load("cover");
        CHECK(loaded.isSuccess() && DataInspection::storage(loaded.value()) == shared);
        CHECK(!client->load("other").isSuccess() && client->load("other").error() == Failure::Missing);

        const auto all = client->all();
        CHECK(all.size() == 2 && DataInspection::storage(all[1]) == shared);
        CHECK(client->total({stored, stored, stored}) == 12);

        const auto page = client->echo(archive::Page{stored, {stored}});
        CHECK(page && page->cover && DataInspection::storage(*page->cover) == shared && page->chunks.size() == 1 && DataInspection::storage(page->chunks[0]) == shared);
        CHECK(!client->echo(std::nullopt) && !client->echo(archive::Page{std::nullopt, {}})->cover);

        // Variant cases hold DataRef values directly, in a list and in a record, and share the storage without copying it.
        const auto cover = client->shelve(archive::Shelf{archive::Shelf::Cover{stored}});
        CHECK(DataInspection::storage(std::get<archive::Shelf::Cover>(cover.value).value) == shared);
        const auto chunks = client->shelve(archive::Shelf{archive::Shelf::Chunks{{stored, stored}}});
        CHECK(std::get<archive::Shelf::Chunks>(chunks.value).value.size() == 2 && DataInspection::storage(std::get<archive::Shelf::Chunks>(chunks.value).value[1]) == shared);
        const auto kept = client->shelve(archive::Shelf{archive::Shelf::Kept{archive::Page{stored, {}}}});
        CHECK(DataInspection::storage(*std::get<archive::Shelf::Kept>(kept.value).value.cover) == shared);
        CHECK(std::holds_alternative<archive::Shelf::Empty>(client->shelve(archive::Shelf{archive::Shelf::Empty{}}).value));
        CHECK(DataInspection::copies() == before);
    }

    const auto loader = std::make_shared<Loader>();
    polyglue::ServiceRegistry::set<archive::Loader>(loader);

    {
        const auto client = polyglue::ServiceRegistry::get<archive::Loader>();
        const auto fetched = client->fetch(6).get();
        CHECK(fetched && fetched.size() == 6);

        auto measured = [&] {
            auto first = polyglue::DataRef::copy(bytes);
            auto second = first.slice(1, 2);
            return client->measure(first, second);
        }();
        CHECK(loader->held.size() == 2 && loader->held[0].size() == 4 && loader->held[1].size() == 2);
        uint64_t total = 0;

        for (const auto& item : loader->held) {
            total += item.size();
        }

        CHECK(loader->pending->complete(total) == polyglue::Status::Ok);
        loader->pending.reset();
        loader->held.clear();
        CHECK(measured.get() == 6);

        // Async values hold DataRef owners inside records, optionals, lists and variants until the operation ends.
        auto keptPage = [&] {
            auto first = polyglue::DataRef::copy(bytes);
            return client->keep(archive::Page{first, {first.slice(1, 2)}});
        }();
        CHECK(loader->kept && loader->kept->cover && loader->kept->cover->size() == 4 && loader->kept->chunks.size() == 1 && loader->kept->chunks[0].size() == 2);
        CHECK(loader->keeping->complete(std::move(*loader->kept)) == polyglue::Status::Ok);
        loader->keeping.reset();
        loader->kept.reset();
        const auto page = keptPage.get();
        CHECK(page.cover && page.cover->size() == 4 && page.chunks.size() == 1 && page.chunks[0].size() == 2);
        const auto top = client->stack({archive::Shelf{archive::Shelf::Cover{polyglue::DataRef::copy(bytes)}}, archive::Shelf{archive::Shelf::Chunks{{polyglue::DataRef::copy(bytes)}}}}).get();
        CHECK(top && std::get<archive::Shelf::Chunks>(top->value).value.size() == 1 && std::get<archive::Shelf::Chunks>(top->value).value[0].size() == 4);
        CHECK(!client->stack({}).get());
    }

    polyglue::ServiceRegistry::set<archive::Press>(std::make_shared<Press>());

    {
        auto pages = polyglue::ServiceRegistry::get<archive::Press>()->pages().subscribe();
        pages.request(2);
        const auto first = pages.next();
        CHECK(first && first->cover && first->cover->bytes() == (std::vector<std::uint8_t>{5, 6, 7}) && first->chunks.size() == 1 && first->chunks[0].bytes() == (std::vector<std::uint8_t>{6, 7}));
        const auto second = pages.next();
        CHECK(second && !second->cover && second->chunks.empty() && !pages.next());
    }

    stored = polyglue::DataRef();
    polyglue::ServiceRegistry::clear<archive::Press>();
    polyglue::ServiceRegistry::clear<archive::Loader>();
    polyglue::ServiceRegistry::clear<archive::Archive>();
    std::puts("C++ data values passed");
}
