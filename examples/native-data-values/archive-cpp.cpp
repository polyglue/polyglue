#include "polyglue-native.hpp"

#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <utility>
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

   private:
    polyglue::DataRef cover;
};

class Loader final : public archive::Loader::Provider {
   public:
    explicit Loader(polyglue_token context) : storedContext(context) {}

    void fetch(int32_t size, polyglue::Completion<polyglue::DataRef> completion) override {
        auto data = polyglue::DataRef::allocate(storedContext, static_cast<std::uint64_t>(size));
        CHECK(completion.complete(data) == polyglue::Status::Ok);
    }

    // The provider keeps the arguments until it completes later, after the caller released its own owners.
    void measure(polyglue::DataRef data, polyglue::DataRef extra, polyglue::Completion<uint64_t> completion) override {
        held.emplace_back(std::move(data));
        held.emplace_back(std::move(extra));
        pending.emplace(std::move(completion));
    }

    std::vector<polyglue::DataRef> held;
    std::optional<polyglue::Completion<uint64_t>> pending;

   private:
    polyglue_token storedContext;
};

}  // namespace archive::check

using archive::check::Archive;
using archive::check::DataInspection;
using archive::check::Loader;

// Optional, Result and list owners share the stored bytes, so no position copies a buffer.
int main() {
    polyglue_token context{};
    polyglue_token owner{};
    CHECK(polyglue_context_open(&context) == POLYGLUE_OK);
    const std::vector<std::uint8_t> bytes{1, 2, 3, 4};
    auto stored = polyglue::DataRef::copy(context, bytes);
    auto implementation = std::unique_ptr<archive::Archive>(std::make_unique<Archive>(stored));
    CHECK(archive::Archive::bind(context, implementation, &owner) == POLYGLUE_OK);

    {
        const auto client = archive::Archive::connect(owner);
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
        CHECK(DataInspection::copies() == before);
    }

    polyglue_token loaderOwner{};
    auto loaderImplementation = std::make_unique<Loader>(context);
    auto* loader = loaderImplementation.get();
    std::unique_ptr<archive::Loader::Provider> boundLoader = std::move(loaderImplementation);
    CHECK(archive::Loader::bind(context, boundLoader, &loaderOwner) == POLYGLUE_OK);

    {
        const auto client = archive::Loader::connect(loaderOwner);
        const auto fetched = client->fetch(6).get();
        CHECK(fetched && fetched.size() == 6);

        auto measured = [&] {
            auto first = polyglue::DataRef::copy(context, bytes);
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
    }

    stored = polyglue::DataRef();
    CHECK(polyglue_provider_release(loaderOwner) == POLYGLUE_OK);
    CHECK(polyglue_provider_release(owner) == POLYGLUE_OK);
    CHECK(polyglue_context_close(context) == POLYGLUE_OK && polyglue_context_release(context) == POLYGLUE_OK);
    std::puts("C++ data values passed");
}
