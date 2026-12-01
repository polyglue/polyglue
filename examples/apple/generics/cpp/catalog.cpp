#include <cstdint>
#include <memory>
#include <string>
#include <utility>
#include <vector>

#include "polyglue-native.hpp"

namespace app::catalog::example {

// Builds concrete generic instances and hands one to a Swift reader.
class CppCatalog final : public app::catalog::Catalog {
   public:
    app::catalog::TagPage tags(int32_t page) override {
        std::vector<app::catalog::Tag> items{{1, "one"}, {2, "two"}};
        return app::catalog::TagPage(std::move(items), 2, page);
    }

    app::catalog::Page<app::catalog::Kind> kinds() override {
        return app::catalog::Page<app::catalog::Kind>({app::catalog::Kind::Bold, app::catalog::Kind::Plain}, 2);
    }

    app::catalog::Page<std::string> words() override {
        return app::catalog::Page<std::string>({"alpha", "beta", "gamma"}, 3, 7);
    }

    app::catalog::Pair<app::catalog::Kind, app::catalog::Tag> swap(app::catalog::Pair<app::catalog::Tag, app::catalog::Kind> pair) override {
        return {pair.second, pair.first};
    }

    app::catalog::Page<app::catalog::Page<int32_t>> nested() override {
        std::vector<app::catalog::Page<int32_t>> pages{app::catalog::Page<int32_t>({1, 2}, 2), app::catalog::Page<int32_t>({}, 0, 2)};
        return app::catalog::Page<app::catalog::Page<int32_t>>(std::move(pages), 2);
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
