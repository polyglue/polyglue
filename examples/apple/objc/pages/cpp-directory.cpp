#include "cpp-directory.hpp"

namespace fixture {

pages::UserPage CppDirectory::users(int32_t page) {
    return pages::UserPage({pages::User{1, "Ana"}, pages::User{2, "Bob"}}, page, 2);
}

pages::Page<std::string> CppDirectory::labels() {
    return pages::Page<std::string>({"a", "", "c"}, 1, 3);
}

pages::Pair<pages::Status, pages::User> CppDirectory::pair(pages::Pair<pages::User, pages::Status> left) {
    return {left.second, left.first};
}

pages::Report CppDirectory::report(pages::Report input) {
    return input;
}

// C++ hands the page to the Objective-C shelf and returns what it gives back.
pages::UserPage CppDirectory::flip(std::shared_ptr<pages::Shelf> shelf, pages::UserPage page) {
    return shelf->reverse(std::move(page));
}

}  // namespace fixture

std::shared_ptr<pages::Directory> pages::Directory::create() {
    return std::make_shared<fixture::CppDirectory>();
}
