#include <cstdlib>
#include <new>
#include <polyglue/runtime-error.hpp>
#include <polyglue/status-guard.hpp>

namespace polyglue::test {

class StatusGuardTest {
   public:
    static void require(bool condition) {
        if (!condition) {
            std::abort();
        }
    }

    static void run() {
        require(StatusGuard::run([] {}) == Status::Ok);
        require(StatusGuard::run([] { return Status::MissingService; }) == Status::MissingService);
        require(StatusGuard::run([] { throw RuntimeError(Status::ProviderFailed); }) == Status::ProviderFailed);
        require(StatusGuard::run([] { throw std::bad_alloc(); }) == Status::InternalError);
    }
};

}  // namespace polyglue::test

int main() {
    polyglue::test::StatusGuardTest::run();
    return 0;
}
