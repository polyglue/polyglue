#include "cpp-archive.hpp"
#include "cpp-journal.hpp"

#include <memory>
#include <polyglue/service-registry.hpp>
#include <string>
#include <utility>

std::shared_ptr<app::journal::Journal> app::journal::Journal::create(std::string owner) {
    return std::make_shared<CppJournal>(std::move(owner));
}

std::shared_ptr<app::journal::Archive> app::journal::Archive::create() {
    return Archive::wrap(std::make_shared<CppArchive>());
}

std::shared_ptr<app::journal::Archive> app::journal::Archive::shared() {
    static const auto instance = Archive::wrap(std::make_shared<CppArchive>());
    return instance;
}

int32_t app::journal::Archive::opened() {
    return CppArchive::opened();
}

void app::journal::Setup::install() {
    polyglue::ServiceRegistry::set<Archive>(std::make_shared<CppArchive>());
}
