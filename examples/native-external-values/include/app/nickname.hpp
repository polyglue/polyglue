#ifndef APP_NICKNAME_HPP
#define APP_NICKNAME_HPP

#include <string>
#include <utility>

namespace app {

// A name that keeps its own type, so it never mixes with other text.
class Nickname {
   public:
    explicit Nickname(std::string text) : storedText(std::move(text)) {}

    const std::string& text() const noexcept { return storedText; }

    bool operator==(const Nickname&) const = default;

   private:
    std::string storedText;
};

}  // namespace app

#endif
