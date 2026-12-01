#include <polyglue-native.hpp>

#include <cstdlib>
#include <string_view>

namespace stamps::check {

class StampsCheck {
   public:
    static int run() {
        static_assert(Generated::recordCount() == 1);

        const Point point{3, -4};

        if (std::string_view(Generated::module()) != "stamps" || point.x + point.y != -1) {
            return EXIT_FAILURE;
        }

        return EXIT_SUCCESS;
    }
};

}  // namespace stamps::check

int main() {
    return stamps::check::StampsCheck::run();
}
