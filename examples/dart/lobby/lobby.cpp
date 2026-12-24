#include <memory>
#include <string>
#include <utility>

#include "cpp-lobby.hpp"

std::shared_ptr<lobby::Lobby> lobby::Lobby::create(std::shared_ptr<Porter> porter) {
    return std::make_shared<CppLobby>(std::move(porter));
}

std::string lobby::Lobby::trouble() {
    return PorterNotes::trouble();
}
