#pragma once

#include <memory>
#include <optional>
#include <polyglue/service-registry.hpp>
#include <string>
#include <utility>

#include "lobby.hpp"
#include "porter-notes.hpp"
#include "visitor-queue.hpp"

namespace lobby {

// Calls the porter from its destructor, from an observer of the porter slot and from the producer of its stream, all on the isolate thread inside a call Dart made.
class CppLobby final : public Lobby {
   public:
    explicit CppLobby(std::shared_ptr<Porter> porter) : notes(std::make_shared<PorterNotes>(std::move(porter))) {}
    CppLobby(const CppLobby&) = delete;
    CppLobby& operator=(const CppLobby&) = delete;

    ~CppLobby() override {
        notes->add("lobby closed");
    }

    VisitorQueue::Visitors visitors() override {
        return VisitorQueue::open(notes);
    }

    void attend() override {
        // clang-format off
        observation.emplace(polyglue::ServiceRegistry::observe<Porter>([notes = notes] { notes->add("slot changed"); }));
        // clang-format on
    }

   private:
    std::shared_ptr<PorterNotes> notes;
    std::optional<polyglue::ServiceObservation> observation;
};

}  // namespace lobby
