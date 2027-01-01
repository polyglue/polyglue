#include <cstdint>
#include <memory>
#include <string>
#include <utility>
#include <vector>

#include <catalog/Catalog.hpp>
#include <catalog/Kind.hpp>
#include <catalog/Page.hpp>
#include <catalog/Pair.hpp>
#include <catalog/Reader.hpp>
#include <catalog/TagPage.hpp>
#include <catalog/Tag.hpp>

namespace app::catalog::example {

// Builds concrete generic instances and hands one to a Swift reader.
class CppCatalog final : public app::catalog::Catalog {
   public:
    app::catalog::TagPage tags(int32_t page) override {
        std::vector<app::catalog::Tag> items{{1, "one"}, {2, "two"}};
        return {.items = std::move(items), .page = page, .total = 2};
    }

    app::catalog::Page<app::catalog::Kind> kinds() override {
        return {.items = {app::catalog::Kind::Bold, app::catalog::Kind::Plain}, .total = 2};
    }

    app::catalog::Page<std::string> words() override {
        return {.items = {"alpha", "beta", "gamma"}, .page = 7, .total = 3};
    }

    app::catalog::Pair<app::catalog::Kind, app::catalog::Tag> swap(app::catalog::Pair<app::catalog::Tag, app::catalog::Kind> pair) override {
        return {pair.second, pair.first};
    }

    app::catalog::Page<app::catalog::Page<int32_t>> nested() override {
        return {.items = {{.items = {1, 2}, .total = 2}, {.items = {}, .page = 2, .total = 0}}, .total = 2};
    }

    int64_t count(std::shared_ptr<app::catalog::Reader> reader) override {
        return reader->read(tags(3));
    }
};

}  // namespace app::catalog::example

namespace app::catalog {

std::shared_ptr<Catalog> Catalog::create() {
    return std::make_shared<example::CppCatalog>();
}

}  // namespace app::catalog
