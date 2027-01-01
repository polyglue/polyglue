#include <cstdint>
#include <journal/Clock.hpp>
#include <memory>
#include <polyglue/service-registry.hpp>
#include <string>
#include <utility>

#include "cpp-archive.hpp"
#include "cpp-compass.hpp"
#include "cpp-journal.hpp"

std::shared_ptr<app::atlas::Compass> app::atlas::Compass::create() {
    return std::make_shared<CppCompass>();
}

std::shared_ptr<app::journal::Journal> app::journal::Journal::create(std::string owner) {
    return std::make_shared<CppJournal>(std::move(owner));
}

std::shared_ptr<app::journal::Archive> app::journal::Archive::create() {
    return std::make_shared<CppArchive>();
}

std::shared_ptr<app::journal::Archive> app::journal::Archive::shared() {
    static const auto instance = std::make_shared<CppArchive>();
    return instance;
}

std::string app::journal::Clock::zone() {
    return "UTC";
}

int32_t app::journal::Archive::opened() {
    return CppArchive::opened();
}

// Files the note and finishes the operation, or fails it with a message the caller receives.
void app::journal::Archive::file(std::string note, std::int32_t shelf, polyglue::Completion<std::string> completion) {
    if (shelf <= 0) {
        (void)completion.fail(polyglue::Status::InvalidArgument, "shelf must be positive");
        return;
    }

    (void)completion.complete(note + " on shelf " + std::to_string(shelf));
}
