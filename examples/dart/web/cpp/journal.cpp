#include "cpp-archive.hpp"
#include "cpp-journal.hpp"

#include <memory>
#include <polyglue/service-registry.hpp>
#include <string>
#include <utility>

std::shared_ptr<app::journal::Journal> app::journal::Journal::create(std::string owner) {
    return std::make_shared<CppJournal>(std::move(owner));
}

void app::journal::Setup::install() {
    polyglue::ServiceRegistry::set<Archive>(std::make_shared<CppArchive>());
}
