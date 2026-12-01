#include <polyglue-native.hpp>

#include <cstdlib>

namespace tally::check {

class IntegrationCheck {
   public:
    static int run() {
        const auto counter = tally::Counter::create(41);
        return counter->next() == 42 && counter->next() == 43 ? EXIT_SUCCESS : EXIT_FAILURE;
    }
};

}  // namespace tally::check

int main() {
    return tally::check::IntegrationCheck::run();
}
