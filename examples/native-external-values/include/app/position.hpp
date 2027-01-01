#ifndef APP_POSITION_HPP
#define APP_POSITION_HPP

namespace app {

struct Position {
    double latitude;
    double longitude;

    bool operator==(const Position&) const = default;
};

}  // namespace app

#endif
