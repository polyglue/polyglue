#pragma once

#include <catalog/Book.hpp>
#include <catalog/Box.hpp>
#include <catalog/Catalog.hpp>
#include <catalog/Fault.hpp>
#include <catalog/Lender.hpp>
#include <catalog/Reader.hpp>
#include <catalog/Shelf.hpp>
#include <catalog/Sorter.hpp>
#include <catalog/Tag.hpp>

namespace catalog::fixture {

// The C++ catalog that Objective-C creates through Catalog.create().
class CppCatalog final : public Catalog {
   public:
    ::polyglue::Result<Book, Fault> find(std::string title) override;
    ::polyglue::Result<void, Fault> remove(std::string title) override;
    std::vector<Book> books() override;
    int32_t count(std::vector<Book> books) override;
    Box pack(Box box) override;
    std::vector<Tag> tags(std::vector<Shelf> shelves) override;
    std::vector<Shelf> invalidShelves() override;
    int32_t visit(std::vector<std::shared_ptr<Reader>> readers, Book book) override;
    std::vector<std::shared_ptr<Reader>> readers() override;
    std::vector<Book> order(std::shared_ptr<Sorter> sorter, std::vector<Book> books) override;
    int32_t borrow(std::shared_ptr<Lender> lender, std::string title) override;
    int32_t giveBack(std::shared_ptr<Lender> lender, std::string title) override;
    std::vector<std::optional<Book>> groups(std::vector<std::vector<Book>> values) override;
};

}  // namespace catalog::fixture
