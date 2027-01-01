#pragma once

#include <lobby/Doorman.hpp>
#include <lobby/Lobby.hpp>
#include <lobby/Porter.hpp>
#include <memory>
#include <polyglue/service-registry.hpp>
#include <utility>

#include "cpp-doorman.hpp"
#include "porter-notes.hpp"
#include "visitor-queue.hpp"

namespace lobby {

// Calls the porter from its destructor, from the destructor of the doorman it posts and from the producer of its stream, all on the isolate thread inside a call Dart made.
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

    void post() override {
        polyglue::ServiceRegistry::set<Doorman>(std::make_shared<CppDoorman>(notes));
    }

   private:
    std::shared_ptr<PorterNotes> notes;
};

}  // namespace lobby
