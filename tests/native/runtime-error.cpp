#include <cstdio>
#include <cstdlib>
#include <polyglue/data-ref.hpp>
#include <polyglue/runtime-error.hpp>
#include <string_view>

namespace polyglue::test {

// A failed runtime function reaches C++ as an exception that names the function and explains the status.
class RuntimeErrorTest {
   public:
    static int run() {
        const auto data = DataRef::allocate(4);

        try {
            (void)data.slice(8, 1);
        } catch (const RuntimeError& error) {
            const auto& details = error.details();
            const auto explained = details.operation() == "polyglue_data_slice" && details.phase() == "runtime" && !details.message().empty();
            return explained && error.status() != Status::Ok && std::string_view(error.what()) == details.message() ? EXIT_SUCCESS : EXIT_FAILURE;
        }

        std::fputs("A slice outside the data succeeded\n", stderr);
        return EXIT_FAILURE;
    }
};

}  // namespace polyglue::test

int main() {
    return polyglue::test::RuntimeErrorTest::run();
}
