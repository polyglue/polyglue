#pragma once

#include <lobby/Doorman.hpp>
#include <memory>
#include <string>
#include <utility>

#include "porter-notes.hpp"

namespace lobby {

// Calls the porter from its destructor, which runs inside the call that releases the last reference.
class CppDoorman final : public Doorman {
   public:
    explicit CppDoorman(std::shared_ptr<PorterNotes> notes) : notes(std::move(notes)) {}
    CppDoorman(const CppDoorman&) = delete;
    CppDoorman& operator=(const CppDoorman&) = delete;

    ~CppDoorman() override {
        notes->add("doorman left");
    }

    std::string greet(std::string visitor) override {
        return "Welcome, " + visitor;
    }

   private:
    std::shared_ptr<PorterNotes> notes;
};

}  // namespace lobby
