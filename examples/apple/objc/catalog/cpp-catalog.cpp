#include "cpp-catalog.hpp"

#include "cpp-reader.hpp"

#include <algorithm>
#include <memory>
#include <utility>

::polyglue::Result<objc_catalog::Book, objc_catalog::Fault> objc_catalog::fixture::CppCatalog::find(std::string title) {
    if (title == "Dune") {
        return ::polyglue::Result<Book, Fault>::success(Book{"Dune", Shelf::Back});
    }

    return ::polyglue::Result<Book, Fault>::failure(title == "Locked" ? Fault::Locked : Fault::Missing);
}

::polyglue::Result<void, objc_catalog::Fault> objc_catalog::fixture::CppCatalog::remove(std::string title) {
    if (title == "Dune") {
        return ::polyglue::Result<void, Fault>::success();
    }

    return ::polyglue::Result<void, Fault>::failure(Fault::Missing);
}

std::vector<objc_catalog::Book> objc_catalog::fixture::CppCatalog::books() {
    return {Book{"Dune", Shelf::Back}, Book{"Emma", Shelf::Front}};
}

int32_t objc_catalog::fixture::CppCatalog::count(std::vector<Book> books) {
    return static_cast<int32_t>(books.size());
}

objc_catalog::Box objc_catalog::fixture::CppCatalog::pack(Box box) {
    std::reverse(box.books.begin(), box.books.end());
    std::reverse(box.shelves.begin(), box.shelves.end());
    box.tags.push_back(Tag::Sale);
    return box;
}

std::vector<objc_catalog::Tag> objc_catalog::fixture::CppCatalog::tags(std::vector<Shelf> shelves) {
    std::vector<Tag> tags;

    for (const auto shelf : shelves) {
        tags.push_back(shelf == Shelf::Front ? Tag::Fresh : Tag::Sale);
    }

    return tags;
}

std::vector<objc_catalog::Shelf> objc_catalog::fixture::CppCatalog::invalidShelves() {
    return {Shelf::Front, static_cast<Shelf>(7)};
}

int32_t objc_catalog::fixture::CppCatalog::visit(std::vector<std::shared_ptr<Reader>> readers, Book book) {
    int32_t total = 0;

    for (const auto& reader : readers) {
        total += reader->read(book);
    }

    return total;
}

std::vector<std::shared_ptr<objc_catalog::Reader>> objc_catalog::fixture::CppCatalog::readers() {
    return {std::make_shared<CppReader>(1), std::make_shared<CppReader>(2)};
}

std::vector<objc_catalog::Book> objc_catalog::fixture::CppCatalog::order(std::shared_ptr<Sorter> sorter, std::vector<Book> books) {
    return sorter->sort(std::move(books), {Shelf::Back, Shelf::Front});
}

int32_t objc_catalog::fixture::CppCatalog::borrow(std::shared_ptr<Lender> lender, std::string title) {
    const auto result = lender->lend(std::move(title));

    if (result.isSuccess()) {
        return static_cast<int32_t>(result.value().title.size());
    }

    return -static_cast<int32_t>(result.error());
}

int32_t objc_catalog::fixture::CppCatalog::giveBack(std::shared_ptr<Lender> lender, std::string title) {
    const auto result = lender->returnBook(std::move(title));
    return result.isSuccess() ? 1 : -static_cast<int32_t>(result.error());
}

std::vector<std::optional<objc_catalog::Book>> objc_catalog::fixture::CppCatalog::groups(std::vector<std::vector<Book>> values) {
    std::vector<std::optional<Book>> firsts;

    for (const auto& group : values) {
        firsts.push_back(group.empty() ? std::nullopt : std::optional<Book>(group.front()));
    }

    return firsts;
}
